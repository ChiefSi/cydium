#include <cstdio>

#include "art.h"
#include "autopilot.h"
#include "gfx.h"
#include "level.h"
#include "terrain.h"
#include "unity.h"
#include "world.h"

namespace
{

using dwarves::LevelParams;
using dwarves::Material;
using dwarves::Skill;
using dwarves::State;
using dwarves::Terrain;
using dwarves::World;

constexpr int kW = 240;
constexpr int kH = 274;  // play area in portrait
constexpr int kFloor = 200;

// A layer with a play area of kW x kH, sky everywhere.
struct Fixture
{
  gfx::IndexedLayer layer;
  Terrain terrain;
  World world;

  Fixture()
  {
    layer.begin(240, 320);
    terrain.attach(layer, kH);
    terrain.clear();
  }

  void fill(int x, int y, int w, int h, Material m)
  {
    for (int yy = y; yy < y + h; ++yy)
      for (int xx = x; xx < x + w; ++xx)
        if (xx >= 0 && xx < kW && yy >= 0 && yy < kH)
          terrain.pixel(xx, yy) = m == Material::kDirt      ? dwarves::pal::kDirtFirst
                                  : m == Material::kGranite ? dwarves::pal::kGraniteFirst
                                  : m == Material::kLava    ? dwarves::lava_index(xx, yy)
                                                            : terrain.backdrop(xx, yy);
  }

  // One dwarf standing at (x, y) facing dir, unlimited skills.
  void start(int x, int y, int dir, int total = 1, int interval = 20)
  {
    LevelParams p;
    p.total = total;
    p.needed = total;
    p.first_spawn = 0;
    p.spawn_interval = interval;
    p.spawn_x = x;
    p.spawn_y = y;
    p.spawn_dir = static_cast<int8_t>(dir);
    p.goal = {-100, -100, 1, 1};
    p.skills.fill(dwarves::kUnlimited);
    world.start(terrain, p, 1);
  }

  void run(int ticks)
  {
    for (int i = 0; i < ticks; ++i)
      world.tick();
  }

