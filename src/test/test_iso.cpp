#include <array>
#include <cmath>
#include <vector>

#include "gfx/canvas.h"
#include "gfx/layer.h"
#include "iso/daylight.h"
#include "iso/draw.h"
#include "iso/projection.h"
#include "iso/props.h"
#include "unity.h"

namespace
{

void test_projection_round_trip()
{
  iso::Projection p;
  p.centre_on(240, 320, 14, 14);
  const iso::Point c = p.to_screen(14, 14);
  TEST_ASSERT_EQUAL(120, c.x);
  TEST_ASSERT_EQUAL(160, c.y);
  // A tile is 32 x 16; a step of height lifts by 8.
  const iso::Point a = p.to_screen(3, 5);
  const iso::Point b = p.to_screen(4, 5);
  const iso::Point d = p.to_screen(3, 6);
  TEST_ASSERT_EQUAL(16, b.x - a.x);
  TEST_ASSERT_EQUAL(8, b.y - a.y);
  TEST_ASSERT_EQUAL(-16, d.x - a.x);
  TEST_ASSERT_EQUAL(8, d.y - a.y);
  TEST_ASSERT_EQUAL(a.y - 8, p.to_screen(3, 5, 1).y);
  // Back from the screen to the ground.
  for (float u : {0.0f, 2.5f, 13.25f})
    for (float v : {0.0f, 7.75f, 20.5f})
    {
      const iso::Point s = p.to_screen(u, v);
      float bu, bv;
      p.to_world(static_cast<float>(s.x), static_cast<float>(s.y), &bu, &bv);
      TEST_ASSERT_FLOAT_WITHIN(0.07f, u, bu);
      TEST_ASSERT_FLOAT_WITHIN(0.07f, v, bv);
    }
}

void test_tiles_meet_without_gaps_or_overlaps()
{
  // Three by three tiles, each pixel counted as it is filled: every tile
  // covers 256 pixels (half of 32 x 16) and none is filled twice.
  gfx::IndexedLayer layer;
  TEST_ASSERT_TRUE(layer.begin(240, 320));
  gfx::Canvas c(layer);
  iso::Projection p;
  p.centre_on(240, 320, 1.5f, 1.5f);
  std::vector<uint8_t> hits(240 * 320, 0);
  int total = 0;
  for (int row = 0; row < 3; ++row)
    for (int col = 0; col < 3; ++col)
    {
      const std::array<iso::Point, 4> k = iso::tile_corners(p, col, row, 0);
      iso::fill_shaded(c, k.data(), 4,
                       [&](int x, int y)
                       {
                         ++hits[y * 240 + x];
                         ++total;
                         return static_cast<uint8_t>(1);
                       });
    }
  TEST_ASSERT_EQUAL(9 * 256, total);
  for (uint8_t h : hits)
    TEST_ASSERT_TRUE(h <= 1);
  // And no hole in the middle of the block.
  const iso::Point mid = p.to_screen(1.5f, 1.5f);
  for (int dy = -12; dy <= 12; ++dy)
    for (int dx = -20; dx <= 20; ++dx)
      TEST_ASSERT_EQUAL(1, hits[(mid.y + dy) * 240 + mid.x + dx]);
}

class TestTerrain : public iso::Terrain
{
 public:
  uint8_t top(int, int, int, int, float, float) const override
  {
    return 10;
  }
  uint8_t side(int, int, bool left, int, int, int) const override
  {
    return left ? 11 : 12;
  }
};

void test_terrain_draws_tops_and_sides()
{
  gfx::IndexedLayer layer;
  TEST_ASSERT_TRUE(layer.begin(240, 320));
  layer.clear(0);
  gfx::Canvas c(layer);
  iso::Projection p;
  p.centre_on(240, 320, 2, 2);
  iso::Map m;
  m.reset(4, 0, 0);
  m.set(1, 1, 0, 2);  // a block two steps up
  TestTerrain t;
  iso::draw_terrain(c, p, m, t);
  // The raised tile's top, and below its front corners its two sides.
  const iso::Point top = p.to_screen(1.5f, 1.5f, 2);
  TEST_ASSERT_EQUAL(10, layer.row(top.y)[top.x]);
  const iso::Point bottom = p.to_screen(2, 2, 2);
  TEST_ASSERT_EQUAL(11, layer.row(bottom.y + 6)[bottom.x - 4]);
  TEST_ASSERT_EQUAL(12, layer.row(bottom.y + 6)[bottom.x + 4]);
  // The flat ground beside it has no sides.
  const iso::Point flat = p.to_screen(3.5f, 0.5f);
  TEST_ASSERT_EQUAL(10, layer.row(flat.y)[flat.x]);
}

void test_box_and_roof()
{
  gfx::IndexedLayer layer;
  TEST_ASSERT_TRUE(layer.begin(240, 320));
  layer.clear(0);
  gfx::Canvas c(layer);
  iso::Projection p;
  p.centre_on(240, 320, 2, 2);
  const gfx::Rect r = iso::box(c, p, 1, 1, 0, 2, 2, 2, {20, 21, 22});
  const iso::Point top = p.to_screen(2, 2, 2);
  TEST_ASSERT_EQUAL(20, layer.row(top.y)[top.x]);
  const iso::Point corner = p.to_screen(3, 3, 1);  // the near vertical edge, halfway up
  TEST_ASSERT_EQUAL(21, layer.row(corner.y)[corner.x - 3]);
  TEST_ASSERT_EQUAL(22, layer.row(corner.y)[corner.x + 3]);
  TEST_ASSERT_TRUE(r.contains(top.x, top.y));
  TEST_ASSERT_EQUAL(64, r.w);  // 2 + 2 tiles wide: (2 + 2) * 16
  // A roof on it: the near slope covers the middle of the top.
  iso::roof(c, p, 1, 1, 2, 2, 2, 1, true, {30, 31, 32});
  const iso::Point ridge = p.to_screen(2, 2.5f, 2.5f);
  TEST_ASSERT_EQUAL(30, layer.row(ridge.y + 1)[ridge.x]);
}

class CountingPainter : public iso::PropPainter
{
 public:
  gfx::Rect paint(gfx::Canvas&, const iso::Prop& p) override
  {
    order.push_back(p.kind);
    return {static_cast<int>(p.u * 10), static_cast<int>(p.v * 10), 10, 10};
  }
  std::vector<int> order;
};

void test_props_back_to_front_and_cover()
{
  gfx::IndexedLayer layer;
  TEST_ASSERT_TRUE(layer.begin(240, 320));
  gfx::Canvas c(layer);
  iso::Props<8> props;
  props.add(5, 5, 3);  // depth 10
  props.add(1, 1, 1);  // depth 2
  props.add(2, 4, 2);  // depth 6
  props.sort();
  CountingPainter painter;
  props.draw(c, painter);
  TEST_ASSERT_EQUAL(3, static_cast<int>(painter.order.size()));
  TEST_ASSERT_EQUAL(1, painter.order[0]);
  TEST_ASSERT_EQUAL(2, painter.order[1]);
  TEST_ASSERT_EQUAL(3, painter.order[2]);
  // Something at depth 5 over the area of the props at depths 6 and 10:
  // both are nearer, but only those overlapping are drawn again.
  painter.order.clear();
  gfx::Rect out[4];
  int n = props.cover(c, painter, 5, {20, 40, 5, 5}, out, 4);  // prop 2's area
  TEST_ASSERT_EQUAL(1, n);
  TEST_ASSERT_EQUAL(2, painter.order[0]);
  painter.order.clear();
  n = props.cover(c, painter, 7, {20, 40, 5, 5}, out, 4);  // in front of it now
  TEST_ASSERT_EQUAL(0, n);
}

void test_daylight()
{
  iso::Daylight d;
  d.set(5, 200, 180, 100);
  d.set_glow(6, 60, 60, 70, 255, 220, 120);
  uint8_t r, g, b;
  // By day, the colours as set.
  d.colour_at(5, 12 * 60, &r, &g, &b);
  TEST_ASSERT_EQUAL(200, r);
  TEST_ASSERT_EQUAL(180, g);
  TEST_ASSERT_EQUAL(100, b);
  d.colour_at(6, 12 * 60, &r, &g, &b);
  TEST_ASSERT_EQUAL(60, r);
  // At night, darker and cooler; a glow shows its night colour.
  d.colour_at(5, 0, &r, &g, &b);
  TEST_ASSERT_TRUE(r < 100 && g < 100);
  TEST_ASSERT_TRUE(static_cast<float>(b) / 100.0f > static_cast<float>(r) / 200.0f);
  d.colour_at(6, 0, &r, &g, &b);
  TEST_ASSERT_EQUAL(255, r);
  TEST_ASSERT_EQUAL(220, g);
  // Mid-dusk: warm (red kept more than blue).
  const iso::Light l = iso::Daylight::light_at(iso::Daylight::kDusk + 45);
  TEST_ASSERT_FLOAT_WITHIN(0.02f, 0.5f, l.sun);
  TEST_ASSERT_FLOAT_WITHIN(0.02f, 1.0f, l.warm);
  d.colour_at(5, iso::Daylight::kDusk + 45, &r, &g, &b);
  TEST_ASSERT_TRUE(static_cast<float>(r) / 200.0f > static_cast<float>(b) / 100.0f);
  // apply() changes the palette only when the light steps; unset colours
  // are left alone.
  gfx::Palette p;
  p.set(7, 1, 2, 3);
  const uint16_t before = p[7];
  TEST_ASSERT_TRUE(d.apply(p, 12 * 60));
  TEST_ASSERT_FALSE(d.apply(p, 13 * 60));
  TEST_ASSERT_TRUE(d.apply(p, 23 * 60));
  TEST_ASSERT_FALSE(d.apply(p, 2 * 60));
  TEST_ASSERT_TRUE(d.apply(p, iso::Daylight::kDawn + 5));
  TEST_ASSERT_FALSE(d.apply(p, iso::Daylight::kDawn + 6));
  TEST_ASSERT_TRUE(d.apply(p, iso::Daylight::kDawn + 15));
  TEST_ASSERT_EQUAL(before, p[7]);
}

}  // namespace

void run_iso_tests()
{
  RUN_TEST(test_projection_round_trip);
  RUN_TEST(test_tiles_meet_without_gaps_or_overlaps);
  RUN_TEST(test_terrain_draws_tops_and_sides);
  RUN_TEST(test_box_and_roof);
  RUN_TEST(test_props_back_to_front_and_cover);
  RUN_TEST(test_daylight);
}
