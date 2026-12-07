#pragma once

#include <array>
#include <cstdint>

#include "field.h"
#include "gfx/rect.h"
#include "sim/simulation.h"

namespace colliders
{

// Colliders: balls bounce around a dark grid. Grab one and throw it; when
// two collide the slower one splits in two, a little faster, and after
// kDivisions divisions it pops. A held ball doesn't split. The on-screen +
// button adds a ball in a random colour; an empty field gets a new ball
// after a moment.
class Colliders : public sim::Simulation
{
 public:
  const char* name() const override
  {
    return "Colliders";
  }
  const char* description() const override
  {
    return "Bouncing balls";
  }

  bool begin(sim::Context& ctx) override;
  void step(sim::Context& ctx, uint32_t dt_ms) override;
  void touch(sim::Context& ctx, sim::Touch phase, int x, int y) override;

  const Field& field() const
  {
    return field_;
  }
  // The New ball button, in a bottom corner clear of the menu icon.
  const gfx::Rect& button() const
  {
    return button_;
  }

 private:
  static constexpr int kStartBalls = 5;
  static constexpr int kMaxEffects = Field::kMaxPops;
  static constexpr int kMaxDrawn = Field::kMaxBalls + kMaxEffects;

  struct Effect  // a ball's last pop: a widening ring
  {
    int16_t x, y;
    uint8_t colour;
    uint16_t age_ms;  // 0 when unused
  };

  void new_ball(sim::Context& ctx);
  void draw_button(sim::Context& ctx);
  uint8_t free_colour(sim::Context& ctx);
  void redraw(sim::Context& ctx);

  Field field_;
  std::array<Effect, kMaxEffects> effects_{};
  std::array<gfx::Rect, kMaxDrawn> drawn_{};
  int drawn_count_ = 0;
  uint32_t empty_ms_ = 0;
  gfx::Rect button_;
};

}  // namespace colliders
