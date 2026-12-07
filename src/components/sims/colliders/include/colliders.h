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
// kDivisions divisions it pops. A held ball doesn't split. The menu's New
// ball action adds one in a random colour; an empty field gets a new ball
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
    return "Throw balls; the slower one splits";
  }

  bool begin(sim::Context& ctx) override;
  void step(sim::Context& ctx, uint32_t dt_ms) override;
  void touch(sim::Context& ctx, sim::Touch phase, int x, int y) override;

  int action_count() const override
  {
    return 1;
  }
  const char* action_name(int index) const override
  {
    (void)index;
    return "New ball";
  }
  void action(sim::Context& ctx, int index) override;

  const Field& field() const
  {
    return field_;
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
  uint8_t free_colour(sim::Context& ctx);
  void redraw(sim::Context& ctx);

  Field field_;
  std::array<Effect, kMaxEffects> effects_{};
  std::array<gfx::Rect, kMaxDrawn> drawn_{};
  int drawn_count_ = 0;
  uint32_t empty_ms_ = 0;
};

}  // namespace colliders
