#include <algorithm>
#include <cstring>

#include "aquarium.h"
#include "colliders.h"
#include "countryside.h"
#include "dwarves.h"
#include "gfx.h"
#include "sim.h"
#include "space.h"
#include "unity.h"

namespace
{

class FakeSurface : public sim::Surface
{
 public:
  FakeSurface()
  {
    bg_.begin(240, 320);
    fg_.begin(240, 320);
  }
  gfx::IndexedLayer& bg() override
  {
    return bg_;
  }
  gfx::IndexedLayer& fg() override
  {
    return fg_;
  }
  gfx::Palette& palette() override
  {
    return palette_;
  }
  void invalidate(const gfx::Rect& r) override
  {
    if (!r.empty())
      ++invalidations;
  }
  void invalidate_all() override
  {
    ++invalidate_alls;
  }
  void rotate()
  {
    const int w = bg_.height(), h = bg_.width();
    bg_.resize(w, h);
    fg_.resize(w, h);
  }

  int invalidations = 0;
  int invalidate_alls = 0;

 private:
  gfx::IndexedLayer bg_;
  gfx::IndexedLayer fg_;
  gfx::Palette palette_;
};

// Records the calls the Manager makes.
class Probe : public sim::Simulation
{
 public:
  explicit Probe(bool ok = true) : ok_(ok) {}
  const char* name() const override
  {
    return "Probe";
  }
  const char* description() const override
  {
    return "test";
  }
  bool begin(sim::Context& ctx) override
  {
    ++begins;
    // The surface must arrive cleared.
    saw_clear = ctx.surface.bg().row(0)[0] == 0 && ctx.surface.fg().row(0)[0] == 0 &&
                ctx.surface.palette()[1] == 0;
    ctx.surface.bg().clear(7);
    ctx.surface.fg().clear(7);
    ctx.surface.palette().set(1, 255, 255, 255);
    return ok_;
  }
  void end() override
  {
    ++ends;
  }
  void step(sim::Context&, uint32_t dt_ms) override
  {
    ++steps;
    last_dt = dt_ms;
  }
  void tap(sim::Context&, int x, int y) override
  {
    tap_x = x;
    tap_y = y;
  }

  int begins = 0, ends = 0, steps = 0, tap_x = -1, tap_y = -1;
  uint32_t last_dt = 0;
  bool saw_clear = false;

