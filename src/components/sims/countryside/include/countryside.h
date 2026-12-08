#pragma once

#include <array>
#include <cstdint>

#include "gfx/rect.h"
#include "iso/daylight.h"
#include "iso/draw.h"
#include "iso/projection.h"
#include "iso/props.h"
#include "sim/simulation.h"

namespace countryside
{

// Countryside: farmland seen isometrically. A river winds across the top,
// with meadow beyond; a farmhouse and a barn stand in their yard in the
// middle, with a track out past a low hill, and fields of wheat, green crops
// and ploughed earth below; trees all about. A tractor works a field row by row (by day),
// sheep wander and graze, and the light follows the time of day (a day
// passes in twelve minutes), with the farmhouse windows lit at night. A tap
// on the grass calls the sheep over.
//
// The first scene built on the `iso` component.
class Countryside : public sim::Simulation, private iso::Terrain, private iso::PropPainter
{
 public:
  const char* name() const override
  {
    return "Countryside";
  }
  const char* description() const override
  {
    return "Fields, farm and river";
  }

  bool begin(sim::Context& ctx) override;
  void step(sim::Context& ctx, uint32_t dt_ms) override;
  void tap(sim::Context& ctx, int x, int y) override;

  // For tests.
  int minute() const  // the time of day, in minutes past midnight
  {
    return static_cast<int>(day_ms_ / kMsPerMinute) % 1440;
  }
  int props() const
  {
    return props_.count();
  }
  int sheep() const;
  float tractor_u() const
  {
    return tractor_.u;
  }
  bool sheep_on_grass() const;  // every sheep is on grass it may walk on

  // The ground's kinds of tile.
  enum Ground : uint8_t
  {
    kGrass,
    kMeadow,
    kWheat,
    kCrop,
    kPlough,
    kWater,
    kBank,
    kTrack,
    kYard,
  };

 private:
  static constexpr int kMapSize = 28;  // covers the screen either way round
  static constexpr int kMaxProps = 72;
  static constexpr int kSheep = 6;
  static constexpr int kMaxDrawn = 64;
  static constexpr uint32_t kMsPerMinute = 500;  // a day in 12 minutes

  struct Field
  {
    int col0, row0, col1, row1;  // tiles, inclusive
    uint8_t kind;
  };

  struct Tractor
  {
    float u, v;
    int dir;       // +1 or -1 along u
    float lane;    // the v it works along
    bool turning;  // moving over to the next lane
  };

  struct Sheep
  {
    float u, v;
    float tu, tv;  // where it is going
    uint16_t graze_ms;
    bool along_u;  // facing along u (else v)
    bool back;     // facing -u or -v
  };

  // iso::Terrain
  uint8_t top(int col, int row, int x, int y, float u, float v) const override;
  uint8_t side(int col, int row, bool left, int x, int y, int depth) const override;
  // iso::PropPainter
  gfx::Rect paint(gfx::Canvas& c, const iso::Prop& prop) override;

  void make_land(sim::Rng& rng);
  void set_colours(sim::Context& ctx);
  bool walkable(float u, float v) const;
  int river_col(int row) const;          // the river's eastern water tile in a row
  float ground(float u, float v) const;  // the height under a point
  void move_tractor(float dt);
  void move_sheep(sim::Context& ctx, float dt);
  gfx::Rect draw_tractor(gfx::Canvas& c);
  gfx::Rect draw_sheep(gfx::Canvas& c, const Sheep& s);
  void add_drawn(sim::Context& ctx, const gfx::Rect& r);

  iso::Projection proj_;
  iso::Map map_;
  iso::Props<kMaxProps> props_;
  iso::Daylight light_;
  std::array<Field, 3> fields_{};
  Tractor tractor_{};
  int tractor_field_ = 0;
  std::array<Sheep, kSheep> sheep_{};
  std::array<gfx::Rect, kMaxDrawn> drawn_{};
  int drawn_count_ = 0;
  uint32_t day_ms_ = 0;  // time of day
  uint32_t seed_ = 0;    // for the ground's texture
  float river_ = 0;      // the phase of its bends
  std::array<uint32_t, (kMapSize * kMapSize + 31) / 32>
      blocked_{};  // tiles with a tree or a building
};

}  // namespace countryside
