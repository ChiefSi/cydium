#include "aquarium.h"

#include <algorithm>
#include <cmath>

#include "gfx/canvas.h"
#include "gfx/sprite.h"
#include "sprites/clownfish.h"
#include "sprites/ember.h"
#include "sprites/goldfish.h"
#include "sprites/hermit.h"
#include "sprites/lemon.h"
#include "sprites/lobster.h"
#include "sprites/prawn.h"
#include "sprites/puffed.h"
#include "sprites/puffer.h"
#include "sprites/seahorse.h"
#include "sprites/shark.h"
#include "sprites/starfish.h"
#include "sprites/tetra.h"

namespace aquarium
{
namespace
{

using Kind = Aquarium::Kind;
constexpr int kKinds = static_cast<int>(Kind::kCount);
static_assert(static_cast<int>(Kind::kTetra) == 0 && static_cast<int>(Kind::kEmber) == 2,
              "the tetras come first: their kind is their school");

// Palette layout.
constexpr uint8_t kWater = 1;  // 1..4: surface to bottom
constexpr int kWaterLevels = 4;
constexpr uint8_t kRay = 5;  // 5..8: the same, lit by a beam from the surface
constexpr uint8_t kSurface = 9;
constexpr uint8_t kSand = 16;         // 16..19
constexpr uint8_t kPebble = 20;       // 20..23
constexpr uint8_t kRock = 24;         // 24..27: dark to light
constexpr uint8_t kStone = 28;        // the air stone
constexpr uint8_t kPlant = 30;        // 30..33: two greens, each stem and highlight
constexpr uint8_t kFood = 34;         // 34..39: each type of food, two shades
constexpr uint8_t kBubble = 40;       // 40..41: rim, highlight
constexpr uint8_t kPlankton = 42;     // 42..44
constexpr uint8_t kSpriteFirst = 80;  // 12 colours per kind, then the puffed puffer, the shark
constexpr int kSpriteColours = 12;
constexpr uint8_t kPuffedColours = static_cast<uint8_t>(kSpriteFirst + kKinds * kSpriteColours);
constexpr uint8_t kSharkColours = static_cast<uint8_t>(kPuffedColours + kSpriteColours);

// Food, and which a creature likes (a mask of types).
enum FoodType : uint8_t
{
  kRedFlake,
  kGreenFlake,
  kPellet,
  kFoodTypes,
};
constexpr uint8_t kRed = 1 << kRedFlake;
constexpr uint8_t kGreen = 1 << kGreenFlake;
constexpr uint8_t kYellow = 1 << kPellet;
constexpr uint8_t kAll = kRed | kGreen | kYellow;

// How a kind gets about, and where.
enum class Style : uint8_t
{
  kSwim,    // steers smoothly to places in its zone
  kSchool,  // swims near the school's moving centre
  kHover,   // drifts slowly near the kelp, bobbing
  kJet,     // pulses forward, then glides
  kCrawl,   // walks along the sand, pausing
};
enum class Zone : uint8_t
{
  kWater,  // anywhere in the water
  kLow,    // the lower half of the water
  kFloor,  // on the sand
};

struct Info
{
  const gfx::Sprite* sprite;
  int most;     // at most this many in the tank at once
  float speed;  // pixels per second
  Style style;
  Zone zone;
  uint16_t frame_ms;  // animation: tail beat, steps, wave
  bool grazes;        // eats plankton as it passes
  uint8_t likes;      // the food it eats
  uint16_t stay_lo;   // seconds it stays, between these
  uint16_t stay_hi;
};

const Info kInfo[kKinds] = {
    {&sprites::kTetra, 5, 26, Style::kSchool, Zone::kWater, 160, true, kRed | kGreen, 40, 80},
    {&sprites::kLemon, 5, 24, Style::kSchool, Zone::kWater, 170, true, kGreen | kYellow, 40, 80},
    {&sprites::kEmber, 5, 28, Style::kSchool, Zone::kWater, 150, true, kRed | kYellow, 40, 80},
    {&sprites::kClownfish, 2, 20, Style::kSwim, Zone::kWater, 220, false, kRed, 25, 60},
    {&sprites::kGoldfish, 2, 18, Style::kSwim, Zone::kWater, 240, true, kGreen | kYellow, 25, 60},
    {&sprites::kPuffer, 1, 10, Style::kSwim, Zone::kWater, 320, false, kYellow, 30, 70},
    {&sprites::kPrawn, 2, 16, Style::kJet, Zone::kLow, 180, true, kAll, 25, 60},
    {&sprites::kSeahorse, 2, 5, Style::kHover, Zone::kWater, 200, true, kRed, 40, 90},
    {&sprites::kStarfish, 1, 0.4f, Style::kCrawl, Zone::kFloor, 0, false, kAll, 150, 300},
    {&sprites::kLobster, 1, 7, Style::kCrawl, Zone::kFloor, 250, false, kRed | kYellow, 40, 100},
    {&sprites::kHermit, 2, 6, Style::kCrawl, Zone::kFloor, 220, false, kAll, 40, 100},
};

constexpr int kSandDepth = 28;     // rows of sand at the bottom
constexpr float kFlakeSink = 11;   // pixels per second
constexpr float kPelletSink = 17;  // pellets are heavier
constexpr float kNoticeFood = 90;  // creatures come to food this close
constexpr float kBubbleRise = 28;  // pixels per second
constexpr uint32_t kBubbleEvery = 300;
constexpr uint32_t kBloomMs = 20000;
constexpr uint32_t kJetEvery = 1400;  // ms between a jetter's pulses
constexpr uint32_t kJetFleeing = 450;
constexpr int kArriveMin = 3000;  // ms between arrivals
constexpr int kArriveMax = 7000;

// The shark, and the danger zone ahead of its snout that swimmers keep out of.
constexpr float kSharkSpeed = 34;
constexpr float kDangerAhead = 20;  // the zone's centre, this far ahead of the snout
constexpr float kDangerRadius = 60;
constexpr float kBodyMargin = 14;  // and this close to its body
constexpr float kFleeBoost = 2.4f;
constexpr float kFleeMin = 30;    // even the slow ones dart
constexpr float kPuffNear = 120;  // the pufferfish blows up with the shark this close

constexpr sim::Event kEvents[] = {
    {"Feeding", 60, 3},
    {"Shark pass", 120, 1},
    {"Plankton bloom", 150, 1},
};
enum EventIndex
{
  kFeeding,
  kSharkPass,
  kPlanktonBloom,
};

constexpr uint8_t kBayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

uint32_t mix(uint32_t a, uint32_t b)
{
  uint32_t h = a * 0x9E3779B1u ^ b * 0x85EBCA77u;
  h ^= h >> 15;
  h *= 0x2C1B3C6Du;
  return h ^ (h >> 13);
}

float frand(sim::Rng& rng, int lo, int hi)
{
  return static_cast<float>(rng.range(lo, hi));
}

const Info& info(Kind k)
{
  return kInfo[static_cast<int>(k)];
}

uint32_t less(uint32_t v, uint32_t by)
{
  return v > by ? v - by : 0;
}

}  // namespace

// --- Events table -------------------------------------------------------------

int Aquarium::event_count() const
{
  return static_cast<int>(sizeof(kEvents) / sizeof(kEvents[0]));
}

const sim::Event* Aquarium::events() const
{
  return kEvents;
}

int Aquarium::creatures() const
{
  int n = 0;
  for (const auto& c : creatures_)
    n += c.alive;
  return n;
}

int Aquarium::count(Kind k) const
{
  int n = 0;
  for (const auto& c : creatures_)
    n += c.alive && c.kind == k;
  return n;
}

int Aquarium::food() const
{
  int n = 0;
  for (const auto& f : food_)
    n += f.alive;
  return n;
}

int Aquarium::width_of(Kind k) const
{
  return info(k).sprite->w * kScale;
}

int Aquarium::height_of(Kind k) const
{
  return info(k).sprite->h * kScale;
}

// --- Setup ----------------------------------------------------------------------

bool Aquarium::begin(sim::Context& ctx)
{
  sim::Surface& s = ctx.surface;
  width_ = s.width();
  height_ = s.height();
  sand_top_ = height_ - kSandDepth;
  gfx::Palette& p = s.palette();

  // Water: a few close blues, darker with depth; a beam lightens each.
  constexpr uint8_t kWaterRgb[kWaterLevels][3] = {
      {30, 92, 128}, {24, 78, 114}, {18, 64, 100}, {13, 50, 84}};
  for (int i = 0; i < kWaterLevels; ++i)
  {
    p.set(static_cast<uint8_t>(kWater + i), kWaterRgb[i][0], kWaterRgb[i][1], kWaterRgb[i][2]);
    p.set(static_cast<uint8_t>(kRay + i), kWaterRgb[i][0] + 14, kWaterRgb[i][1] + 20,
          kWaterRgb[i][2] + 22);
  }
  p.set(kSurface, 96, 160, 190);
  p.set(kSand + 0, 214, 190, 140);
  p.set(kSand + 1, 196, 172, 124);
  p.set(kSand + 2, 226, 206, 160);
  p.set(kSand + 3, 178, 154, 110);
  p.set(kPebble + 0, 140, 126, 110);
  p.set(kPebble + 1, 110, 100, 92);
  p.set(kPebble + 2, 170, 150, 130);
  p.set(kPebble + 3, 120, 128, 120);
  p.set(kRock + 0, 58, 62, 70);
  p.set(kRock + 1, 82, 86, 94);
  p.set(kRock + 2, 108, 112, 120);
  p.set(kRock + 3, 136, 140, 146);
  p.set(kStone, 150, 150, 158);
  // Saturated greens: darker ones read as grey-blue on the panel.
  p.set(kPlant + 0, 36, 176, 56);
  p.set(kPlant + 1, 120, 236, 96);
  p.set(kPlant + 2, 110, 180, 24);
  p.set(kPlant + 3, 190, 236, 70);
  p.set(kFood + 0, 222, 60, 50);  // red flakes
  p.set(kFood + 1, 250, 116, 92);
  p.set(kFood + 2, 70, 200, 60);  // green flakes
  p.set(kFood + 3, 150, 236, 110);
  p.set(kFood + 4, 236, 186, 40);  // yellow pellets
  p.set(kFood + 5, 255, 224, 110);
  p.set(kBubble + 0, 170, 220, 240);
  p.set(kBubble + 1, 240, 250, 255);
  p.set(kPlankton + 0, 120, 220, 100);
  p.set(kPlankton + 1, 90, 190, 80);
  p.set(kPlankton + 2, 160, 240, 130);
  for (int k = 0; k < kKinds; ++k)
    kInfo[k].sprite->load_colours(p, static_cast<uint8_t>(kSpriteFirst + k * kSpriteColours));
  sprites::kPuffed.load_colours(p, kPuffedColours);
  sprites::kShark.load_colours(p, kSharkColours);

  ms_ = 0;
  next_bubble_ms_ = 0;
  eaten_ = 0;
  departures_ = 0;
  closest_ = 1e9f;
  creatures_ = {};
  food_ = {};
  bubbles_ = {};
  plankton_ = {};
  drawn_count_ = 0;
  shark_ = false;
  bloom_ms_ = 0;
  schools_ = {};
  draw_tank(ctx);

  // Some in view to start with; the rest come and go.
  crowd_ = ctx.rng.range(12, 16);
  for (int tries = 0; tries < 60 && creatures() < crowd_ - 1; ++tries)
    arrive(ctx, true);
  arrivals_ = 0;
  next_arrival_ms_ = static_cast<uint32_t>(ctx.rng.range(kArriveMin, kArriveMax));
  return true;
}

void Aquarium::draw_tank(sim::Context& ctx)
{
  sim::Surface& s = ctx.surface;
  gfx::IndexedLayer& bg = s.bg();
  sim::Rng& rng = ctx.rng;

  // Water in dithered depth bands, crossed by a few beams of light from the
  // surface that fade with depth.
  float beam_x[3];
  float beam_w[3];
  for (int b = 0; b < 3; ++b)
  {
    beam_x[b] = frand(rng, 0, width_);
    beam_w[b] = frand(rng, 8, 16);
  }
  for (int y = 0; y < sand_top_ + 4; ++y)
  {
    uint8_t* row = bg.row(y);
    for (int x = 0; x < width_; ++x)
    {
      const int t = y * kWaterLevels * 16 / sand_top_ + kBayer[y & 3][x & 3] - 8;
      const int level = std::clamp(t / 16, 0, kWaterLevels - 1);
      bool lit = false;
      for (int b = 0; b < 3 && !lit; ++b)
      {
        const float cx = beam_x[b] + static_cast<float>(y) * 0.35f;
        const float fade = 1.0f - static_cast<float>(y) / static_cast<float>(sand_top_);
        lit = std::fabs(static_cast<float>(x) - cx) < beam_w[b] / 2 &&
              static_cast<float>(kBayer[y & 3][x & 3]) < fade * 9.0f;
      }
      row[x] = static_cast<uint8_t>((lit ? kRay : kWater) + level);
    }
  }
  gfx::Canvas c(bg);
  c.hline(0, 0, width_, kSurface);

  // Sand with a wavy top, speckled, with pebbles.
  const float ph = frand(rng, 0, 628) / 100.0f;
  for (int x = 0; x < width_; ++x)
  {
    const int top =
        sand_top_ + static_cast<int>(3.0f * std::sin(static_cast<float>(x) * 0.05f + ph));
    for (int y = top; y < height_; ++y)
      bg.row(y)[x] = static_cast<uint8_t>(kSand + mix(x, y) % 4);
  }
  for (int n = 0; n < width_ / 6; ++n)
  {
    const int x = rng.range(0, width_ - 2);
    const int y = rng.range(sand_top_ + 5, height_ - 2);
    c.fill_rect({x, y, 2, 2}, static_cast<uint8_t>(kPebble + rng.below(4)));
  }

  // Two rocks: speckled half-domes, lit from the upper left.
  for (int k = 0; k < 2; ++k)
  {
    const int rx = rng.range(14, 26);
    const int ry = rng.range(10, 18);
    const int cx =
        k == 0 ? rng.range(rx, width_ / 2 - rx) : rng.range(width_ / 2 + rx, width_ - rx);
    const int cy = sand_top_ + 4;
    for (int y = cy - ry; y <= cy; ++y)
      for (int x = cx - rx; x <= cx + rx; ++x)
      {
        const float dx = static_cast<float>(x - cx) / static_cast<float>(rx);
        const float dy = static_cast<float>(y - cy) / static_cast<float>(ry);
        if (dx * dx + dy * dy > 1.0f || x < 0 || x >= width_)
          continue;
        const float light = -0.6f * dx - 0.7f * dy + static_cast<float>(mix(x, y) % 5) * 0.08f;
        bg.row(y)[x] =
            static_cast<uint8_t>(kRock + std::clamp(static_cast<int>(light * 2.2f + 1.0f), 0, 3));
      }
  }

  // The air stone the bubbles rise from.
  bubbler_x_ = rng.range(width_ / 5, width_ * 4 / 5);
  c.fill_rect({bubbler_x_ - 3, sand_top_ - 1, 7, 3}, kStone);

  // Kelp, spread along the bottom.
  plant_count_ = 3 + rng.below(kMaxPlants - 2);
  for (int i = 0; i < plant_count_; ++i)
  {
    Plant& pl = plants_[i];
    pl.x = static_cast<int16_t>((i * width_ + rng.range(10, width_ / plant_count_ - 10)) /
                                plant_count_);
    pl.h = static_cast<int16_t>(rng.range(sand_top_ * 2 / 5, sand_top_ * 3 / 4));
    pl.phase = frand(rng, 0, 628) / 100.0f;
    pl.shade = static_cast<uint8_t>(rng.below(2));
  }
  s.invalidate_all();
}

Aquarium::Creature* Aquarium::add(sim::Context& ctx, Kind kind, bool arriving, int side, float y)
{
  for (auto& c : creatures_)
  {
    if (c.alive)
      continue;
    const Info& in = info(kind);
    const int w = width_of(kind);
    const int h = height_of(kind);
    c = {};
    c.kind = kind;
    c.alive = true;
    c.phase = frand(ctx.rng, 0, 628) / 100.0f;
    c.stay_ms = 1000u * static_cast<uint32_t>(ctx.rng.range(in.stay_lo, in.stay_hi));
    think(c, ctx);
    const float top = in.zone == Zone::kLow ? static_cast<float>(sand_top_) * 0.55f : 8.0f;
    const float bottom = static_cast<float>(sand_top_ - h - 2);
    if (in.zone == Zone::kFloor)
      c.y = c.ty;
    else if (y >= 0)
      c.y = std::clamp(y, top, bottom);
    else
      c.y = frand(ctx.rng, static_cast<int>(top), static_cast<int>(bottom));
    if (arriving)
    {
      c.arriving = true;
      c.x = side < 0 ? static_cast<float>(-w) : static_cast<float>(width_);
      c.left = side > 0;
      ++arrivals_;
    }
    else
    {
      c.x = frand(ctx.rng, 2, width_ - w - 2);
      c.left = ctx.rng.chance(50);
    }
    return &c;
  }
  return nullptr;
}

void Aquarium::arrive(sim::Context& ctx, bool in_view)
{
  // A kind with room for one more; the tetras come as a whole school, and
  // the starfish is a rare visitor.
  sim::Rng& rng = ctx.rng;
  for (int tries = 0; tries < 8; ++tries)
  {
    const Kind k = static_cast<Kind>(rng.below(kKinds));
    const Info& in = info(k);
    const int n = count(k);
    if (n >= in.most || (k == Kind::kStarfish && !rng.chance(25)))
      continue;
    const int side = rng.chance(50) ? -1 : 1;
    if (in.style != Style::kSchool)
    {
      add(ctx, k, !in_view, side, -1.0f);
      return;
    }
    const int school = rng.range(4, in.most);
    if (n > 0 || creatures() + school > std::min(kMaxCreatures, crowd_ + 3))
      continue;
    const int w = width_of(k);
    School& sc = schools_[static_cast<int>(k)];
    sc.x = in_view ? frand(rng, 30, width_ - 60)
                   : static_cast<float>(side < 0 ? width_ / 4 : width_ * 3 / 4 - w);
    sc.y = frand(rng, 20, sand_top_ * 3 / 5);
    sc.move_ms = static_cast<uint32_t>(rng.range(6000, 9000));
    sc.stay_ms = 1000u * static_cast<uint32_t>(rng.range(in.stay_lo, in.stay_hi));
    sc.leaving = false;
    for (int i = 0; i < school; ++i)
    {
      Creature* c = add(ctx, k, !in_view, side, sc.y + frand(rng, -16, 16));
      if (c && !in_view)
        c->x += static_cast<float>(side * i * 10);  // in a straggling line
    }
    return;
  }
}

void Aquarium::leave(Creature& c, int side)
{
  const int w = width_of(c.kind);
  if (side == 0)
    side = c.x + static_cast<float>(w) / 2.0f < static_cast<float>(width_) / 2.0f ? -1 : 1;
  c.leaving = true;
  c.arriving = false;
  c.tx = side < 0 ? static_cast<float>(-w - 10) : static_cast<float>(width_ + 10);
  c.ty = c.y;
}

void Aquarium::think(Creature& c, sim::Context& ctx)
{
  // Somewhere new to go, by how the kind gets about.
  const Info& in = info(c.kind);
  const int w = width_of(c.kind);
  const int h = height_of(c.kind);
  const float max_x = static_cast<float>(width_ - w - 1);
  const float floor_y = static_cast<float>(sand_top_ + 4 - h);
  const float top = in.zone == Zone::kLow ? static_cast<float>(sand_top_) * 0.55f : 8.0f;
  const float bottom = static_cast<float>(sand_top_ - h - 2);
  switch (in.style)
  {
    case Style::kSchool:
      c.tx = schools_[static_cast<int>(c.kind)].x + frand(ctx.rng, -30, 30);
      c.ty = schools_[static_cast<int>(c.kind)].y + frand(ctx.rng, -16, 16);
      break;
    case Style::kHover:
    {
      const Plant& pl = plants_[ctx.rng.below(std::max(1, plant_count_))];
      c.tx = static_cast<float>(pl.x) + frand(ctx.rng, -14, 14) - static_cast<float>(w) / 2;
      c.ty = frand(ctx.rng, static_cast<int>(sand_top_ * 0.3f), static_cast<int>(bottom));
      break;
    }
    case Style::kCrawl:
      c.tx = frand(ctx.rng, 1, static_cast<int>(max_x));
      c.ty = floor_y;
      break;
    default:
      c.tx = frand(ctx.rng, 1, static_cast<int>(max_x));
      c.ty = frand(ctx.rng, static_cast<int>(top), static_cast<int>(bottom));
      break;
  }
  c.tx = std::clamp(c.tx, 1.0f, max_x);
  if (in.zone != Zone::kFloor)
    c.ty = std::clamp(c.ty, top, bottom);
  c.think_ms = static_cast<uint16_t>(ctx.rng.range(2500, 7000));
  if (c.kind == Kind::kPuffer && c.puff_ms == 0 && ctx.rng.chance(12))
    c.puff_ms = static_cast<uint16_t>(ctx.rng.range(3000, 5000));  // now and then, for show
}

int Aquarium::nearest_food(const Creature& c, bool on_sand) const
{
  const float cx = c.x + static_cast<float>(width_of(c.kind)) / 2.0f;
  const float cy = c.y + static_cast<float>(height_of(c.kind)) / 2.0f;
  const uint8_t likes = info(c.kind).likes;
  float best = kNoticeFood;
  int found = -1;
  for (int k = 0; k < kMaxFood; ++k)
  {
    const Flake& fl = food_[k];
    if (!fl.alive || (fl.rest_ms > 0) != on_sand || !(likes & (1 << fl.type)))
      continue;
    const float d = on_sand ? std::fabs(fl.x - cx) : std::hypot(fl.x - cx, fl.y - cy);
    if (d < best)
      best = d, found = k;
  }
  return found;
}

void Aquarium::danger_zone(float* x, float* y) const
{
  const float w = static_cast<float>(sprites::kShark.w * kScale);
  const float dir = shark_vx_ > 0 ? 1.0f : -1.0f;
  *x = (shark_vx_ > 0 ? shark_x_ + w : shark_x_) + dir * kDangerAhead;
  *y = shark_y_ + static_cast<float>(sprites::kShark.h * kScale) * 0.55f;  // its body's middle
}

bool Aquarium::dodge(const Creature& c, float* tx, float* ty) const
{
  // Keep out of the danger zone ahead of the shark, and clear of its body:
  // out of its path (up or down, the side it is already on) and away from
  // the front. Pinned against the top or the bottom, it goes sideways.
  const Info& in = info(c.kind);
  const float w = static_cast<float>(width_of(c.kind));
  const float h = static_cast<float>(height_of(c.kind));
  const float cx = c.x + w / 2.0f;
  const float cy = c.y + h / 2.0f;
  float zx, zy;
  danger_zone(&zx, &zy);
  const float sw = static_cast<float>(sprites::kShark.w * kScale);
  const float sh = static_cast<float>(sprites::kShark.h * kScale);
  const float ax = cx - zx;
  const float ay = cy - zy;
  const float d = std::max(1.0f, std::hypot(ax, ay));
  const bool ahead = d < kDangerRadius + std::max(w, h) / 2.0f;
  const bool beside = cx > shark_x_ - kBodyMargin && cx < shark_x_ + sw + kBodyMargin &&
                      std::fabs(ay) < sh / 2.0f + kBodyMargin + h / 2.0f;
  if (!ahead && !beside)
    return false;
  const float top = in.zone == Zone::kLow ? static_cast<float>(sand_top_) * 0.5f : 4.0f;
  const float bottom = static_cast<float>(sand_top_) - h - 2.0f;
  float ux = ahead ? ax / d : 0.0f;
  float uy = (ay < 0 ? -1.0f : 1.0f) + (ahead ? ay / d : 0.0f);
  if ((uy < 0 && c.y <= top + 2.0f) || (uy > 0 && c.y >= bottom - 2.0f))
  {
    uy = 0;
    ux = ax < 0 ? -1.0f : 1.0f;
  }
  const float n = std::max(0.01f, std::hypot(ux, uy));
  *tx = c.x + ux / n * 60.0f;
  *ty = c.y + uy / n * 60.0f;
  return true;
}

void Aquarium::move(Creature& c, float dt, sim::Context& ctx)
{
  const Info& in = info(c.kind);
  const int w = width_of(c.kind);
  const int h = height_of(c.kind);
  const float cx = c.x + static_cast<float>(w) / 2.0f;
  const float cy = c.y + static_cast<float>(h) / 2.0f;
  const uint32_t dt_ms = static_cast<uint32_t>(dt * 1000.0f);
  c.full_ms = static_cast<uint16_t>(less(c.full_ms, dt_ms));
  c.puff_ms = static_cast<uint16_t>(less(c.puff_ms, dt_ms));
  if (!c.leaving && in.style != Style::kSchool)  // the school leaves together
  {
    c.stay_ms = less(c.stay_ms, dt_ms);
    if (c.stay_ms == 0)
      leave(c, 0);
  }
  // Coming in or going out, it may be off the side.
  const bool passing = c.arriving || c.leaving;
  const float min_x = passing ? static_cast<float>(-w - 12) : 1.0f;
  const float max_x =
      passing ? static_cast<float>(width_ + 12) : static_cast<float>(width_ - w - 1);
  auto settle = [&]
  {
    if (c.arriving && c.x >= 1.0f && c.x <= static_cast<float>(width_ - w - 1))
      c.arriving = false;
    if (c.leaving && (c.x + static_cast<float>(w) <= 0 || c.x >= static_cast<float>(width_)))
    {
      c.alive = false;
      ++departures_;
    }
  };
  float speed = in.speed;
  if (c.puff_ms > 0)
    speed *= 0.4f;  // blown up, it can barely swim

  if (in.style == Style::kCrawl)
  {
    // Along the sand: to food it likes that has settled nearby, else
    // wandering with pauses.
    const int f = c.full_ms == 0 && !c.leaving ? nearest_food(c, true) : -1;
    if (f >= 0)
    {
      c.tx = food_[f].x - static_cast<float>(w) / 2.0f;
      if (std::fabs(food_[f].x - cx) < static_cast<float>(w) / 3.0f)
      {
        food_[f].alive = false;
        c.full_ms = 4000;
        ++eaten_;
      }
    }
    const float dx = c.tx - c.x;
    if (std::fabs(dx) < 1.0f && f < 0 && !c.leaving)
    {
      c.vx = 0;
      c.think_ms = static_cast<uint16_t>(less(c.think_ms, dt_ms));
      if (c.think_ms == 0)
        think(c, ctx);  // rested: off somewhere else
      settle();
      return;
    }
    c.vx = dx > 0 ? speed : -speed;
    c.x = std::clamp(c.x + c.vx * dt, min_x, max_x);
    c.left = c.vx < 0;
    if (std::fabs(c.tx - c.x) < 1.0f)
      c.think_ms = static_cast<uint16_t>(ctx.rng.range(1000, 4000));  // pause on arrival
    settle();
    return;
  }

  float tx = c.tx;
  float ty = c.ty;
  bool fleeing = false;
  if (shark_)
  {
    const float sx = shark_x_ + static_cast<float>(sprites::kShark.w * kScale) / 2.0f;
    const float sy = shark_y_ + static_cast<float>(sprites::kShark.h * kScale) / 2.0f;
    if (c.kind == Kind::kPuffer && std::hypot(cx - sx, cy - sy) < kPuffNear + 48.0f)
      c.puff_ms = std::max<uint16_t>(c.puff_ms, 3000);  // spines out
    fleeing = c.puff_ms == 0 && dodge(c, &tx, &ty);
  }
  if (fleeing)
  {
    speed = std::max(speed * kFleeBoost, kFleeMin);
  }
  else if (!c.leaving)
  {
    const int f = c.full_ms == 0 ? nearest_food(c, false) : -1;
    if (f >= 0)
    {
      tx = food_[f].x - static_cast<float>(w) / 2.0f;
      ty = food_[f].y - static_cast<float>(h) / 2.0f;
      speed *= 1.5f;
      if (std::hypot(food_[f].x - cx, food_[f].y - cy) < static_cast<float>(std::min(w, h)) / 2.0f)
      {
        food_[f].alive = false;
        c.full_ms = 3000;
        ++eaten_;
      }
    }
    else
    {
      if (in.grazes)
        for (auto& s : plankton_)
          if (s.alive && std::hypot(s.x - cx, s.y - cy) < static_cast<float>(h) / 2.0f)
          {
            s.alive = false;
            ++eaten_;
          }
      c.think_ms = static_cast<uint16_t>(less(c.think_ms, dt_ms));
      if (c.think_ms == 0 || std::hypot(c.tx - c.x, c.ty - c.y) < 4.0f)
        think(c, ctx);
    }
  }

  const float dx = tx - c.x;
  const float dy = ty - c.y;
  const float d = std::hypot(dx, dy);
  if (in.style == Style::kJet)
  {
    // A pulse towards the target now and then (more often in a hurry); a
    // glide in between.
    c.phase += dt * 1000.0f;
    if (c.phase >= static_cast<float>(fleeing ? kJetFleeing : kJetEvery) && d > 2.0f)
    {
      c.phase = 0;
      c.vx = dx / d * speed * 2.4f;
      c.vy = dy / d * speed * 1.6f;
    }
    const float drag = std::max(0.0f, 1.0f - 1.8f * dt);
    c.vx *= drag;
    c.vy *= drag;
  }
  else
  {
    float wx = 0;
    float wy = 0;
    if (d > 1.0f)
    {
      const float slow = fleeing ? 1.0f : std::min(1.0f, d / 24.0f);  // ease in near the target
      wx = dx / d * speed * slow;
      wy = dy / d * speed * slow * (fleeing ? 1.0f : 0.6f);  // more along than up and down
    }
    const float k = std::min(1.0f, dt * (fleeing ? 6.0f : 2.0f));
    c.vx += (wx - c.vx) * k;
    c.vy += (wy - c.vy) * k;
    if (in.style == Style::kHover)
      c.phase += dt * 1.6f;
  }
  const float top = in.zone == Zone::kLow ? static_cast<float>(sand_top_) * 0.5f : 4.0f;
  c.x = std::clamp(c.x + c.vx * dt, min_x, max_x);
  c.y = std::clamp(c.y + c.vy * dt, top, static_cast<float>(sand_top_ - h - 2));
  if (c.vx < -2.0f)
    c.left = true;
  else if (c.vx > 2.0f)
    c.left = false;

  if (shark_ && c.puff_ms == 0 && !passing)
  {
    float zx, zy;
    danger_zone(&zx, &zy);
    const float near = std::hypot(c.x + static_cast<float>(w) / 2.0f - zx,
                                  c.y + static_cast<float>(h) / 2.0f - zy);
    closest_ = std::min(closest_, near);
  }
  settle();
}

void Aquarium::drop_food(sim::Context& ctx, int x, int y, int n, int spread, uint8_t type)
{
  for (int i = 0; i < n; ++i)
    for (auto& f : food_)
      if (!f.alive)
      {
        f = {static_cast<float>(x + ctx.rng.range(-spread, spread)),
             static_cast<float>(y + ctx.rng.range(-3, 3)),
             frand(ctx.rng, 0, 628) / 100.0f,
             0,
             type,
             true};
        break;
      }
}

// --- Events -------------------------------------------------------------------

void Aquarium::start_event(sim::Context& ctx, int index)
{
  switch (index)
  {
    case kFeeding:
    {
      // All three kinds of food, sprinkled at different places along the
      // surface, so not everyone heads for the same spot.
      const int first = ctx.rng.below(kFoodTypes);
      for (int i = 0; i < kFoodTypes; ++i)
        drop_food(ctx, (2 * i + 1) * width_ / 6 + ctx.rng.range(-width_ / 12, width_ / 12), 4, 8,
                  width_ / 10, static_cast<uint8_t>((first + i) % kFoodTypes));
      break;
    }
    case kSharkPass:
    {
      shark_ = true;
      closest_ = 1e9f;
      const bool right = ctx.rng.chance(50);
      const float w = static_cast<float>(sprites::kShark.w * kScale);
      shark_vx_ = right ? kSharkSpeed : -kSharkSpeed;
      shark_x_ = right ? -w : static_cast<float>(width_);
      shark_y_ = frand(ctx.rng, sand_top_ / 5, sand_top_ / 2 - sprites::kShark.h * kScale / 2);
      break;
    }
    case kPlanktonBloom:
      bloom_ms_ = kBloomMs;
      break;
    default:
      break;
  }
}

bool Aquarium::event_running() const
{
  if (shark_ || bloom_ms_ > 0)
    return true;
  for (const auto& s : plankton_)
    if (s.alive)
      return true;
  return food() > 0;
}

// --- Step -----------------------------------------------------------------------

void Aquarium::update(sim::Context& ctx, float dt)
{
  const uint32_t dt_ms = static_cast<uint32_t>(dt * 1000.0f);
  sim::Rng& rng = ctx.rng;

  // The schools: each centre drifts from place to place until it is time
  // for the school to move on, when its tetras leave together.
  for (int k = 0; k < kSchools; ++k)
  {
    School& sc = schools_[k];
    const Kind kind = static_cast<Kind>(k);
    if (count(kind) == 0)
    {
      sc.leaving = false;
      continue;
    }
    if (sc.leaving)
      continue;
    sc.move_ms = less(sc.move_ms, dt_ms);
    if (sc.move_ms == 0)
    {
      sc.x = frand(rng, 30, width_ - 60);
      sc.y = frand(rng, 20, sand_top_ * 3 / 5);
      sc.move_ms = static_cast<uint32_t>(rng.range(5000, 9000));
    }
    sc.stay_ms = less(sc.stay_ms, dt_ms);
    if (sc.stay_ms == 0)
    {
      sc.leaving = true;
      const int side = sc.x < static_cast<float>(width_) / 2.0f ? -1 : 1;
      for (auto& c : creatures_)
        if (c.alive && c.kind == kind)
          leave(c, side);
    }
  }

  // Now and then someone new comes in, while the tank isn't busy.
  next_arrival_ms_ = less(next_arrival_ms_, dt_ms);
  if (next_arrival_ms_ == 0)
  {
    if (rng.chance(15))
      crowd_ = rng.range(11, 16);
    if (creatures() < crowd_)
      arrive(ctx, false);
    next_arrival_ms_ = static_cast<uint32_t>(rng.range(kArriveMin, kArriveMax));
  }

  for (auto& c : creatures_)
    if (c.alive)
      move(c, dt, ctx);

  // Food sinks with a little drift, rests on the sand, then goes.
  for (auto& f : food_)
  {
    if (!f.alive)
      continue;
    if (f.rest_ms > 0)
    {
      f.rest_ms = static_cast<uint16_t>(std::min<uint32_t>(f.rest_ms + dt_ms, 60000));
      if (f.rest_ms > 6000)
        f.alive = false;
      continue;
    }
    f.phase += dt * 2.0f;
    f.x += std::sin(f.phase) * (f.type == kPellet ? 1.5f : 4.0f) * dt;
    f.y += (f.type == kPellet ? kPelletSink : kFlakeSink) * dt;
    if (f.y >= static_cast<float>(sand_top_))
      f.rest_ms = 1;
  }

  // Bubbles from the air stone, wobbling up.
  next_bubble_ms_ = less(next_bubble_ms_, dt_ms);
  if (next_bubble_ms_ == 0)
  {
    for (auto& b : bubbles_)
      if (!b.alive)
      {
        b = {static_cast<float>(bubbler_x_ + rng.range(-1, 1)), static_cast<float>(sand_top_ - 3),
             frand(rng, 0, 628) / 100.0f, static_cast<uint8_t>(rng.chance(35) ? 2 : 1), true};
        break;
      }
    next_bubble_ms_ = kBubbleEvery + static_cast<uint32_t>(rng.below(200));
  }
  for (auto& b : bubbles_)
  {
    if (!b.alive)
      continue;
    b.phase += dt * 5.0f;
    b.x += std::sin(b.phase) * 6.0f * dt;
    b.y -= kBubbleRise * dt;
    if (b.y < 3.0f)
      b.alive = false;
  }

  // Plankton: drifting specks while the bloom lasts, then thinning out.
  if (bloom_ms_ > 0)
  {
    bloom_ms_ = less(bloom_ms_, dt_ms);
    for (auto& s : plankton_)
      if (!s.alive && rng.chance(8))
      {
        s = {frand(rng, 2, width_ - 3), frand(rng, 6, sand_top_ - 6), true};
        break;
      }
  }
  else
  {
    for (auto& s : plankton_)
      if (s.alive && rng.chance(2))
        s.alive = false;
  }
  for (auto& s : plankton_)
  {
    if (!s.alive)
      continue;
    s.x = std::clamp(s.x + frand(rng, -3, 3) * dt * 3.0f, 1.0f, static_cast<float>(width_ - 2));
    s.y = std::clamp(s.y + (frand(rng, -3, 3) * 3.0f + 1.0f) * dt, 4.0f,
                     static_cast<float>(sand_top_ - 2));
  }

  if (shark_)
  {
    shark_x_ += shark_vx_ * dt;
    const float w = static_cast<float>(sprites::kShark.w * kScale);
    if (shark_x_ > static_cast<float>(width_ + 2) || shark_x_ + w < -2.0f)
      shark_ = false;
  }
}

void Aquarium::draw_plant(sim::Context& ctx, const Plant& pl)
{
  // A kelp frond: a 3-pixel stem swaying more towards its tip, with leaf
  // blades on alternate sides that lean upwards.
  gfx::Canvas fg(ctx.surface.fg());
  const float t = static_cast<float>(ms_) / 1000.0f;
  const uint8_t stem = static_cast<uint8_t>(kPlant + pl.shade * 2);
  const uint8_t light = static_cast<uint8_t>(stem + 1);
  const int base = sand_top_ + 3;
  int x0 = pl.x, x1 = pl.x;
  auto sway = [&](int k)
  {
    const float f = static_cast<float>(k) / static_cast<float>(pl.h);
    return static_cast<int>(9.0f * f * f *
                            std::sin(t * 1.1f + pl.phase - static_cast<float>(k) * 0.035f));
  };
  for (int k = 0; k < pl.h; ++k)
  {
    const int x = pl.x + sway(k);
    const int y = base - k;
    fg.hline(x - 1, y, 3, stem);
    fg.pixel(x - 1, y, light);  // the lit edge
    if (k % 12 == 6 && k < pl.h - 6)
    {
      const int side = (k / 12) & 1 ? 1 : -1;
      for (int j = 1; j <= 10; ++j)  // a blade, two pixels thick, curving up
      {
        const int bx = x + side * (1 + j);
        const int by = y - j / 2 - (j * j) / 30;
        fg.pixel(bx, by, j < 8 ? stem : light);
        fg.pixel(bx, by + 1, light);
      }
    }
    x0 = std::min(x0, x - 13);
    x1 = std::max(x1, x + 13);
  }
  const gfx::Rect r{x0, base - pl.h - 8, x1 - x0 + 1, pl.h + 12};
  if (drawn_count_ < kMaxDrawn)
    drawn_[drawn_count_++] = r;
  ctx.surface.invalidate(r);
}

void Aquarium::redraw(sim::Context& ctx)
{
  sim::Surface& s = ctx.surface;
  gfx::Canvas fg(s.fg());
  auto add_rect = [&](const gfx::Rect& r)
  {
    if (drawn_count_ < kMaxDrawn)
      drawn_[drawn_count_++] = r;
    s.invalidate(r);
  };

  for (int i = 0; i < plant_count_; ++i)
    draw_plant(ctx, plants_[i]);

  for (const auto& f : food_)
    if (f.alive)
    {
      const gfx::Rect r{static_cast<int>(f.x), static_cast<int>(f.y), 2, 2};
      fg.fill_rect(r, static_cast<uint8_t>(kFood + f.type * 2 + (static_cast<int>(f.phase) & 1)));
      add_rect(r);
    }

  for (const auto& sp : plankton_)
    if (sp.alive)
    {
      const int x = static_cast<int>(sp.x);
      const int y = static_cast<int>(sp.y);
      fg.pixel(x, y, static_cast<uint8_t>(kPlankton + (mix(x, y) % 3)));
      add_rect({x, y, 1, 1});
    }

  // Creatures: those on the sand first, then the swimmers over them.
  for (int pass = 0; pass < 2; ++pass)
    for (int i = 0; i < kMaxCreatures; ++i)
    {
      const Creature& c = creatures_[i];
      if (!c.alive || (info(c.kind).zone == Zone::kFloor) != (pass == 0))
        continue;
      const Info& in = info(c.kind);
      const int k = static_cast<int>(c.kind);
      if (c.puff_ms > 0)
      {
        // The pufferfish blown up into a spiny ball, centred where it was.
        const int x = static_cast<int>(c.x) + (width_of(c.kind) - sprites::kPuffed.w * kScale) / 2;
        const int y = static_cast<int>(c.y) + (height_of(c.kind) - sprites::kPuffed.h * kScale) / 2;
        add_rect(sprites::kPuffed.draw(fg, static_cast<int>((ms_ / 400) & 1), x, y, kPuffedColours,
                                       c.left, kScale));
        continue;
      }
      int frame = 0;
      if (in.style == Style::kJet)
        frame = c.phase < 300.0f ? 1 : 0;  // the pulse
      else if (in.frame_ms > 0 && (in.style != Style::kCrawl || c.vx != 0))
      {
        // Faster tail beats when swimming fast; legs step only when moving.
        const float speed = std::hypot(c.vx, c.vy);
        const uint32_t beat = speed > in.speed * 1.4f ? in.frame_ms / 2 : in.frame_ms;
        frame = static_cast<int>(((ms_ + static_cast<uint32_t>(i) * 97) / beat) & 1);
      }
      const int bob = in.style == Style::kHover ? static_cast<int>(std::sin(c.phase) * 3.0f) : 0;
      add_rect(in.sprite->draw(fg, frame, static_cast<int>(c.x), static_cast<int>(c.y) + bob,
                               static_cast<uint8_t>(kSpriteFirst + k * kSpriteColours), c.left,
                               kScale));
    }

  if (shark_)
    add_rect(sprites::kShark.draw(fg, static_cast<int>((ms_ / 300) & 1), static_cast<int>(shark_x_),
                                  static_cast<int>(shark_y_), kSharkColours, shark_vx_ < 0,
                                  kScale));

  for (const auto& b : bubbles_)
  {
    if (!b.alive)
      continue;
    const int x = static_cast<int>(b.x);
    const int y = static_cast<int>(b.y);
    if (b.size == 1)
    {
      fg.fill_rect({x, y, 2, 2}, kBubble);
      add_rect({x, y, 2, 2});
    }
    else
    {
      // A small ring with a highlight.
      fg.circle(x + 2, y + 2, 2, kBubble);
      fg.pixel(x + 1, y + 1, kBubble + 1);
      add_rect({x, y, 5, 5});
    }
  }
}

void Aquarium::step(sim::Context& ctx, uint32_t dt_ms)
{
  const uint32_t ms = dt_ms > 100 ? 100 : dt_ms;
  ms_ += ms;
  sim::Surface& s = ctx.surface;
  gfx::Canvas fg(s.fg());
  for (int i = 0; i < drawn_count_; ++i)
  {
    fg.fill_rect(drawn_[i], 0);
    s.invalidate(drawn_[i]);
  }
  drawn_count_ = 0;
  update(ctx, static_cast<float>(ms) / 1000.0f);
  redraw(ctx);
}

void Aquarium::tap(sim::Context& ctx, int x, int y)
{
  // A pinch of food of one kind where the tap is (not below the sand).
  drop_food(ctx, x, std::min(y, sand_top_ - 10), 6, 6,
            static_cast<uint8_t>(ctx.rng.below(kFoodTypes)));
}

}  // namespace aquarium