  const dwarves::Dwarf& w(int i = 0)
  {
    return world.dwarf(i);
  }
};

void test_walks_and_turns_at_walls()
{
  Fixture f;
  f.fill(0, kFloor, kW, 20, Material::kDirt);
  f.fill(120, kFloor - 8, 6, 8, Material::kGranite);  // too tall to step up
  f.start(100, kFloor - 1, 1);
  f.run(2);
  TEST_ASSERT_EQUAL(State::kWalking, f.w().state);
  f.run(30);
  TEST_ASSERT_TRUE(f.w().x < 120);
  TEST_ASSERT_EQUAL(-1, f.w().dir);
  // The screen's left edge is a wall too.
  f.run(200);
  TEST_ASSERT_TRUE(f.w().x >= 0);
  TEST_ASSERT_TRUE(f.w().active());
}

void test_steps_up_small_ledges()
{
  Fixture f;
  f.fill(0, kFloor, kW, 20, Material::kDirt);
  f.fill(120, kFloor - 4, 60, 4, Material::kDirt);  // a 4 px step
  f.start(100, kFloor - 1, 1);
  f.run(40);
  TEST_ASSERT_EQUAL(kFloor - 5, f.w().y);
  TEST_ASSERT_EQUAL(1, f.w().dir);
}

void test_falls_and_splat()
{
  Fixture safe;
  safe.fill(0, kFloor, kW, 20, Material::kDirt);
  safe.start(100, kFloor - 50, 1);
  safe.run(40);
  TEST_ASSERT_EQUAL(State::kWalking, safe.w().state);

  Fixture high;
  high.fill(0, kFloor, kW, 20, Material::kDirt);
  high.start(100, kFloor - 80, 1);
  high.run(60);
  TEST_ASSERT_EQUAL(State::kDead, high.w().state);
  TEST_ASSERT_EQUAL(1, high.world.lost());
}

// A ledge ending at x = 120 over a 64 px drop (a splat without a ladder).
constexpr int kLedgeEnd = 120;
constexpr int kLower = kFloor + 64;  // inside the kH play area

void ledge(Fixture& f)
{
  f.fill(0, kFloor, kLedgeEnd, 12, Material::kDirt);
  f.fill(0, kLower, kW, 12, Material::kDirt);
}

void test_ladder_takes_everyone_down()
{
  Fixture f;
  ledge(f);
  f.start(100, kFloor - 1, 1, 3, 15);
  f.world.tick();
  TEST_ASSERT_TRUE(f.world.assign(0, Skill::kLadder));
  TEST_ASSERT_EQUAL(State::kWalking, f.w().state);  // carries it to the edge
  f.run(40);                                        // 20 ticks to the edge, 16 to unroll 64 rows
  // Unrolled from the first open column down to the lower floor.
  TEST_ASSERT_TRUE(f.terrain.ladder(kLedgeEnd, kFloor));
  TEST_ASSERT_TRUE(f.terrain.ladder(kLedgeEnd, kLower - 1));
  TEST_ASSERT_TRUE(f.terrain.ladder(kLedgeEnd + 2, kLower - 1));
  TEST_ASSERT_FALSE(f.terrain.solid(kLedgeEnd, kFloor + 40));  // walked through
  f.run(200);
  TEST_ASSERT_EQUAL(3, f.world.count());
  TEST_ASSERT_EQUAL(0, f.world.lost());
  for (int i = 0; i < 3; ++i)
  {
    TEST_ASSERT_EQUAL(State::kWalking, f.w(i).state);
    TEST_ASSERT_EQUAL(kLower - 1, f.w(i).y);
    TEST_ASSERT_FALSE(f.w(i).rope);
  }
}

void test_ladder_at_the_first_ledge()
{
  Fixture f;
  f.fill(0, kFloor, 110, 12, Material::kDirt);
  f.fill(110, kFloor + 4, kLedgeEnd - 110, 12, Material::kDirt);  // a 4 px ledge first
  f.fill(0, kLower, kW, 12, Material::kDirt);
  f.start(100, kFloor - 1, 1);
  f.world.tick();
  TEST_ASSERT_TRUE(f.world.assign(0, Skill::kLadder));
  f.run(15);  // a short ladder down the small ledge
  TEST_ASSERT_TRUE(f.terrain.ladder(110, kFloor));
  TEST_ASSERT_TRUE(f.terrain.ladder(110, kFloor + 3));
  TEST_ASSERT_TRUE(f.terrain.solid(110, kFloor + 4));
  TEST_ASSERT_FALSE(f.w().rope);
  TEST_ASSERT_EQUAL(kFloor + 3, f.w().y);
  f.run(200);  // no coil left for the deep drop after it
  TEST_ASSERT_FALSE(f.terrain.ladder(kLedgeEnd, kFloor + 4));
  TEST_ASSERT_EQUAL(State::kDead, f.w().state);
}

void test_falling_dwarf_grabs_a_ladder()
{
  Fixture f;
  f.fill(0, kLower, kW, 12, Material::kDirt);
  for (int y = 40; y < kLower; ++y)
    f.terrain.ladder_row(100, 1, y);
  f.start(100, 20, 1);  // drops 20 px onto it, then climbs the rest
  f.run(200);
  TEST_ASSERT_EQUAL(State::kWalking, f.w().state);
  TEST_ASSERT_EQUAL(0, f.world.lost());
}

void test_ladder_without_a_floor()
{
  Fixture f;
  f.fill(0, kFloor, kLedgeEnd, 12, Material::kDirt);  // nothing below
  f.start(100, kFloor - 1, 1);
  f.world.tick();
  TEST_ASSERT_TRUE(f.world.assign(0, Skill::kLadder));
  f.run(200);
  TEST_ASSERT_TRUE(f.terrain.ladder(kLedgeEnd, kH - 1));  // down to the bottom
  TEST_ASSERT_EQUAL(State::kDead, f.w().state);           // and off its end
}

void test_falling_out_of_the_bottom_kills()
{
  Fixture f;
  f.start(100, 100, 1);
  f.run(100);
  TEST_ASSERT_EQUAL(State::kDead, f.w().state);
  TEST_ASSERT_TRUE(f.world.finished());
  TEST_ASSERT_FALSE(f.world.won());
}

void test_digger_leaves_no_floating_bumps()
{
  Fixture f;
  f.fill(0, kFloor, kW, 12, Material::kDirt);
  f.fill(0, kFloor + 40, kW, 12, Material::kDirt);
  f.fill(102, kFloor - 2, 3, 2, Material::kDirt);  // a bump beside the hole
  f.start(100, kFloor - 1, 1);
  f.world.tick();
  TEST_ASSERT_TRUE(f.world.assign(0, Skill::kDigger));
  f.run(60);
  TEST_ASSERT_EQUAL(kFloor + 39, f.w().y);
  for (int y = kFloor - 2; y < kFloor; ++y)
    for (int x = 96; x <= 104; ++x)
      TEST_ASSERT_FALSE(f.terrain.solid(x, y));
}

void test_digger()
{
  Fixture f;
  f.fill(0, kFloor, kW, 12, Material::kDirt);
  f.fill(0, kFloor + 40, kW, 12, Material::kDirt);
  f.start(100, kFloor - 1, 1);
  f.world.tick();
  TEST_ASSERT_TRUE(f.world.assign(0, Skill::kDigger));
  f.run(60);
  TEST_ASSERT_EQUAL(State::kWalking, f.w().state);
  TEST_ASSERT_EQUAL(kFloor + 39, f.w().y);  // through to the floor below
  TEST_ASSERT_EQUAL(Material::kAir, f.terrain.at(100, kFloor + 5));

  // Granite stops a digger.
  Fixture m;
  m.fill(0, kFloor, kW, 12, Material::kGranite);
  m.start(100, kFloor - 1, 1);
  m.world.tick();
  TEST_ASSERT_TRUE(m.world.assign(0, Skill::kDigger));
  m.run(4);
  TEST_ASSERT_EQUAL(State::kWalking, m.w().state);
  TEST_ASSERT_EQUAL(kFloor - 1, m.w().y);
}

void test_builder_climbs_a_wall()
{
  Fixture f;
  f.fill(0, kFloor, kW, 12, Material::kDirt);
  f.fill(140, kFloor - 10, 8, 10, Material::kGranite);  // 10 px wall
  f.start(124, kFloor - 1, 1);                          // 16 px from it
  f.world.tick();
  TEST_ASSERT_TRUE(f.world.assign(0, Skill::kBuilder));
  f.run(80);
  TEST_ASSERT_TRUE(f.w().x > 148);  // over the wall
  TEST_ASSERT_TRUE(f.w().active());
}

void test_builder_bridges_a_gap()
{
  Fixture f;
  f.fill(0, kFloor, 100, 12, Material::kDirt);
  f.fill(116, kFloor, kW - 116, 12, Material::kDirt);  // 16 px gap, open below
  f.start(98, kFloor - 1, 1);
  f.world.tick();
  TEST_ASSERT_TRUE(f.world.assign(0, Skill::kBuilder));
  f.run(100);
  TEST_ASSERT_TRUE(f.w().active());
  TEST_ASSERT_TRUE(f.w().x > 120);
  TEST_ASSERT_EQUAL(kFloor - 1, f.w().y);
}

void test_wall_builder_turns_dwarves()
{
  Fixture f;
  f.fill(0, kFloor, kW, 12, Material::kDirt);
  f.start(100, kFloor - 1, 1, 2, 30);
  f.run(12);  // walks to x = 110
  TEST_ASSERT_TRUE(f.world.assign(0, Skill::kWaller));
  const int wx = f.w().x + 2;  // the wall's first column
  f.run(15);
  TEST_ASSERT_TRUE(f.terrain.solid(wx, kFloor - 1));
  TEST_ASSERT_TRUE(f.terrain.solid(wx + 2, kFloor - dwarves::kDwarfH));
  TEST_ASSERT_FALSE(f.terrain.solid(wx, kFloor - dwarves::kDwarfH - 1));
  TEST_ASSERT_EQUAL(State::kWalking, f.w().state);  // turned back, and alive
  TEST_ASSERT_EQUAL(-1, f.w().dir);
  f.run(150);
  TEST_ASSERT_TRUE(f.w(1).x < wx);  // the next dwarf turns at the wall too
  TEST_ASSERT_EQUAL(0, f.world.lost());
}

void test_wall_reaches_the_ground()
{
  Fixture f;
  f.fill(0, kFloor, kW, 12, Material::kDirt);
  f.fill(100, kFloor - 2, 11, 2, Material::kDirt);  // a bump ending at x = 110
  f.start(108, kFloor - 3, 1);
  f.world.tick();
  TEST_ASSERT_TRUE(f.world.assign(0, Skill::kWaller));  // at x = 108, on the bump
  f.run(15);
  // The wall (x 110..112) goes down to the floor past the bump's end.
  TEST_ASSERT_TRUE(f.terrain.solid(112, kFloor - 1));
  TEST_ASSERT_TRUE(f.terrain.solid(112, kFloor - 2));
}

void test_basher_tunnels_through_a_wall()
{
  Fixture f;
  f.fill(0, kFloor, kW, 12, Material::kDirt);
  f.fill(130, kFloor - 40, 20, 40, Material::kDirt);  // too tall to build over
  f.start(100, kFloor - 1, 1);
  f.world.tick();
  TEST_ASSERT_TRUE(f.world.assign(0, Skill::kBasher));  // walks on to the wall first
  f.run(120);
  TEST_ASSERT_EQUAL(State::kWalking, f.w().state);
  TEST_ASSERT_TRUE(f.w().x > 150);
  TEST_ASSERT_EQUAL(kFloor - 1, f.w().y);
  TEST_ASSERT_FALSE(f.terrain.solid(140, kFloor - 5));                    // the tunnel
  TEST_ASSERT_TRUE(f.terrain.solid(140, kFloor - dwarves::kDwarfH - 2));  // above it
  TEST_ASSERT_TRUE(f.terrain.solid(140, kFloor));                         // the floor
}

void test_basher_walks_over_bumps_to_its_wall()
{
  Fixture f;
  f.fill(0, kFloor, kW, 12, Material::kDirt);
  f.fill(110, kFloor - 2, 5, 2, Material::kDirt);  // a bump, walked over
  f.fill(130, kFloor - 40, 20, 40, Material::kDirt);
  f.fill(136, kFloor, 6, 1, Material::kAir);  // a dip in the floor under it, stepped down
  f.start(100, kFloor - 1, 1);
  f.world.tick();
  TEST_ASSERT_TRUE(f.world.assign(0, Skill::kBasher));
  f.run(15);
  TEST_ASSERT_EQUAL(State::kBashing, f.w().state);     // still on its way
  TEST_ASSERT_TRUE(f.terrain.solid(112, kFloor - 1));  // the bump is left alone
  f.run(120);
  TEST_ASSERT_EQUAL(State::kWalking, f.w().state);
  TEST_ASSERT_TRUE(f.w().x > 150);
}

void test_basher_stops_at_granite()
{
  Fixture f;
  f.fill(0, kFloor, kW, 12, Material::kDirt);
  f.fill(120, kFloor - 20, 10, 20, Material::kDirt);
  f.fill(130, kFloor - 20, 6, 20, Material::kGranite);
  f.start(100, kFloor - 1, 1);
  f.world.tick();
  TEST_ASSERT_TRUE(f.world.assign(0, Skill::kBasher));
  f.run(80);
  TEST_ASSERT_FALSE(f.terrain.solid(125, kFloor - 5));  // the dirt is bashed
  TEST_ASSERT_EQUAL(Material::kGranite, f.terrain.at(130, kFloor - 5));
  TEST_ASSERT_EQUAL(State::kWalking, f.w().state);
  TEST_ASSERT_EQUAL(-1, f.w().dir);  // turned at the granite
}

void test_lava_burns_and_builders_bridge_it()
{
  Fixture f;
  f.fill(0, kFloor, kW, 12, Material::kDirt);
  f.fill(120, kFloor, 10, 5, Material::kLava);
  f.start(100, kFloor - 1, 1);
  f.run(40);
  TEST_ASSERT_EQUAL(State::kBurning, f.w().state);
  TEST_ASSERT_FALSE(f.world.can_assign(0, Skill::kDigger));
  f.run(dwarves::kBurnTicks + 1);
  TEST_ASSERT_EQUAL(State::kDead, f.w().state);
  TEST_ASSERT_EQUAL(1, f.world.lost());

  Fixture b;
  b.fill(0, kFloor, kW, 12, Material::kDirt);
  b.fill(120, kFloor, 10, 5, Material::kLava);
  b.start(100, kFloor - 1, 1);
  b.run(15);  // at x = 115, short of the pool
  TEST_ASSERT_TRUE(b.world.assign(0, Skill::kBuilder));
  b.run(120);
  TEST_ASSERT_TRUE(b.w().active());
  TEST_ASSERT_TRUE(b.w().x > 135);
}

void test_lavafall_burns()
{
  Fixture f;
  f.fill(0, kFloor, kW, 12, Material::kDirt);
  f.fill(130, kFloor - 60, 3, 60, Material::kLava);
  f.start(100, kFloor - 1, 1);
  f.run(40);
  TEST_ASSERT_EQUAL(State::kBurning, f.w().state);
  TEST_ASSERT_EQUAL(130, f.w().x);
}

void test_exploder_blasts_dirt()
{
  Fixture f;
  f.fill(0, kFloor, kW, 12, Material::kDirt);
  f.start(100, kFloor - 1, 1);
  f.world.tick();
  TEST_ASSERT_TRUE(f.world.assign(0, Skill::kExploder));
  f.run(dwarves::kFuseTicks + 1);
  TEST_ASSERT_EQUAL(State::kDead, f.w().state);
  TEST_ASSERT_EQUAL(Material::kAir, f.terrain.at(f.w().x, kFloor + 2));
}

void test_exploder_spares_granite()
{
  Fixture f;
  f.fill(0, kFloor, kW, 12, Material::kGranite);
  f.start(100, kFloor - 1, 1);
  f.world.tick();
  TEST_ASSERT_TRUE(f.world.assign(0, Skill::kExploder));
  f.run(dwarves::kFuseTicks + 1);
  TEST_ASSERT_EQUAL(Material::kGranite, f.terrain.at(f.w().x, kFloor));
}

void test_skill_rules_and_counts()
{
  Fixture f;
  f.fill(0, kFloor, kW, 30, Material::kDirt);
  f.start(100, kFloor - 1, 1);
  LevelParams p = f.world.params();
  p.skills = {1, 0, 0, 1, 0, 2};  // digger, builder, basher, exploder, waller, ladder
  f.world.start(f.terrain, p, 1);
  f.world.tick();
  TEST_ASSERT_FALSE(f.world.can_assign(0, Skill::kBuilder));  // none left
  TEST_ASSERT_TRUE(f.world.assign(0, Skill::kLadder));
  TEST_ASSERT_FALSE(f.world.can_assign(0, Skill::kLadder));  // one coil at a time
  TEST_ASSERT_EQUAL(1, f.world.skills_left(Skill::kLadder));
  TEST_ASSERT_TRUE(f.world.assign(0, Skill::kDigger));  // carrying doesn't stop a skill
  TEST_ASSERT_EQUAL(0, f.world.skills_left(Skill::kDigger));
  TEST_ASSERT_TRUE(f.world.can_assign(0, Skill::kExploder));  // a fuse any time
  TEST_ASSERT_FALSE(f.world.can_assign(0, Skill::kWaller));   // none left, and busy digging
}

void test_granite_contrast()
{
  // Each contrast step gives granite different colours; dirt stays as it is.
  gfx::Palette lo, hi;
  dwarves::art::setup_palette(lo, 0);
  dwarves::art::setup_palette(hi, dwarves::art::kMaxContrast);
  TEST_ASSERT_TRUE(lo[dwarves::pal::kGraniteFirst] != hi[dwarves::pal::kGraniteFirst]);
  TEST_ASSERT_EQUAL(lo[dwarves::pal::kDirtFirst], hi[dwarves::pal::kDirtFirst]);
  gfx::Palette mid = lo;
  dwarves::art::set_granite(mid, dwarves::art::kMaxContrast);
  for (int i = 0; i < 256; ++i)
    TEST_ASSERT_EQUAL(hi[i], mid[i]);
}

void test_goal_saves()
{
  Fixture f;
  f.fill(0, kFloor, kW, 12, Material::kDirt);
  f.start(100, kFloor - 1, 1);
  LevelParams p = f.world.params();
  p.goal = {130, kFloor - 4, 4, 4};
  f.world.start(f.terrain, p, 1);
  f.run(60);
  TEST_ASSERT_EQUAL(State::kSaved, f.w().state);
  TEST_ASSERT_TRUE(f.world.finished());
  TEST_ASSERT_TRUE(f.world.won());
}

// Generates levels for many seeds in both orientations and plays each out with
// the checking autopilot. Most seeds must give a level, and nearly every
// level must be winnable (the game only shows ones that are).
// Returns the number of levels made that hold lava.
int generated_levels(int w, int h, const dwarves::Options& options = {})
{
  gfx::IndexedLayer layer;
  TEST_ASSERT_TRUE(layer.begin(w, 320 * 240 / w));
  Terrain terrain;
  terrain.attach(layer, h);
  int made = 0, won = 0, lava = 0;
  constexpr int kSeeds = 300;
  for (uint32_t seed = 1; seed <= kSeeds; ++seed)
  {
    dwarves::Level level;
    if (!dwarves::generate(seed, terrain, {0, 0, 0, 0}, &level, options))
      continue;
    ++made;
    lava += level.lava_count > 0;
    if (options.lava == dwarves::Amount::kNone)
      TEST_ASSERT_EQUAL(0, level.lava_count);
    for (int i = 0; i < level.step_count && options.walls == dwarves::Amount::kNone; ++i)
      TEST_ASSERT_TRUE(level.steps[i].skill != Skill::kBasher);
    TEST_ASSERT_TRUE(level.params.needed <= level.params.total);
    TEST_ASSERT_TRUE(level.params.needed >= 1);
    if (dwarves::verify(level, terrain))
      ++won;
    else
      std::printf("  %dx%d seed %u: not won\n", w, h, static_cast<unsigned>(seed));
  }
  std::printf("%dx%d: %d of %d seeds made levels, %d of those winnable\n", w, h, made, kSeeds, won);
  TEST_ASSERT_TRUE(made >= kSeeds / 3);
  TEST_ASSERT_TRUE(won * 10 >= made * 9);
  return lava;
}

void test_generated_levels_by_amount()
{
  using dwarves::Amount;
  generated_levels(240, 274, {Amount::kNone, Amount::kNone});
  const int normal = generated_levels(240, 274);
  const int many = generated_levels(240, 274, {Amount::kMany, Amount::kMany});
  TEST_ASSERT_TRUE(many > normal);
}

void test_generated_levels_portrait()
{
  generated_levels(240, 274);
}

void test_generated_levels_landscape()
{
  generated_levels(320, 194);
}

}  // namespace

