#pragma once

#include <array>
#include <cstdint>

#include "gfx/palette.h"

namespace iso
{

// The light at a time of day: how much sun (1 by day, 0 by night) and how
// warm (1 at the middle of sunrise and sunset, 0 otherwise).
struct Light
{
  float sun;
  float warm;
};

// Day and night by tinting the palette: each colour the scene sets is kept
// as its daylight colour and darkened and cooled towards night, warmed at
// dawn and dusk. A glowing colour (a lit window, a lamp) has a day colour
// and a night colour and fades from one to the other instead. Colours the
// scene never set here are left alone.
//
// Changing the palette means redrawing the whole screen, so the light moves
// in steps: apply() returns true when it has changed the palette.
class Daylight
{
 public:
  static constexpr int kDawn = 6 * 60;     // minutes past midnight: sunrise starts
  static constexpr int kDusk = 18 * 60;    // sunset starts
  static constexpr int kTwilight = 90;     // minutes each lasts
  static constexpr int kStepMinutes = 10;  // how often the light changes during them

  // Forgets every colour.
  void reset();
  void set(uint8_t index, uint8_t r, uint8_t g, uint8_t b);
  void set_glow(uint8_t index, uint8_t r, uint8_t g, uint8_t b, uint8_t night_r, uint8_t night_g,
                uint8_t night_b);

  static Light light_at(int minute);

  // Sets the palette for a time of day (minutes past midnight). Returns true
  // if that changed it (or `force`).
  bool apply(gfx::Palette& p, int minute, bool force = false);

  // The colour index `index` gets at a time of day, as r, g, b.
  void colour_at(uint8_t index, int minute, uint8_t* r, uint8_t* g, uint8_t* b) const;

 private:
  static int step_of(int minute);  // the same for minutes that look the same

  std::array<uint8_t, 256 * 3> day_{};
  std::array<uint8_t, 256 * 3> night_{};  // glowing colours only
  std::array<uint32_t, 8> used_{};
  std::array<uint32_t, 8> glows_{};
  int step_ = -1;
};

}  // namespace iso
