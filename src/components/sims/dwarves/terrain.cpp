#include "terrain.h"

#include <algorithm>

namespace dwarves
{

namespace
{

uint32_t mix(int x, int y)
{
  uint32_t h = static_cast<uint32_t>(x) * 0x27D4EB2Du ^ static_cast<uint32_t>(y) * 0x165667B1u;
  h ^= h >> 15;
  h *= 0x85EBCA77u;
  return h ^ (h >> 13);
}

// Smooth value noise, 0..255: random values on a 9 x 7 lattice, blended.
int noise(int x, int y)
{
  constexpr int kW = 9;
  constexpr int kH = 7;
  const int cx = x / kW;
  const int cy = y / kH;
  const int fx = x % kW;
  const int fy = y % kH;
  const int a = mix(cx, cy) & 255;
  const int b = mix(cx + 1, cy) & 255;
  const int c = mix(cx, cy + 1) & 255;
  const int d = mix(cx + 1, cy + 1) & 255;
  const int top = a + (b - a) * fx / kW;
  const int bottom = c + (d - c) * fx / kW;
  return top + (bottom - top) * fy / kH;
}

}  // namespace

uint8_t Terrain::backdrop(int x, int y) const
{
  const uint32_t grain = mix(x + 1000, y);
  // Depth band, dithered over its last few rows so there are no lines.
  const int h = h_ > 0 ? h_ : 1;
  const int band =
      std::min(pal::kBackdropBands - 1, (y * pal::kBackdropBands * 16 / h + int(grain & 15)) / 16);
  // Texture: smooth noise plus fine grain, cut into three tones.
  const int n = noise(x, y) + int((grain >> 8) & 31) - 16;
  const int tone = n < 70 ? 0 : n < 185 ? 1 : 2;
  return static_cast<uint8_t>(pal::kBackdropFirst + band * pal::kBackdropTones + tone);
}

void Terrain::attach(gfx::IndexedLayer& layer, int height)
{
  layer_ = &layer;
  w_ = layer.width();
  h_ = std::min(height, layer.height());
  changed_ = {};
}

void Terrain::clear()
{
  for (int y = 0; y < h_; ++y)
  {
    uint8_t* row = layer_->row(y);
    for (int x = 0; x < w_; ++x)
      row[x] = backdrop(x, y);
  }
  mark({0, 0, w_, h_});
}

void Terrain::dig_row(int x0, int x1, int y)
{
  if (y < 0 || y >= h_)
    return;
  x0 = std::max(x0, 0);
  x1 = std::min(x1, w_ - 1);
  uint8_t* row = layer_->row(y);
  for (int x = x0; x <= x1; ++x)
    if (material_of(row[x]) == Material::kDirt)
      row[x] = backdrop(x, y);
  mark({x0, y, x1 - x0 + 1, 1});
}

void Terrain::blast(int cx, int cy, int r)
{
  for (int dy = -r; dy <= r; ++dy)
  {
    const int y = cy + dy;
    if (y < 0 || y >= h_)
      continue;
    uint8_t* row = layer_->row(y);
    for (int dx = -r; dx <= r; ++dx)
    {
      const int x = cx + dx;
      if (x >= 0 && x < w_ && dx * dx + dy * dy <= r * r && material_of(row[x]) == Material::kDirt)
        row[x] = backdrop(x, y);
    }
  }
  mark({cx - r, cy - r, 2 * r + 1, 2 * r + 1});
}

void Terrain::brick(int x0, int x1, int y)
{
  if (y < 0 || y >= h_)
    return;
  if (x0 > x1)
    std::swap(x0, x1);
  x0 = std::max(x0, 0);
  x1 = std::min(x1, w_ - 1);
  uint8_t* row = layer_->row(y);
  for (int x = x0; x <= x1; ++x)
    if (material_of(row[x]) == Material::kAir)
      row[x] = static_cast<uint8_t>(pal::kBrickFirst + ((x + y) & 1) * 2 + (x == x0 || x == x1));
  mark({x0, y, x1 - x0 + 1, 1});
}

void Terrain::ladder_row(int x, int dir, int y)
{
  if (y < 0 || y >= h_)
    return;
  uint8_t* row = layer_->row(y);
  for (int i = 0; i <= 2; ++i)
  {
    const int px = x + i * dir;
    if (px < 0 || px >= w_ || material_of(row[px]) != Material::kAir || (i == 1 && y % 3 != 0))
      continue;
    row[px] = static_cast<uint8_t>(pal::kLadderFirst + i);
  }
  mark({std::min(x, x + 2 * dir), y, 3, 1});
}

void Terrain::mark(const gfx::Rect& r)
{
  const gfx::Rect a = r.intersect({0, 0, w_, h_});
  if (a.empty())
    return;
  if (changed_.empty())
  {
    changed_ = a;
    return;
  }
  const int x0 = std::min(changed_.x, a.x);
  const int y0 = std::min(changed_.y, a.y);
  changed_ = {x0, y0, std::max(changed_.right(), a.right()) - x0,
              std::max(changed_.bottom(), a.bottom()) - y0};
}

gfx::Rect Terrain::take_changed()
{
  const gfx::Rect r = changed_;
  changed_ = {};
  return r;
}

}  // namespace dwarves