void run_dwarves_tests()
{
  RUN_TEST(test_walks_and_turns_at_walls);
  RUN_TEST(test_steps_up_small_ledges);
  RUN_TEST(test_falls_and_splat);
  RUN_TEST(test_ladder_takes_everyone_down);
  RUN_TEST(test_ladder_at_the_first_ledge);
  RUN_TEST(test_falling_dwarf_grabs_a_ladder);
  RUN_TEST(test_ladder_without_a_floor);
  RUN_TEST(test_falling_out_of_the_bottom_kills);
  RUN_TEST(test_digger);
  RUN_TEST(test_digger_leaves_no_floating_bumps);
  RUN_TEST(test_builder_climbs_a_wall);
  RUN_TEST(test_builder_bridges_a_gap);
  RUN_TEST(test_wall_builder_turns_dwarves);
  RUN_TEST(test_basher_tunnels_through_a_wall);
  RUN_TEST(test_wall_reaches_the_ground);
  RUN_TEST(test_basher_walks_over_bumps_to_its_wall);
  RUN_TEST(test_basher_stops_at_granite);
  RUN_TEST(test_lava_burns_and_builders_bridge_it);
  RUN_TEST(test_lavafall_burns);
  RUN_TEST(test_exploder_blasts_dirt);
  RUN_TEST(test_exploder_spares_granite);
  RUN_TEST(test_skill_rules_and_counts);
  RUN_TEST(test_granite_contrast);
  RUN_TEST(test_goal_saves);
  RUN_TEST(test_generated_levels_portrait);
  RUN_TEST(test_generated_levels_landscape);
  RUN_TEST(test_generated_levels_by_amount);
}
