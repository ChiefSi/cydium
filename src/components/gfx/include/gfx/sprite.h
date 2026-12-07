#pragma once

#include <cstdint>

#include "gfx/canvas.h"
#include "gfx/palette.h"
#include "gfx/rect.h"

namespace gfx
{

// An indexed sprite sheet with its own colours, as png2sprite.py writes it:
// `frames` frames of w x h pixels, frame by frame and row by row, each pixel
// 0 (transparent) or 1..colours. A scene loads the colours into a block of
// its palette and draws frames with that block's first index.
struct Sprite
{
  uint16_t w;
  uint16_t h;
  uint8_t frames;
  uint8_t colours;
  const uint8_t* pixels;
  const uint8_t* rgb;  // colours x (r, g, b)

  // Sets palette entries first .. first + colours - 1.
  void load_colours(Palette& p, uint8_t first) const
  {
    for (int i = 0; i < colours; ++i)
      p.set(static_cast<uint8_t>(first + i), rgb[3 * i], rgb[3 * i + 1], rgb[3 * i + 2]);
  }

  // Draws a frame with its top-left corner at (x, y), mirrored left to right
  // if `flip`, each pixel as a scale x scale block; pixel value v becomes
  // palette index first + v - 1. Clipped like any canvas drawing. Returns
  // the area it may have touched.
  Rect draw(Canvas& c, int frame, int x, int y, uint8_t first, bool flip = false,
            int scale = 1) const
  {
    const uint8_t* f = pixels + static_cast<int>(frame % frames) * w * h;
    for (int row = 0; row < h; ++row)
      for (int col = 0; col < w; ++col)
      {
        const uint8_t v = f[row * w + (flip ? w - 1 - col : col)];
        if (!v)
          continue;
        const uint8_t index = static_cast<uint8_t>(first + v - 1);
        if (scale == 1)
          c.pixel(x + col, y + row, index);
        else
          c.fill_rect({x + col * scale, y + row * scale, scale, scale}, index);
      }
    return {x, y, w * scale, h * scale};
  }
};

}  // namespace gfx
