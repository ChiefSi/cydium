#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

#include "gfx/canvas.h"
#include "gfx/rect.h"
#include "iso/projection.h"

namespace iso
{

// The screen rectangle around some points.
gfx::Rect bounds(const Point* p, int n);

// Fills a convex polygon. A pixel is filled when its centre is inside, and
// edges shared by two polygons belong to exactly one of them, so tiles
// laid side by side leave no gaps and no overlaps. `colour(x, y)` gives each
// pixel's palette index (0: leave it). Clipped like any canvas drawing.
// Returns the polygon's bounds.
template <typename Colour>
gfx::Rect fill_shaded(gfx::Canvas& c, const Point* p, int n, Colour colour)
{
  int y0 = p[0].y;
  int y1 = p[0].y;
  for (int i = 1; i < n; ++i)
  {
    y0 = std::min(y0, p[i].y);
    y1 = std::max(y1, p[i].y);
  }
  const gfx::Rect clip = c.clip();
  for (int y = std::max(y0, clip.y); y < std::min(y1, clip.bottom()); ++y)
  {
    const float yc = static_cast<float>(y) + 0.5f;
    float xl = 1e9f;
    float xr = -1e9f;
    for (int i = 0; i < n; ++i)
    {
      const Point& a = p[i];
      const Point& b = p[(i + 1) % n];
      if ((static_cast<float>(a.y) <= yc) == (static_cast<float>(b.y) <= yc))
        continue;
      const float x = static_cast<float>(a.x) + (yc - static_cast<float>(a.y)) *
                                                    static_cast<float>(b.x - a.x) /
                                                    static_cast<float>(b.y - a.y);
      xl = std::min(xl, x);
      xr = std::max(xr, x);
    }
    if (xl >= xr)
      continue;
    const int x0 = std::max(clip.x, static_cast<int>(std::ceil(xl - 0.5f)));
    const int x1 = std::min(clip.right(), static_cast<int>(std::ceil(xr - 0.5f)));
    for (int x = x0; x < x1; ++x)
    {
      const uint8_t v = colour(x, y);
      if (v)
        c.pixel(x, y, v);
    }
  }
  return bounds(p, n);
}

// The same in one colour.
gfx::Rect fill_poly(gfx::Canvas& c, const Point* p, int n, uint8_t colour);

// The ground: a square map of tiles, each with a kind (the scene's own
// meaning) and a height in steps.
class Map
{
 public:
  static constexpr int kMax = 32;

  void reset(int size, uint8_t kind = 0, uint8_t height = 0)
  {
    n_ = std::min(size, kMax);
    kind_.fill(kind);
    height_.fill(height);
  }
  int size() const
  {
    return n_;
  }
  bool inside(int col, int row) const
  {
    return col >= 0 && row >= 0 && col < n_ && row < n_;
  }
  uint8_t kind(int col, int row) const
  {
    return inside(col, row) ? kind_[row * kMax + col] : 0;
  }
  uint8_t height(int col, int row) const
  {
    return inside(col, row) ? height_[row * kMax + col] : 0;
  }
  void set(int col, int row, uint8_t kind, uint8_t height)
  {
    if (!inside(col, row))
      return;
    kind_[row * kMax + col] = kind;
    height_[row * kMax + col] = height;
  }
  void set_kind(int col, int row, uint8_t kind)
  {
    if (inside(col, row))
      kind_[row * kMax + col] = kind;
  }

 private:
  int n_ = 0;
  std::array<uint8_t, kMax * kMax> kind_{};
  std::array<uint8_t, kMax * kMax> height_{};
};

// How a scene colours its ground, pixel by pixel.
class Terrain
{
 public:
  virtual ~Terrain() = default;
  // A pixel on top of tile (col, row), at (x, y) on the screen; (u, v) is
  // the world point there.
  virtual uint8_t top(int col, int row, int x, int y, float u, float v) const = 0;
  // A pixel on a tile's side where the ground drops: the side facing +v
  // (`left` on the screen) or +u; `depth` is how far below the top, in
  // pixels.
  virtual uint8_t side(int col, int row, bool left, int x, int y, int depth) const = 0;
};

// The outline of tile (col, row) at height h: top, right, bottom and left
// corners.
std::array<Point, 4> tile_corners(const Projection& p, int col, int row, int h);

// Draws the whole map, back to front: each tile's top, and its sides
// facing the viewer where the ground in front of it is lower (or the map
// ends). Only tiles that reach the canvas are drawn.
void draw_terrain(gfx::Canvas& c, const Projection& p, const Map& m, const Terrain& t);

// The colours of a box's three visible faces.
struct BoxColours
{
  uint8_t top;
  uint8_t left;   // the face towards +v
  uint8_t right;  // the face towards +u
};

// A box standing on the world: from (u, v, z) to (u + su, v + sv, z + sz).
// Returns what it covers on the screen.
gfx::Rect box(gfx::Canvas& c, const Projection& p, float u, float v, float z, float su, float sv,
              float sz, const BoxColours& col);

// A pitched roof over the box (u, v) to (u + su, v + sv) whose walls end at
// height z: two slopes rising `rise` to a ridge along u (or along v if not
// `along_u`), and the gable end that faces the viewer.
struct RoofColours
{
  uint8_t near;   // the slope towards the viewer
  uint8_t far;    // the slope away (seen above the ridge, if at all)
  uint8_t gable;  // the end wall
};
gfx::Rect roof(gfx::Canvas& c, const Projection& p, float u, float v, float z, float su, float sv,
               float rise, bool along_u, const RoofColours& col);

// The union of two rectangles (an empty one counts as nothing).
gfx::Rect unite(const gfx::Rect& a, const gfx::Rect& b);

}  // namespace iso
