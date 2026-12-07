#pragma once

#include <cstdint>

#include "gfx/layer.h"
#include "gfx/rect.h"

namespace walkers
{

// Palette layout. The background layer doubles as the collision map: the
// palette index of a pixel says what it is made of, so terrain costs no
// memory beyond the layer itself.
namespace pal
{
constexpr uint8_t kBackdropFirst = 1;  // 1..16: the cave wall behind (air)
constexpr int kBackdropCount = 16;
constexpr int kBackdropBands = 5;    // depth bands, darker downwards
constexpr int kBackdropTones = 3;    // per band: crack, rock, lighter patch
constexpr uint8_t kDecorFirst = 32;  // 32..63: passable scenery and UI (air)
constexpr uint8_t kDirtFirst = 64;   // 64..103: dirt (destructible)
constexpr int kDirtCount = 40;
constexpr uint8_t kBrickFirst = 104;  // 104..111: builder bricks (destructible)
constexpr int kBrickCount = 8;
constexpr uint8_t kSolidEnd = 128;      // first index after the destructible range
constexpr uint8_t kGraniteFirst = 128;  // 128..143: granite (indestructible)
constexpr int kGraniteCount = 16;
constexpr uint8_t kLadderFirst = 144;  // 144..147: rope ladders (climbable)
constexpr int kLadderCount = 4;
constexpr uint8_t kLavaFirst = 148;  // 148..155: lava (deadly), colour-cycled
constexpr int kLavaCount = 8;
constexpr uint8_t kSpriteFirst = 160;  // 160..255: foreground colours (air in bg)
}  // namespace pal

enum class Material : uint8_t
{
  kAir,
  kDirt,     // dug, blasted and built
  kGranite,  // rock: never changes
  kLadder,   // a rope ladder: walked through, climbed down; never changes
  kLava,     // burns walkers that touch it; never changes
};

constexpr Material material_of(uint8_t index)
{
  return index >= pal::kDirtFirst && index < pal::kSolidEnd ? Material::kDirt
         : index >= pal::kGraniteFirst && index < pal::kGraniteFirst + pal::kGraniteCount
             ? Material::kGranite
         : index >= pal::kLadderFirst && index < pal::kLadderFirst + pal::kLadderCount
             ? Material::kLadder
         : index >= pal::kLavaFirst && index < pal::kLavaFirst + pal::kLavaCount ? Material::kLava
                                                                                 : Material::kAir;
}

// Lava's palette index at (x, y): cycling the lava colours then makes it
// flow downwards.
constexpr uint8_t lava_index(int x, int y)
{
  return static_cast<uint8_t>(pal::kLavaFirst + ((x / 3 - y) & (pal::kLavaCount - 1)));
}

// The play area: the top `height` rows of the background layer. Outside it,
// the left and right edges are granite walls and above and below is open air
// (walkers that fall out of the bottom die).
class Terrain
{
 public:
  void attach(gfx::IndexedLayer& layer, int height);

  int width() const
  {
    return w_;
  }
  int height() const
  {
    return h_;
  }

  Material at(int x, int y) const
  {
    if (x < 0 || x >= w_)
      return Material::kGranite;
    if (y < 0 || y >= h_)
      return Material::kAir;
    return material_of(layer_->row(y)[x]);
  }
  bool solid(int x, int y) const
  {
    const Material m = at(x, y);
    return m == Material::kDirt || m == Material::kGranite;
  }
  bool ladder(int x, int y) const
  {
    return at(x, y) == Material::kLadder;
  }
  bool lava(int x, int y) const
  {
    return at(x, y) == Material::kLava;
  }

  // The cave wall's colour at (x, y), which dug and blasted pixels revert
  // to: dithered depth bands with a subtle rocky texture.
  uint8_t backdrop(int x, int y) const;

  uint8_t& pixel(int x, int y)
  {
    return layer_->row(y)[x];
  }

  // Fills the whole play area with sky.
  void clear();

  // Turns the dirt pixels of row y in [x0, x1] into sky. Granite is kept.
  void dig_row(int x0, int x1, int y);
  // Clears the dirt within radius r of (cx, cy).
  void blast(int cx, int cy, int r);
  // Puts brick pixels into the air pixels of row y in [x0, x1].
  void brick(int x0, int x1, int y);
  // Paints row y of a rope ladder into air pixels: rails at x and x + 2 * dir
  // and a rung between them on every third row.
  void ladder_row(int x, int dir, int y);

  // Area changed since the last call (empty if none); for redrawing.
  gfx::Rect take_changed();

 private:
  void mark(const gfx::Rect& r);

  gfx::IndexedLayer* layer_ = nullptr;
  int w_ = 0;
  int h_ = 0;
  gfx::Rect changed_;
};

}  // namespace walkers
