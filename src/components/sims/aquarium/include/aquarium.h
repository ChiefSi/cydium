#pragma once

#include <array>
#include <cstdint>

#include "gfx/rect.h"
#include "sim/simulation.h"

namespace aquarium
{

// Aquarium: a tank over sand and rocks, with swaying kelp, light from the
// surface and a stream of bubbles. Creatures come and go from the sides, so
// only some are in view at once: fish (tetras in schools of three colours),
// prawns darting, seahorses hovering by the kelp; a starfish, a
// lobster and hermit crabs on the sand. A tap drops food of a random kind;
// each creature eats only the kinds it likes. Events: a feeding, a shark
// passing (swimmers keep out of a danger zone ahead of it; the pufferfish
// blows itself up), a plankton bloom. All creatures are drawn at double size.
class Aquarium : public sim::Simulation
{
 public:
  const char* name() const override
  {
    return "Aquarium";
  }
  const char* description() const override
  {
    return "Fish, plants and bubbles";
  }

  bool begin(sim::Context& ctx) override;
  void step(sim::Context& ctx, uint32_t dt_ms) override;
  void tap(sim::Context& ctx, int x, int y) override;

  int event_count() const override;
  const sim::Event* events() const override;
  void start_event(sim::Context& ctx, int index) override;
  bool event_running() const override;

  enum class Kind : uint8_t
  {
    kTetra,  // three colours of tetra, each in its own school
    kLemon,
    kEmber,
    kClown,
    kGold,
    kPuffer,
    kPrawn,
    kSeahorse,
    kStarfish,
    kLobster,
    kHermit,
    kCount,
  };

  // For tests.
  int creatures() const;
  int food() const;
  int eaten() const
  {
    return eaten_;
  }
  int arrivals() const
  {
    return arrivals_;
  }
  int departures() const
  {
    return departures_;
  }
  int count(Kind k) const;  // how many of a kind are in the tank
  // The least distance (pixels) any swimmer came to the danger zone's
  // centre ahead of the shark, while a shark was passing.
  float closest_to_shark() const
  {
    return closest_;
  }

 private:
  static constexpr int kScale = 2;  // every creature is drawn at double size
  static constexpr int kMaxCreatures = 30;
  static constexpr int kSchools = 3;  // one per colour of tetra
  static constexpr int kMaxFood = 40;
  static constexpr int kMaxBubbles = 24;
  static constexpr int kMaxPlankton = 60;
  static constexpr int kMaxPlants = 6;
  static constexpr int kMaxDrawn =
      kMaxCreatures + kMaxFood + kMaxBubbles + kMaxPlankton + kMaxPlants + 4;

  struct Creature
  {
    float x, y;    // top-left, on screen
    float vx, vy;  // pixels per second
    float tx, ty;  // where it is heading
    float phase;   // for bobbing and jetting
    Kind kind;
    bool alive;
    bool left;          // facing left
    bool arriving;      // still coming in from the side
    bool leaving;       // on its way out of the side
    uint16_t think_ms;  // until it picks somewhere new (or, crawling, stops pausing)
    uint16_t full_ms;   // just ate: not hungry for a while
    uint16_t puff_ms;   // pufferfish: blown up for this long
    uint32_t stay_ms;   // until it leaves
  };

  struct Flake
  {
    float x, y;
    float phase;
    uint16_t rest_ms;  // on the sand, before it goes
    uint8_t type;      // red flake, green flake or yellow pellet
    bool alive;
  };

  struct Bubble
  {
    float x, y;
    float phase;
    uint8_t size;
    bool alive;
  };

  struct Speck
  {
    float x, y;
    bool alive;
  };

  struct Plant
  {
    int16_t x;
    int16_t h;
    float phase;
    uint8_t shade;  // which of two greens
  };

  void draw_tank(sim::Context& ctx);
  // A creature of a kind: in view, or (arriving) just off the side (-1 left,
  // 1 right); at height y, or anywhere in its zone if y < 0.
  Creature* add(sim::Context& ctx, Kind kind, bool arriving, int side, float y);
  void arrive(sim::Context& ctx, bool in_view);  // someone new, if there is room
  void leave(Creature& c, int side);             // off the side (0: the nearer)
  int width_of(Kind k) const;
  int height_of(Kind k) const;
  void think(Creature& c, sim::Context& ctx);
  void move(Creature& c, float dt, sim::Context& ctx);
  void danger_zone(float* x, float* y) const;                 // the centre, ahead of the shark
  bool dodge(const Creature& c, float* tx, float* ty) const;  // away from the shark
  int nearest_food(const Creature& c, bool on_sand) const;
  void drop_food(sim::Context& ctx, int x, int y, int n, int spread, uint8_t type);
  void update(sim::Context& ctx, float dt);
  void redraw(sim::Context& ctx);
  void draw_plant(sim::Context& ctx, const Plant& pl);

  std::array<Creature, kMaxCreatures> creatures_{};
  std::array<Flake, kMaxFood> food_{};
  std::array<Bubble, kMaxBubbles> bubbles_{};
  std::array<Speck, kMaxPlankton> plankton_{};
  std::array<Plant, kMaxPlants> plants_{};
  int plant_count_ = 0;
  std::array<gfx::Rect, kMaxDrawn> drawn_{};
  int drawn_count_ = 0;
  int width_ = 0;
  int height_ = 0;
  int sand_top_ = 0;   // the sand's highest row
  int bubbler_x_ = 0;  // the air stone
  uint32_t ms_ = 0;
  uint32_t next_bubble_ms_ = 0;
  uint32_t next_arrival_ms_ = 0;
  int crowd_ = 0;  // how many creatures the tank holds at the moment

  // A school of tetras: where it gathers, and when it moves on or leaves.
  struct School
  {
    float x, y;
    uint32_t move_ms;  // until it gathers somewhere else
    uint32_t stay_ms;  // until it leaves
    bool leaving;
  };
  std::array<School, kSchools> schools_{};

  int eaten_ = 0;
  int arrivals_ = 0;
  int departures_ = 0;
  float closest_ = 1e9f;

  // Events.
  bool shark_ = false;
  float shark_x_ = 0, shark_y_ = 0, shark_vx_ = 0;
  uint32_t bloom_ms_ = 0;  // plankton still coming
};

}  // namespace aquarium
