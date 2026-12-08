#pragma once

#include <cmath>

namespace iso
{

// A point on the screen.
struct Point
{
  int x;
  int y;
};

// The isometric view: 2:1 diamond tiles, 32 x 16 pixels. The world has u
// along the map's columns (down and to the right on the screen), v along its
// rows (down and to the left) and z up, all in tiles; one step of height (z
// = 1) is 8 pixels. Tile (col, row) covers u in [col, col + 1) and v in
// [row, row + 1); its top corner is at (u, v) = (col, row).
//
// What is further down the screen is nearer: the depth of a point is u + v,
// and things are drawn in increasing depth.
class Projection
{
 public:
  static constexpr int kTileW = 32;
  static constexpr int kTileH = 16;
  static constexpr int kStep = 8;  // pixels per unit of z

  // Puts world point (u, v, 0) at the middle of a screen this size.
  void centre_on(int screen_w, int screen_h, float u, float v)
  {
    ox_ = screen_w / 2 - static_cast<int>(std::lround((u - v) * (kTileW / 2)));
    oy_ = screen_h / 2 - static_cast<int>(std::lround((u + v) * (kTileH / 2)));
  }

  // Where a world point lands on the screen (rounded to the nearest pixel).
  Point to_screen(float u, float v, float z = 0) const
  {
    return {ox_ + static_cast<int>(std::lround((u - v) * (kTileW / 2))),
            oy_ + static_cast<int>(std::lround((u + v) * (kTileH / 2) - z * kStep))};
  }

  // The ground point (z = 0) under a screen point.
  void to_world(float x, float y, float* u, float* v) const
  {
    const float a = (x - static_cast<float>(ox_)) / (kTileW / 2);  // u - v
    const float b = (y - static_cast<float>(oy_)) / (kTileH / 2);  // u + v
    *u = (a + b) / 2.0f;
    *v = (b - a) / 2.0f;
  }

  int ox() const
  {
    return ox_;
  }
  int oy() const
  {
    return oy_;
  }

 private:
  int ox_ = 0;  // where (0, 0, 0) is on the screen
  int oy_ = 0;
};

}  // namespace iso
