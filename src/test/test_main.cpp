#include "unity.h"

void run_gfx_tests();
void run_touch_map_tests();
void run_sim_tests();
void run_dwarves_tests();
void run_colliders_tests();
void run_iso_tests();

void setUp() {}
void tearDown() {}

int main()
{
  UNITY_BEGIN();
  run_gfx_tests();
  run_touch_map_tests();
  run_sim_tests();
  run_dwarves_tests();
  run_colliders_tests();
  run_iso_tests();
  return UNITY_END();
}
