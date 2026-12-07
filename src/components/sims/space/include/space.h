#pragma once

#include <array>
#include <cstdint>
#include <memory>

#include "gfx/palette.h"
#include "gfx/rect.h"
#include "sim/simulation.h"

namespace space
{

// Space: stars drifting right to left in three parallax layers behind two
// slowly drifting planets of varied kinds and distant galaxies and star
// clusters, with ships crossing now and then. A tap toggles warp speed.
// Events: a meteor shower, a comet, a supernova, a jump through hyperspace
// to a new view, a superweapon that turns a planet into a cloud of debris,
// and a special ship that stops, then warps away.
class Space : public sim::Simulation
{
 public:
  const char* name() const override
  {
    return "Space";
  }
  const char* description() const override
  {
    return "Drift in space";
  }

  bool begin(sim::Context& ctx) override;
  void end() override;
  void step(sim::Context& ctx, uint32_t dt_ms) override;
  void tap(sim::Context& ctx, int x, int y) override;

  int event_count() const override;
  const sim::Event* events() const override;
  void start_event(sim::Context& ctx, int index) override;
  bool event_running() const override;

  enum class Kind : uint8_t
  {
    kDart,
    kShuttle,
    kHauler,
    kWedge,
    kSaucer,
    kSeedship,
    kCube,
    kExplorer,  // only in Warp away
    kTramp,     // only in Warp away
    kCount,
  };

  // Distant objects behind the stars.
  enum class Deep : uint8_t
  {
    kSpiral,
    kBarred,  // a spiral with a bar across its core
    kElliptical,
    kIrregular,
    kGlobular,  // a dense ball of stars
    kOpen,      // a loose scatter of bright stars
    kCount,
  };

  // Kinds of planet, each with its own colours and surface.
  enum class Look : uint8_t
  {
    kGasGiant,  // cream, tan and brown bands with a storm spot
    kOcean,     // seas, continents, clouds and polar caps
    kRocky,     // rust and basalt with pale dust and polar caps
    kIceGiant,  // soft blue bands and a dark spot
    kIce,       // pale, with blue cracks
    kDesert,    // sand and dunes
    kToxic,     // violet swirls
    kCount,
  };

  // For tests.
  int ships() const;
  float planet_x(int i) const
  {
    return planets_[i].x;
  }
  bool planet_broken(int i) const
  {
    return planets_[i].broken;
  }
  int deep_count() const
  {
    return deep_count_;
  }

 private:
  static constexpr int kNumStars = 120;
  static constexpr int kMaxShips = 24;
  static constexpr int kMaxMeteors = 24;
  static constexpr int kMaxDebris = 32;
  static constexpr int kMaxDrawn = kMaxShips + kMaxMeteors + kMaxDebris + 6;

  struct Star
  {
    int32_t x;  // in 1/256 pixels
    int16_t y;
    uint8_t depth;  // 0 (far) .. 2 (near)
  };

  struct Planet
  {
    float x;  // centre; drifts left
    int16_t y;
    int16_t r;
    int16_t drawn_x;  // where it was last drawn
    Look look;
    uint32_t seed;  // its surface pattern
    bool ringed;
    bool broken;  // after a planet killer: a cloud of debris
  };

  struct Ship
  {
    float x, y;  // top-left
    float vx;    // pixels per second; negative flies left (sprite mirrored)
    float bob;   // phase, for the saucer's wobble
    Kind kind;
    bool alive;
  };

  struct DeepObject
  {
    Deep kind;
    int16_t x, y, r;
    float ratio;  // a galaxy's tilt: its minor axis over its major one
    float angle;
    uint32_t seed;
  };

  struct Meteor
  {
    float x, y, vx, vy;
    bool alive;
  };

  struct Debris
  {
    float x, y, vx, vy;
    int16_t life_ms;  // 0 when unused
    uint8_t colour;
  };

  // Stars.
  void place(Star& star, sim::Context& ctx, bool anywhere);
  gfx::Rect star_rect(const Star& star, const int* streak) const;
  void draw_star(const Star& star, sim::Context& ctx, bool erase, const int* streak);