 private:
  bool ok_;
};

void test_rng_is_repeatable_and_in_range()
{
  sim::Rng a(42), b(42), zero(0);
  for (int i = 0; i < 100; ++i)
    TEST_ASSERT_EQUAL_UINT32(a.next(), b.next());
  for (int i = 0; i < 1000; ++i)
  {
    const int v = a.range(-3, 5);
    TEST_ASSERT_TRUE(v >= -3 && v <= 5);
    TEST_ASSERT_TRUE(a.below(7) < 7);
    TEST_ASSERT_NOT_EQUAL(0u, zero.next());  // a zero seed still works
  }
  TEST_ASSERT_EQUAL(0, a.below(0));
}

void test_manager_switches_simulations()
{
  FakeSurface s;
  sim::Manager m(s, 1);
  Probe p0, p1;
  TEST_ASSERT_FALSE(m.select(0));  // nothing registered
  TEST_ASSERT_TRUE(m.add(p0));
  TEST_ASSERT_TRUE(m.add(p1));
  TEST_ASSERT_EQUAL(2, m.count());
  TEST_ASSERT_EQUAL(-1, m.active());

  m.step(10);  // nothing active: ignored
  TEST_ASSERT_TRUE(m.select(1));
  TEST_ASSERT_EQUAL(1, m.active());
  TEST_ASSERT_EQUAL(1, p1.begins);
  TEST_ASSERT_TRUE(p1.saw_clear);
  TEST_ASSERT_TRUE(s.invalidate_alls > 0);

  m.step(33);
  m.tap(5, 6);
  TEST_ASSERT_EQUAL(1, p1.steps);
  TEST_ASSERT_EQUAL_UINT32(33, p1.last_dt);
  TEST_ASSERT_EQUAL(5, p1.tap_x);
  TEST_ASSERT_EQUAL(0, p0.steps);

  // Switching ends the old one and hands the new one a cleared surface.
  TEST_ASSERT_TRUE(m.select(0));
  TEST_ASSERT_EQUAL(1, p1.ends);
  TEST_ASSERT_EQUAL(1, p0.begins);
  TEST_ASSERT_TRUE(p0.saw_clear);

  // restart() begins again without end(); out of range selects 0.
  TEST_ASSERT_TRUE(m.restart());
  TEST_ASSERT_EQUAL(2, p0.begins);
  TEST_ASSERT_TRUE(p0.saw_clear);
  TEST_ASSERT_EQUAL(0, p0.ends);
  TEST_ASSERT_TRUE(m.select(200));
  TEST_ASSERT_EQUAL(0, m.active());
}

void test_manager_handles_failed_begin()
{
  FakeSurface s;
  sim::Manager m(s, 1);
  Probe ok, bad(false);
  m.add(ok);
  m.add(bad);
  TEST_ASSERT_FALSE(m.select(1));
  TEST_ASSERT_EQUAL(-1, m.active());
  TEST_ASSERT_EQUAL(1, bad.ends);                // end() still called to free
  TEST_ASSERT_EQUAL_UINT8(0, s.bg().row(0)[0]);  // left blank
  TEST_ASSERT_FALSE(m.restart());
  m.step(10);
  TEST_ASSERT_EQUAL(0, bad.steps);
  TEST_ASSERT_TRUE(m.select(0));
}

// Runs a simulation through both orientations with taps, checking that it
// draws something and keeps invalidating as it animates.
void exercise(sim::Simulation& sim)
{
  FakeSurface s;
  sim::Manager m(s, 1234);
  m.add(sim);
  TEST_ASSERT_TRUE(m.select(0));
  for (int pass = 0; pass < 2; ++pass)
  {
    bool drew_bg = false;
    for (int y = 0; y < s.height() && !drew_bg; ++y)
      for (int x = 0; x < s.width() && !drew_bg; ++x)
        drew_bg = s.bg().row(y)[x] != 0;
    TEST_ASSERT_TRUE(drew_bg);

    s.invalidations = 0;
    for (int i = 0; i < 600; ++i)
    {
      m.step(i % 50 == 0 ? 500 : 33);  // include stalls
      if (i % 97 == 0)
        m.tap((i * 7) % s.width(), (i * 13) % s.height());
    }
    m.tap(s.width() - 1, s.height() - 1);
    m.tap(0, 0);
    m.step(33);
    TEST_ASSERT_TRUE(s.invalidations > 0);

    // Every menu action, then on as normal; indexes out of range are ignored.
    for (int i = 0; i < m.action_count(); ++i)
    {
      TEST_ASSERT_TRUE(m.action_name(i)[0] != 0);
      m.action(i);
      m.step(33);
    }
    m.action(-1);
    m.action(m.action_count());

    s.rotate();
    TEST_ASSERT_TRUE(m.restart());
  }
}

void test_colliders_runs()
{
  colliders::Colliders c;
  TEST_ASSERT_EQUAL(0, c.action_count());  // its New ball is on screen
  exercise(c);
}

void test_colliders_grab_by_touch()
{
  FakeSurface s;
  sim::Manager m(s, 7);
  colliders::Colliders c;
  m.add(c);
  TEST_ASSERT_TRUE(m.select(0));
  const colliders::Ball* target = nullptr;
  for (int i = 0; i < c.field().capacity() && !target; ++i)
    if (c.field().ball(i).alive)
      target = &c.field().ball(i);
  TEST_ASSERT_NOT_NULL(target);
  m.touch(sim::Touch::kDown, static_cast<int>(target->x), static_cast<int>(target->y));
  TEST_ASSERT_TRUE(c.field().held() >= 0);
  m.touch(sim::Touch::kMove, 120, 160);
  m.step(33);
  m.touch(sim::Touch::kUp, 120, 160);
  TEST_ASSERT_EQUAL(-1, c.field().held());
  // A random event (the menu's button): its only one, New ball.
  const int before = c.field().alive();
  m.trigger_random();
  m.step(33);  // events start at the next step
  TEST_ASSERT_EQUAL(before + 1, c.field().alive());
  TEST_ASSERT_EQUAL_STRING("New ball", m.take_started_event());
  TEST_ASSERT_NULL(m.take_started_event());
}

void test_aquarium_runs()
{
  aquarium::Aquarium a;
  TEST_ASSERT_EQUAL(3, a.event_count());
  exercise(a);
}

void test_aquarium_fish_and_events()
{
  using Kind = aquarium::Aquarium::Kind;
  FakeSurface s;
  sim::Manager m(s, 21);
  aquarium::Aquarium a;
  m.add(a);
  TEST_ASSERT_TRUE(m.select(0));
  m.set_event_frequency(sim::Frequency::kOff);
  TEST_ASSERT_TRUE(a.creatures() >= 8 && a.creatures() <= 18);

  // A tap drops food; whoever likes it eats it (or it settles and goes).
  m.tap(120, 100);
  TEST_ASSERT_TRUE(a.food() > 0);
  for (int i = 0; i < 900 && a.food() > 0; ++i)  // up to 30 s
    m.step(33);
  TEST_ASSERT_EQUAL(0, a.food());

  // Each event runs, then ends; at a feeding, all kinds of food fall and
  // some get eaten.
  for (int e = 0; e < a.event_count(); ++e)
  {
    const int eaten = a.eaten();
    m.trigger(e);
    m.step(33);
    TEST_ASSERT_EQUAL_STRING(m.event_name(e), m.take_started_event());
    TEST_ASSERT_TRUE(a.event_running());
    for (int i = 0; i < 2000 && a.event_running(); ++i)
      m.step(33);
    TEST_ASSERT_FALSE(a.event_running());
    if (e == 0)
      TEST_ASSERT_TRUE(a.eaten() > eaten);
    if (e == 1)  // the shark: the swimmers kept clear of its snout
      TEST_ASSERT_TRUE(a.closest_to_shark() > 10.0f);
  }

  // Over ten minutes creatures come and go, never crowding the tank, and
  // there is never more than one starfish.
  int most = 0;
  for (int i = 0; i < 18000; ++i)
  {
    m.step(33);
    most = std::max(most, a.creatures());
    TEST_ASSERT_TRUE(a.count(Kind::kStarfish) <= 1);
  }
  TEST_ASSERT_TRUE(a.arrivals() > 10);
  TEST_ASSERT_TRUE(a.departures() > 10);
  TEST_ASSERT_TRUE(most <= 20);
  TEST_ASSERT_TRUE(a.creatures() > 0);
}

void test_countryside_runs()
{
  countryside::Countryside c;
  TEST_ASSERT_EQUAL(0, c.event_count());
  exercise(c);
}

void test_countryside_day_and_night()
{
  FakeSurface s;
  sim::Manager m(s, 9);
  countryside::Countryside c;
  m.add(c);
  TEST_ASSERT_TRUE(m.select(0));
  TEST_ASSERT_EQUAL(9 * 60, c.minute());
  TEST_ASSERT_TRUE(c.props() > 10);
  const uint16_t day = s.palette()[1];

  // By day the tractor works its field; the sheep keep to the grass.
  const float u = c.tractor_u();
  for (int i = 0; i < 300; ++i)
  {
    m.step(33);
    TEST_ASSERT_TRUE(c.sheep_on_grass());
  }
  TEST_ASSERT_TRUE(c.tractor_u() != u);

  // Evening comes: the palette darkens; at night the tractor stops.
  while (c.minute() < 22 * 60)
  {
    m.step(100);
    TEST_ASSERT_TRUE(c.sheep_on_grass());
  }
  TEST_ASSERT_TRUE(s.palette()[1] != day);
  const float parked = c.tractor_u();
  for (int i = 0; i < 100; ++i)
    m.step(100);
  TEST_ASSERT_EQUAL_FLOAT(parked, c.tractor_u());
}

void test_space_runs()
{
  space::Space sp;
  TEST_ASSERT_EQUAL(6, sp.event_count());
  exercise(sp);
}

void test_space_ships_and_events()
{
  FakeSurface s;
  sim::Manager m(s, 11);
  space::Space sp;
  m.add(sp);
  TEST_ASSERT_TRUE(m.select(0));
  m.set_event_frequency(sim::Frequency::kOff);
  const float x0 = sp.planet_x(1);
  for (int i = 0; i < 400; ++i)  // ~13 s: ships cross by themselves
    m.step(33);
  TEST_ASSERT_TRUE(sp.ships() > 0);
  TEST_ASSERT_TRUE(sp.planet_x(1) < x0 - 2.0f);  // the planets drift left
  TEST_ASSERT_FALSE(sp.planet_broken(0) || sp.planet_broken(1));

  TEST_ASSERT_TRUE(sp.deep_count() >= 1);  // a galaxy or a cluster or two

  // Each event runs, then ends.
  for (int e = 0; e < sp.event_count(); ++e)
  {
    m.trigger(e);
    m.step(33);
    TEST_ASSERT_EQUAL_STRING(m.event_name(e), m.take_started_event());
    TEST_ASSERT_TRUE(sp.event_running());
    for (int i = 0; i < 2000 && sp.event_running(); ++i)  // up to ~66 s
      m.step(33);
    TEST_ASSERT_FALSE(sp.event_running());
  }
  // The planet killer left a cloud of debris.
  TEST_ASSERT_TRUE(sp.planet_broken(0) || sp.planet_broken(1));
}

void test_dwarves_runs()
{
  dwarves::Dwarves w;
  TEST_ASSERT_EQUAL(1, w.action_count());  // Next level
  exercise(w);
}

// --- Events ---------------------------------------------------------------

constexpr sim::Event kTwo[] = {
    {"Rare", 30, 1},
    {"Common", 0, 3},
};

void test_events_off_only_by_hand()
{
  sim::Rng rng(1);
  sim::EventScheduler s;
  s.reset(2, rng);
  s.set_frequency(sim::Frequency::kOff, rng);
  for (int t = 0; t < 600 * 20; ++t)  // 10 minutes in 50 ms steps
    TEST_ASSERT_EQUAL(-1, s.tick(50, kTwo, 2, false, rng));
  s.trigger(0);
  TEST_ASSERT_EQUAL(0, s.tick(50, kTwo, 2, false, rng));
  TEST_ASSERT_EQUAL(-1, s.tick(50, kTwo, 2, false, rng));  // once
  s.trigger(5);                                            // no such event: ignored
  TEST_ASSERT_EQUAL(-1, s.tick(50, kTwo, 2, false, rng));
}

void test_events_rate_gap_and_weights()
{
  sim::Rng rng(2);
  sim::EventScheduler s;
  s.reset(2, rng);
  s.set_frequency(sim::Frequency::kHigh, rng);
  int count[2] = {};
  int last_rare_ms = -1000000;
  constexpr int kMs = 60 * 60 * 1000;  // an hour
  for (int t = 0; t < kMs; t += 50)
  {
    const int e = s.tick(50, kTwo, 2, false, rng);
    if (e < 0)
      continue;
    ++count[e];
    if (e == 0)
    {
      TEST_ASSERT_TRUE(t - last_rare_ms >= 30000);  // its minimum gap
      last_rare_ms = t;
    }
  }
  // About one every 15 s at High (half to one and a half times that).
  const int total = count[0] + count[1];
  TEST_ASSERT_TRUE(total > 150 && total < 400);
  TEST_ASSERT_TRUE(count[1] > count[0] * 2);  // weight 3 against 1
}

void test_events_random_by_hand()
{
  sim::Rng rng(5);
  sim::EventScheduler s;
  s.reset(2, rng);
  s.set_frequency(sim::Frequency::kOff, rng);
  int count[2] = {};
  for (int i = 0; i < 400; ++i)  // gaps ignored: every trigger starts one
  {
    s.trigger_random();
    const int e = s.tick(50, kTwo, 2, false, rng);
    TEST_ASSERT_TRUE(e == 0 || e == 1);
    ++count[e];
  }
  TEST_ASSERT_TRUE(count[1] > count[0] * 2);  // by weight, 3 to 1
  s.trigger_random();
  TEST_ASSERT_EQUAL(-1, s.tick(50, kTwo, 2, true, rng));  // waits while one runs
  TEST_ASSERT_TRUE(s.tick(50, kTwo, 2, false, rng) >= 0);
}

void test_events_one_at_a_time()
{
  sim::Rng rng(3);
  sim::EventScheduler s;
  s.reset(2, rng);
  s.trigger(1);
  for (int t = 0; t < 100; ++t)  // still running: it waits, and nothing random starts
    TEST_ASSERT_EQUAL(-1, s.tick(1000, kTwo, 2, true, rng));
  TEST_ASSERT_EQUAL(1, s.tick(50, kTwo, 2, false, rng));
}

class Eventful : public Probe
{
 public:
  int event_count() const override
  {
    return 2;
  }
  const sim::Event* events() const override
  {
    return kTwo;
  }
  void start_event(sim::Context&, int index) override
  {
    last_event = index;
    ++started;
  }
  int last_event = -1;
  int started = 0;
};

void test_manager_runs_events()
{
  FakeSurface s;
  sim::Manager m(s, 4);
  Eventful e;
  m.add(e);
  TEST_ASSERT_TRUE(m.select(0));
  TEST_ASSERT_EQUAL(2, m.event_count());
  TEST_ASSERT_EQUAL_STRING("Common", m.event_name(1));
  m.trigger(1);
  m.step(33);
  TEST_ASSERT_EQUAL(1, e.last_event);
  TEST_ASSERT_EQUAL_STRING("Common", m.take_started_event());
  m.set_event_frequency(sim::Frequency::kHigh);
  for (int i = 0; i < 2000; ++i)  // about a minute: random ones start too
    m.step(33);
  TEST_ASSERT_TRUE(e.started > 1);
}

}  // namespace

void run_sim_tests()
{
  RUN_TEST(test_events_off_only_by_hand);
  RUN_TEST(test_events_rate_gap_and_weights);
  RUN_TEST(test_events_random_by_hand);
  RUN_TEST(test_events_one_at_a_time);
  RUN_TEST(test_manager_runs_events);
  RUN_TEST(test_rng_is_repeatable_and_in_range);
  RUN_TEST(test_manager_switches_simulations);
  RUN_TEST(test_manager_handles_failed_begin);
  RUN_TEST(test_colliders_runs);
  RUN_TEST(test_colliders_grab_by_touch);
  RUN_TEST(test_aquarium_runs);
  RUN_TEST(test_aquarium_fish_and_events);
  RUN_TEST(test_countryside_runs);
  RUN_TEST(test_countryside_day_and_night);
  RUN_TEST(test_space_runs);
  RUN_TEST(test_space_ships_and_events);
  RUN_TEST(test_dwarves_runs);
}
