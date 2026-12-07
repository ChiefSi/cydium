#pragma once

#include <array>
#include <cstdint>

#include "gfx/rect.h"
#include "terrain.h"
#include "world.h"

namespace walkers
{

// One move of a level's solution: give `skill` to a walker whose feet are on
// row `y` within [x0, x1] (and facing `dir`, unless 0). The step has worked
// once any walker's feet reach `success`.
struct PlanStep
{
  Skill skill;
  int8_t dir;
  int8_t after;   // step that must have worked first, or -1
  bool critical;  // walkers die if it comes too late
  int16_t y;
  int16_t x0;
  int16_t x1;
  gfx::Rect success;  // a walker here; for a wall builder, a solid pixel here
};

struct Level
{
  static constexpr int kMaxSteps = 16;
  static constexpr int kMaxLava = 8;

  uint32_t seed = 0;
  LevelParams params;                       // skills holds the planned counts
  std::array<PlanStep, kMaxSteps> steps{};  // in route order
  int step_count = 0;
  int hatch_x = 0;  // centre of the hatch's bottom edge
  int hatch_y = 0;
  int goal_x = 0;  // centre of the door's bottom edge (on the floor)
  int goal_y = 0;
  int challenges = 0;                      // obstacles that need a skill
  std::array<gfx::Rect, kMaxLava> lava{};  // areas holding lava, to redraw as it flows
  int lava_count = 0;
};

// How much of a kind of feature levels get: the Walkers Lava and Walls
// settings.
enum class Amount : uint8_t
{
  kNone,
  kFew,
  kNormal,
  kMany,
};

struct Options
{
  Amount lava = Amount::kNormal;   // lava pits, lavafalls, lava in gaps
  Amount walls = Amount::kNormal;  // stalagmites, boulders and columns
};

// Draws a random level for `seed` into the terrain and describes it in
// `out`. Keeps the hatch and goal out of `avoid` (the menu icon). Returns
// false if this seed didn't give a usable layout; try another.
bool generate(uint32_t seed, Terrain& terrain, const gfx::Rect& avoid, Level* out,
              const Options& options = {});

}  // namespace walkers