  // Planets: each is rendered once into its own image (a planet's surface
  // is too slow to compute every time it drifts a pixel) and copied onto the
  // background.
  void make_planet(sim::Context& ctx, int i, bool entering);
  void half_size(const Planet& pl, int* hw, int* hh) const;
  gfx::Rect planet_rect(const Planet& pl) const;
  void render_planet(int i);
  void blit_planet(sim::Context& ctx, int i);
  void repaint_planets(sim::Context& ctx);  // the background, from scratch
  void drift_planets(sim::Context& ctx, float dt);
  // Background colours (sky, planets, ring, stars), each blended towards
  // white by `white` (the hyperspace flash) or its planet's own glow.
  void set_colours(gfx::Palette& p, float white);

  // Ships and events.
  bool launch(Kind kind, float x, float y, float vx);
  void launch_random(sim::Context& ctx);
  void new_view(sim::Context& ctx);  // hyperspace's arrival
  void warp_away(sim::Context& ctx, float dt);

  // Deep sky: fixed, far behind everything; redrawn wherever a planet moves.
  void make_deep(sim::Context& ctx);
  void draw_deep(sim::Context& ctx, const DeepObject& d, const gfx::Rect& clip);
  void backdrop(sim::Context& ctx, const gfx::Rect& r);  // sky and deep sky in r
  void hyperspace(sim::Context& ctx, uint32_t dt_ms);
  void planet_killer(sim::Context& ctx, uint32_t dt_ms);
  void update(sim::Context& ctx, float dt);
  void redraw(sim::Context& ctx);

  std::array<Star, kNumStars> stars_{};
  std::array<Planet, 2> planets_{};  // 0: big, partly off the side; 1: small
  std::array<DeepObject, 3> deep_{};
  int deep_count_ = 0;
  std::array<float, 2> planet_glow_{};
  std::array<std::unique_ptr<uint8_t[]>, 2> image_;  // each planet's rendering
  std::array<int, 2> image_w_{};
  std::array<int, 2> image_h_{};
  std::array<Ship, kMaxShips> ships_{};
  std::array<Meteor, kMaxMeteors> meteors_{};
  std::array<Debris, kMaxDebris> debris_{};
  std::array<gfx::Rect, kMaxDrawn> drawn_{};
  int drawn_count_ = 0;
  bool warp_ = false;
  int width_ = 0;
  int height_ = 0;
  uint32_t ms_ = 0;              // time since begin(), for animation
  uint32_t next_ship_ms_ = 0;    // until the next ship crosses by itself
  std::array<int, 3> streak_{};  // star streak length per depth, as drawn last step

  // Events.
  uint32_t shower_ms_ = 0;  // meteor shower time left
  uint32_t next_meteor_ms_ = 0;
  bool comet_ = false;
  float comet_x_ = 0, comet_y_ = 0, comet_vx_ = 0, comet_vy_ = 0;
  uint32_t nova_ms_ = 0;  // supernova time left
  int16_t nova_x_ = 0, nova_y_ = 0;
  int32_t hyper_ms_ = -1;  // hyperspace time so far, -1 when not jumping
  float hyper_mult_ = 1;   // star speed multiplier
  uint8_t hyper_stage_ = 0;
  int32_t kill_ms_ = -1;  // planet killer time so far, -1 when idle
  int kill_target_ = -1;  // planet index, or -1: the beam misses
  int16_t beam_x0_ = 0, beam_y0_ = 0, beam_x1_ = 0, beam_y1_ = 0;

  // Warp away: a special ship comes in, stops, then jumps away.
  enum class Warp : uint8_t
  {
    kIdle,
    kArriving,
    kHolding,
    kJumping,
    kFading,  // gone; its streak and flash fade
  };
  Warp warp_stage_ = Warp::kIdle;
  Kind warp_kind_ = Kind::kExplorer;
  float warp_x_ = 0, warp_y_ = 0, warp_vx_ = 0, warp_stop_x_ = 0;
  float warp_from_x_ = 0;  // where it jumped
  int32_t warp_ms_ = 0;    // time in the current stage
};

}  // namespace space
