#include <cmath>

#include "field.h"
#include "unity.h"

namespace
{

using colliders::Ball;
using colliders::Field;

constexpr int kW = 240;
constexpr int kH = 320;
constexpr int kStepMs = 33;

int alive(const Field& f)
{
  return f.alive();
}

float speed(const Ball& b)
{
  return std::sqrt(b.vx * b.vx + b.vy * b.vy);
}

void run(Field& f, int steps)
{
  for (int i = 0; i < steps; ++i)
    f.step(kStepMs);
}

void test_walls_keep_balls_in()
{
  Field f;
  f.begin(kW, kH);
  const int i = f.add(15, 100, -200, 0, 48);
  run(f, 10);
  const Ball& b = f.ball(i);
  TEST_ASSERT_TRUE(b.x >= b.radius());
  TEST_ASSERT_TRUE(b.vx > 0);  // bounced
}

void test_collision_splits_the_slower_ball()
{
  Field f;
  f.begin(kW, kH);
  const int fast = f.add(60, 160, 150, 0, 48);
  const int slow = f.add(120, 160, 0, 0, 49);
  run(f, 20);
  // The fast one bounced and is whole; the slow one is two halves, faster.
  TEST_ASSERT_EQUAL(3, alive(f));
  TEST_ASSERT_EQUAL(0, f.ball(fast).generation);
  int halves = 0;
  for (int i = 0; i < f.capacity(); ++i)
  {
    const Ball& b = f.ball(i);
    if (b.alive && b.colour == 49)
    {
      ++halves;
      TEST_ASSERT_EQUAL(1, b.generation);
      TEST_ASSERT_EQUAL(colliders::kRadius[1], b.radius());
      TEST_ASSERT_TRUE(speed(b) > 40.0f);
    }
  }
  TEST_ASSERT_EQUAL(2, halves);
  (void)slow;
  run(f, 8);  // fresh halves are immune: no chain reaction between them
  TEST_ASSERT_EQUAL(3, alive(f));
}

void test_held_ball_does_not_split()
{
  Field f;
  f.begin(kW, kH);
  f.add(60, 160, 150, 0, 48);
  const int target = f.add(120, 160, 0, 0, 49);
  TEST_ASSERT_EQUAL(target, f.grab(122, 163));  // close enough to grab
  run(f, 20);
  TEST_ASSERT_EQUAL(2, alive(f));
  TEST_ASSERT_EQUAL(0, f.ball(target).generation);
  TEST_ASSERT_TRUE(f.ball(0).vx < 0);  // bounced off it
}

void test_last_division_pops()
{
  Field f;
  f.begin(kW, kH);
  f.add(60, 160, 150, 0, 48);
  f.add(120, 160, 0, 0, 49, colliders::kDivisions - 1);  // divided 3 times already
  run(f, 20);
  TEST_ASSERT_EQUAL(1, alive(f));
  colliders::Pop pops[4];
  TEST_ASSERT_EQUAL(1, f.take_pops(pops, 4));
  TEST_ASSERT_EQUAL(49, pops[0].colour);
  TEST_ASSERT_EQUAL(0, f.take_pops(pops, 4));
}

void test_throw_keeps_momentum()
{
  Field f;
  f.begin(kW, kH);
  const int i = f.add(60, 160, 0, 0, 48);
  TEST_ASSERT_EQUAL(i, f.grab(60, 160));
  for (int k = 1; k <= 10; ++k)  // 6 px per step: about 180 px/s to the right
  {
    f.drag(60 + 6 * k, 160);
    f.step(kStepMs);
  }
  TEST_ASSERT_EQUAL(i, f.held());
  f.release();
  TEST_ASSERT_EQUAL(-1, f.held());
  const Ball& b = f.ball(i);
  TEST_ASSERT_TRUE(b.vx > 120.0f && b.vx < 240.0f);
  TEST_ASSERT_TRUE(std::fabs(b.vy) < 20.0f);
  const float x = b.x;
  run(f, 5);
  TEST_ASSERT_TRUE(f.ball(i).x > x + 20.0f);  // flies on
}

void test_ball_held_still_drops_dead()
{
  Field f;
  f.begin(kW, kH);
  const int i = f.add(60, 160, 0, 0, 48);
  f.grab(60, 160);
  for (int k = 1; k <= 5; ++k)
  {
    f.drag(60 + 6 * k, 160);
    f.step(kStepMs);
  }
  run(f, 8);  // held still for a moment before letting go
  f.release();
  TEST_ASSERT_TRUE(speed(f.ball(i)) < 1.0f);
}

void test_missed_grab_holds_nothing()
{
  Field f;
  f.begin(kW, kH);
  f.add(60, 160, 0, 0, 48);
  TEST_ASSERT_EQUAL(-1, f.grab(200, 40));
  f.drag(210, 40);
  f.release();
  TEST_ASSERT_EQUAL(-1, f.held());
}

}  // namespace

void run_colliders_tests()
{
  RUN_TEST(test_walls_keep_balls_in);
  RUN_TEST(test_collision_splits_the_slower_ball);
  RUN_TEST(test_held_ball_does_not_split);
  RUN_TEST(test_last_division_pops);
  RUN_TEST(test_throw_keeps_momentum);
  RUN_TEST(test_ball_held_still_drops_dead);
  RUN_TEST(test_missed_grab_holds_nothing);
}
