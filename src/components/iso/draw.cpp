#include "iso/draw.h"

namespace iso
{

gfx::Rect bounds(const Point* p, int n)
{
  int x0 = p[0].x;
  int x1 = p[0].x;
  int y0 = p[0].y;
  int y1 = p[0].y;
  for (int i = 1; i < n; ++i)
  {
    x0 = std::min(x0, p[i].x);
    x1 = std::max(x1, p[i].x);
    y0 = std::min(y0, p[i].y);
    y1 = std::max(y1, p[i].y);
  }
  return {x0, y0, x1 - x0, y1 - y0};
}

gfx::Rect unite(const gfx::Rect& a, const gfx::Rect& b)
{
  if (a.empty())
    return b;
  if (b.empty())
    return a;
  const int x0 = std::min(a.x, b.x);
  const int y0 = std::min(a.y, b.y);
  return {x0, y0, std::max(a.right(), b.right()) - x0, std::max(a.bottom(), b.bottom()) - y0};
}

gfx::Rect fill_poly(gfx::Canvas& c, const Point* p, int n, uint8_t colour)
{
  return fill_shaded(c, p, n, [colour](int, int) { return colour; });
}

std::array<Point, 4> tile_corners(const Projection& p, int col, int row, int h)
{
  const float u = static_cast<float>(col);
  const float v = static_cast<float>(row);
  const float z = static_cast<float>(h);
  return {p.to_screen(u, v, z), p.to_screen(u + 1, v, z), p.to_screen(u + 1, v + 1, z),
          p.to_screen(u, v + 1, z)};
}

void draw_terrain(gfx::Canvas& c, const Projection& p, const Map& m, const Terrain& t)
{
  const int n = m.size();
  const gfx::Rect clip = c.clip();
  // Back to front: by depth (col + row), each diagonal left to right.
  for (int s = 0; s <= 2 * (n - 1); ++s)
    for (int col = std::max(0, s - (n - 1)); col <= std::min(s, n - 1); ++col)
    {
      const int row = s - col;
      const int h = m.height(col, row);
      const std::array<Point, 4> k = tile_corners(p, col, row, h);
      // Sides: down to the tile in front (or to the bottom at the map's
      // edge).
      const int drop_left = h - (m.inside(col, row + 1) ? m.height(col, row + 1) : 0);
      const int drop_right = h - (m.inside(col + 1, row) ? m.height(col + 1, row) : 0);
      const int deepest = std::max({drop_left, drop_right, 0}) * Projection::kStep;
      const gfx::Rect r{k[3].x, k[0].y, k[1].x - k[3].x, k[2].y - k[0].y + deepest};
      if (!r.intersects(clip))
        continue;
      const float fcol = static_cast<float>(col);
      const float frow = static_cast<float>(row);
      fill_shaded(c, k.data(), 4,
                  [&](int x, int y)
                  {
                    // The world point here, on this tile's top.
                    float u, v;
                    p.to_world(
                        static_cast<float>(x) + 0.5f,
                        static_cast<float>(y) + 0.5f + static_cast<float>(h * Projection::kStep),
                        &u, &v);
                    u = std::clamp(u, fcol, fcol + 0.999f);
                    v = std::clamp(v, frow, frow + 0.999f);
                    return t.top(col, row, x, y, u, v);
                  });
      if (drop_left > 0)
      {
        const int d = drop_left * Projection::kStep;
        const Point face[4] = {k[3], k[2], {k[2].x, k[2].y + d}, {k[3].x, k[3].y + d}};
        const int top_y = k[3].y;
        fill_shaded(c, face, 4,
                    [&](int x, int y)
                    {
                      // How far below the top edge, which slopes down to the right.
                      const int edge = top_y + (x - k[3].x) / 2;
                      return t.side(col, row, true, x, y, std::max(0, y - edge));
                    });
      }
      if (drop_right > 0)
      {
        const int d = drop_right * Projection::kStep;
        const Point face[4] = {k[2], k[1], {k[1].x, k[1].y + d}, {k[2].x, k[2].y + d}};
        const int top_y = k[2].y;
        fill_shaded(c, face, 4,
                    [&](int x, int y)
                    {
                      const int edge = top_y - (x - k[2].x) / 2;
                      return t.side(col, row, false, x, y, std::max(0, y - edge));
                    });
      }
    }
}

gfx::Rect box(gfx::Canvas& c, const Projection& p, float u, float v, float z, float su, float sv,
              float sz, const BoxColours& col)
{
  const float u1 = u + su;
  const float v1 = v + sv;
  const float z1 = z + sz;
  const Point left[4] = {p.to_screen(u, v1, z), p.to_screen(u1, v1, z), p.to_screen(u1, v1, z1),
                         p.to_screen(u, v1, z1)};
  const Point right[4] = {p.to_screen(u1, v1, z), p.to_screen(u1, v, z), p.to_screen(u1, v, z1),
                          p.to_screen(u1, v1, z1)};
  const Point top[4] = {p.to_screen(u, v, z1), p.to_screen(u1, v, z1), p.to_screen(u1, v1, z1),
                        p.to_screen(u, v1, z1)};
  gfx::Rect r = fill_poly(c, left, 4, col.left);
  r = unite(r, fill_poly(c, right, 4, col.right));
  r = unite(r, fill_poly(c, top, 4, col.top));
  return r;
}

gfx::Rect roof(gfx::Canvas& c, const Projection& p, float u, float v, float z, float su, float sv,
               float rise, bool along_u, const RoofColours& col)
{
  const float u1 = u + su;
  const float v1 = v + sv;
  const float z1 = z + rise;
  gfx::Rect r;
  if (along_u)
  {
    // The ridge runs along u, halfway across v; the gable faces +u.
    const float vm = v + sv / 2;
    const Point far[4] = {p.to_screen(u, v, z), p.to_screen(u1, v, z), p.to_screen(u1, vm, z1),
                          p.to_screen(u, vm, z1)};
    const Point gable[3] = {p.to_screen(u1, v1, z), p.to_screen(u1, v, z), p.to_screen(u1, vm, z1)};
    const Point near[4] = {p.to_screen(u, v1, z), p.to_screen(u1, v1, z), p.to_screen(u1, vm, z1),
                           p.to_screen(u, vm, z1)};
    r = fill_poly(c, far, 4, col.far);
    r = unite(r, fill_poly(c, gable, 3, col.gable));
    r = unite(r, fill_poly(c, near, 4, col.near));
  }
  else
  {
    // The ridge runs along v, halfway across u; the gable faces +v.
    const float um = u + su / 2;
    const Point far[4] = {p.to_screen(u, v, z), p.to_screen(u, v1, z), p.to_screen(um, v1, z1),
                          p.to_screen(um, v, z1)};
    const Point gable[3] = {p.to_screen(u, v1, z), p.to_screen(u1, v1, z), p.to_screen(um, v1, z1)};
    const Point near[4] = {p.to_screen(u1, v, z), p.to_screen(u1, v1, z), p.to_screen(um, v1, z1),
                           p.to_screen(um, v, z1)};
    r = fill_poly(c, far, 4, col.far);
    r = unite(r, fill_poly(c, gable, 3, col.gable));
    r = unite(r, fill_poly(c, near, 4, col.near));
  }
  return r;
}

}  // namespace iso
