#include "iso/daylight.h"

#include <algorithm>
#include <cmath>

namespace iso
{
namespace
{

// Night darkens and cools; dawn and dusk warm. Multipliers for r, g, b.
constexpr float kNight[3] = {0.28f, 0.34f, 0.60f};
constexpr float kWarm[3] = {1.10f, 0.80f, 0.58f};

bool has(const std::array<uint32_t, 8>& bits, uint8_t i)
{
  return (bits[i >> 5] >> (i & 31)) & 1u;
}

void mark(std::array<uint32_t, 8>& bits, uint8_t i)
{
  bits[i >> 5] |= 1u << (i & 31);
}

uint8_t clamp8(float v)
{
  return static_cast<uint8_t>(std::clamp(v + 0.5f, 0.0f, 255.0f));
}

}  // namespace

void Daylight::reset()
{
  used_ = {};
  glows_ = {};
  step_ = -1;
}

void Daylight::set(uint8_t index, uint8_t r, uint8_t g, uint8_t b)
{
  day_[index * 3] = r;
  day_[index * 3 + 1] = g;
  day_[index * 3 + 2] = b;
  mark(used_, index);
  glows_[index >> 5] &= ~(1u << (index & 31));
  step_ = -1;
}

void Daylight::set_glow(uint8_t index, uint8_t r, uint8_t g, uint8_t b, uint8_t night_r,
                        uint8_t night_g, uint8_t night_b)
{
  set(index, r, g, b);
  night_[index * 3] = night_r;
  night_[index * 3 + 1] = night_g;
  night_[index * 3 + 2] = night_b;
  mark(glows_, index);
}

Light Daylight::light_at(int minute)
{
  const int m = ((minute % 1440) + 1440) % 1440;
  auto ramp = [](int into)
  {
    const float s = static_cast<float>(into) / static_cast<float>(kTwilight);
    return s;
  };
  if (m >= kDawn && m < kDawn + kTwilight)
  {
    const float s = ramp(m - kDawn);
    return {s, 1.0f - std::abs(2.0f * s - 1.0f)};
  }
  if (m >= kDusk && m < kDusk + kTwilight)
  {
    const float s = ramp(m - kDusk);
    return {1.0f - s, 1.0f - std::abs(2.0f * s - 1.0f)};
  }
  if (m >= kDawn + kTwilight && m < kDusk)
    return {1.0f, 0.0f};
  return {0.0f, 0.0f};
}

int Daylight::step_of(int minute)
{
  const int m = ((minute % 1440) + 1440) % 1440;
  if (m >= kDawn && m < kDawn + kTwilight)
    return 2 + (m - kDawn) / kStepMinutes;
  if (m >= kDusk && m < kDusk + kTwilight)
    return 100 + (m - kDusk) / kStepMinutes;
  return m >= kDawn + kTwilight && m < kDusk ? 1 : 0;
}

void Daylight::colour_at(uint8_t index, int minute, uint8_t* r, uint8_t* g, uint8_t* b) const
{
  const Light l = light_at(minute);
  const uint8_t* day = &day_[index * 3];
  uint8_t* out[3] = {r, g, b};
  if (has(glows_, index))
  {
    const uint8_t* night = &night_[index * 3];
    for (int k = 0; k < 3; ++k)
      *out[k] = clamp8(static_cast<float>(day[k]) * l.sun +
                       static_cast<float>(night[k]) * (1.0f - l.sun));
    return;
  }
  for (int k = 0; k < 3; ++k)
  {
    const float dark = kNight[k] + (1.0f - kNight[k]) * l.sun;
    const float warm = 1.0f + (kWarm[k] - 1.0f) * l.warm * 0.7f;
    *out[k] = clamp8(static_cast<float>(day[k]) * dark * warm);
  }
}

bool Daylight::apply(gfx::Palette& p, int minute, bool force)
{
  const int step = step_of(minute);
  if (step == step_ && !force)
    return false;
  step_ = step;
  for (int i = 0; i < 256; ++i)
  {
    const uint8_t index = static_cast<uint8_t>(i);
    if (!has(used_, index))
      continue;
    uint8_t r, g, b;
    colour_at(index, minute, &r, &g, &b);
    p.set(index, r, g, b);
  }
  return true;
}

}  // namespace iso
