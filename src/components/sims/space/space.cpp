#include "space.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <new>

#include "gfx/canvas.h"
#include "gfx/sprite.h"
#include "sprites/cube.h"
#include "sprites/dart.h"
#include "sprites/explorer.h"
#include "sprites/hauler.h"
#include "sprites/saucer.h"
#include "sprites/seedship.h"
#include "sprites/shuttle.h"
#include "sprites/tramp.h"
#include "sprites/wedge.h"

namespace space
{
namespace
{

// Palette layout.
constexpr uint8_t kSky = 1;         // one dark colour (a gradient banded on the panel)
constexpr uint8_t kStarFirst = 32;  // 32..34: star colour per depth
constexpr uint8_t kRing = 36;
constexpr uint8_t kDust = 37;         // fine dust in a debris cloud
constexpr uint8_t kMeteorFirst = 40;  // 40..42: head to tail
constexpr uint8_t kCometHead = 44;
constexpr uint8_t kCometTail = 45;  // 45..48: near to far
constexpr uint8_t kNovaFirst = 50;  // 50..53: white, yellow, orange, red
constexpr uint8_t kBeamOuter = 54;
constexpr uint8_t kBeamCore = 55;
constexpr uint8_t kPlanetFirst = 64;  // 64..111: 2 planets x 3 materials x 8 shades
constexpr int kMaterials = 3;
constexpr int kShades = 8;
constexpr int kPlanetColours = kMaterials * kShades;
constexpr uint8_t kWarpStreak = 56;  // 56..57: bright, faint
constexpr uint8_t kShipFirst = 112;  // 112..219: 12 colours per kind of ship
constexpr int kShipColours = 12;
constexpr uint8_t kDeepFirst = 224;  // 224..231 cool, 232..239 warm: faint to bright
constexpr int kDeepLevels = 8;

constexpr int32_t kOne = 256;               // fixed-point 1.0
constexpr int32_t kSpeed[3] = {8, 20, 48};  // pixels per second, per depth
constexpr int kSize[3] = {1, 1, 2};         // star size, per depth
constexpr int kWarp = 8;                    // speed multiplier while warping

constexpr int kKinds = static_cast<int>(Space::Kind::kCount);
const gfx::Sprite* const kSprites[kKinds] = {
    &sprites::kDart,  &sprites::kShuttle,  &sprites::kHauler,
    &sprites::kWedge, &sprites::kSaucer,   &sprites::kSeedship,
    &sprites::kCube,  &sprites::kExplorer, &sprites::kTramp};
constexpr float kShipSpeed[kKinds] = {60, 36, 16, 10, 44, 28, 7, 40, 40};  // pixels per second
// How often each crosses by itself; the Explorer and the Tramp only warp away.
constexpr int kShipWeight[kKinds] = {4, 3, 2, 1, 2, 2, 1, 0, 0};
constexpr int kAmbientShips = 6;  // ships crossing by themselves, at most
constexpr int kFrameMs = 150;     // engine flicker

constexpr float kDrift[2] = {0.5f, 0.3f};  // planets, pixels per second: the near one faster
// Planet images: the big planet (r up to 64, or its debris cloud) and the
// small one (r up to 14, with a ring).
constexpr int kImageBytes[2] = {161 * 161, 63 * 41};

constexpr int32_t kWarpHoldMs = 1200;  // stopped, before jumping
constexpr int32_t kWarpFadeMs = 700;   // the streak and flash after it has gone
constexpr uint32_t kShowerMs = 6000;
constexpr uint32_t kMeteorEveryMs = 120;
constexpr uint32_t kNovaMs = 2500;

// Hyperspace: accelerate; flash to white (one full redraw); arrive at a new
// view while white; flash back (one more); slow down. Few full-screen
// redraws, as the panel shows a tear line while it is being rewritten.
constexpr int32_t kHyperAccelMs = 1500;
constexpr int32_t kHyperWhiteAt = kHyperAccelMs;
constexpr int32_t kHyperArriveAt = kHyperWhiteAt + 150;
constexpr int32_t kHyperBackAt = kHyperArriveAt + 150;
constexpr int32_t kHyperMs = kHyperBackAt + 1200;
// Star speed multiplier at full jump. Kept moderate: the panel has no frame
// sync, so content that moves far each frame tears (most visibly in portrait
// on this board, where the panel refreshes across the screen).
constexpr float kHyperTop = 20;
constexpr int kStreakOverlap = 3;  // a streak is this many steps of travel long
constexpr int kMaxStreak = 64;

// Planet killer: the beam reaches out, the planet glows, then bursts.
constexpr int32_t kBeamMs = 900;
constexpr int32_t kGlowMs = 400;
constexpr int32_t kBurstMs = kBeamMs + kGlowMs;
constexpr int32_t kShockMs = 800;
constexpr int32_t kKillMs = kBurstMs + 2600;

constexpr sim::Event kEvents[] = {
    {"Meteor shower", 60, 2}, {"Comet", 120, 1},         {"Supernova", 180, 1},
    {"Hyperspace", 120, 1},   {"Planet killer", 300, 1}, {"Warp away", 90, 2},
};
enum EventIndex
{
  kMeteorShower,
  kComet,
  kSupernova,
  kHyperspace,
  kPlanetKiller,
  kWarpAway,
};

// Each look's three materials, as mid tones.
constexpr uint8_t kLooks[static_cast<int>(Space::Look::kCount)][kMaterials][3] = {
    {{226, 206, 170}, {198, 152, 104}, {152, 92, 62}},    // gas giant: cream, tan, brown
    {{40, 92, 176}, {82, 146, 72}, {236, 240, 246}},      // ocean: sea, land, cloud
    {{190, 92, 56}, {112, 62, 46}, {222, 182, 140}},      // rocky: rust, basalt, dust
    {{78, 118, 214}, {124, 160, 232}, {42, 60, 146}},     // ice giant: blue, pale, spot
    {{176, 208, 236}, {104, 146, 200}, {242, 248, 255}},  // ice: pale, cracks, snow
    {{208, 176, 112}, {170, 130, 82}, {234, 214, 166}},   // desert: sand, dunes, flats
    {{150, 100, 186}, {96, 66, 138}, {206, 170, 226}},    // toxic: violet, dark, haze
};

constexpr uint8_t kBayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
constexpr float kPi = 3.14159265f;

float frand(sim::Rng& rng, int lo, int hi)
{
  return static_cast<float>(rng.range(lo, hi));
}

uint8_t blend(int c, float white)
{
  return static_cast<uint8_t>(std::clamp(
      static_cast<int>(static_cast<float>(c) + static_cast<float>(255 - c) * white), 0, 255));
}

uint32_t mix(uint32_t a, uint32_t b, uint32_t c = 0)
{
  uint32_t h = a * 0x9E3779B1u ^ b * 0x85EBCA77u ^ c * 0xC2B2AE3Du;
  h ^= h >> 15;
  h *= 0x2C1B3C6Du;
  h ^= h >> 12;
  h *= 0x297A2D39u;
  return h ^ (h >> 15);
}

float unit(uint32_t h)  // 0 .. 1
{
  return static_cast<float>(h & 0xFFFFFF) / static_cast<float>(0x1000000);
}

// Smooth value noise in 3D, 0..1: random values on a unit lattice, blended.
float noise(float x, float y, float z, uint32_t seed)
{
  const float fx = std::floor(x), fy = std::floor(y), fz = std::floor(z);
  const int ix = static_cast<int>(fx), iy = static_cast<int>(fy), iz = static_cast<int>(fz);
  const float tx = x - fx, ty = y - fy, tz = z - fz;
  const float sx = tx * tx * (3 - 2 * tx), sy = ty * ty * (3 - 2 * ty), sz = tz * tz * (3 - 2 * tz);
  auto at = [&](int dx, int dy, int dz)
  {
    return unit(mix(static_cast<uint32_t>(ix + dx) ^ seed, static_cast<uint32_t>(iy + dy),
                    static_cast<uint32_t>(iz + dz)));
  };
  auto lerp = [](float a, float b, float t) { return a + (b - a) * t; };
  const float a = lerp(at(0, 0, 0), at(1, 0, 0), sx);
  const float b = lerp(at(0, 1, 0), at(1, 1, 0), sx);
  const float c = lerp(at(0, 0, 1), at(1, 0, 1), sx);
  const float d = lerp(at(0, 1, 1), at(1, 1, 1), sx);
  return lerp(lerp(a, b, sy), lerp(c, d, sy), sz);
}

// Two octaves: broad shapes with finer detail.
float fbm(float x, float y, float z, float scale, uint32_t seed)
{
  return 0.62f * noise(x * scale, y * scale, z * scale, seed) +
         0.38f * noise(x * scale * 2.7f, y * scale * 2.7f, z * scale * 2.7f, seed + 101);
}

// Which material a point of the surface (a unit vector) is, for each look.
int material(Space::Look look, float x, float y, float z, uint32_t seed)
{
  using Look = Space::Look;
  switch (look)
  {
    case Look::kGasGiant:
    {
      // Bands, their edges warped, and a storm spot.
      const float sx = (x - 0.25f) / 0.24f;
      const float sy = (y - 0.32f) / 0.1f;
      if (sx * sx + sy * sy < 1.0f && z > 0)
        return 2;
      const float b = y * 6.5f + (fbm(x, y, z, 1.6f, seed) - 0.5f) * 1.4f;
      return ((static_cast<int>(std::floor(b)) % 3) + 3) % 3;
    }
    case Look::kOcean:
      if (std::fabs(y) > 0.86f || fbm(x, y, z, 2.4f, seed + 7) > 0.66f)
        return 2;  // ice caps and clouds
      return fbm(x, y, z, 1.4f, seed) > 0.54f ? 1 : 0;
    case Look::kRocky:
    {
      if (std::fabs(y) > 0.9f)
        return 2;
      const float n = fbm(x, y, z, 1.7f, seed);
      return n < 0.42f ? 1 : n > 0.67f ? 2 : 0;
    }
    case Look::kIceGiant:
    {
      const float sx = (x + 0.2f) / 0.2f;
      const float sy = (y + 0.25f) / 0.09f;
      if (sx * sx + sy * sy < 1.0f && z > 0)
        return 2;
      const float b = y * 4.0f + (fbm(x, y, z, 1.2f, seed) - 0.5f) * 0.7f;
      return static_cast<int>(std::floor(b)) & 1;
    }
    case Look::kIce:
    {
      if (std::fabs(fbm(x, y, z, 2.2f, seed) - 0.5f) < 0.035f)
        return 1;  // cracks
      return fbm(x, y, z, 3.0f, seed + 3) > 0.6f ? 2 : 0;
    }
    case Look::kDesert:
    {
      const float n = fbm(x, y, z, 1.5f, seed);
      if (n > 0.68f)
        return 2;
      return std::sin(y * 22.0f + n * 9.0f) > 0.45f ? 1 : 0;  // dunes
    }
    default:  // toxic swirls
    {
      const float w = fbm(x, y, z, 1.3f, seed);
      const float n = fbm(x + w, y + w * 0.6f, z, 2.0f, seed + 11);
      return n < 0.42f ? 1 : n > 0.62f ? 2 : 0;
    }
  }
}

}  // namespace

// --- Events table ------------------------------------------------------------

int Space::event_count() const
{
  return static_cast<int>(sizeof(kEvents) / sizeof(kEvents[0]));
}

const sim::Event* Space::events() const
{
  return kEvents;
}

int Space::ships() const
{
  int n = 0;
  for (const auto& s : ships_)
    n += s.alive;
  return n;
}

// --- Setup -------------------------------------------------------------------

bool Space::begin(sim::Context& ctx)
{
  for (int i = 0; i < 2; ++i)
    if (!image_[i])
    {
      image_[i].reset(new (std::nothrow) uint8_t[kImageBytes[i]]);
      if (!image_[i])
        return false;
    }

  sim::Surface& s = ctx.surface;
  width_ = s.width();
  height_ = s.height();
  gfx::Palette& p = s.palette();
  p.set(kMeteorFirst + 0, 255, 240, 200);
  p.set(kMeteorFirst + 1, 230, 150, 80);
  p.set(kMeteorFirst + 2, 140, 70, 50);
  p.set(kCometHead, 240, 250, 255);
  p.set(kCometTail + 0, 170, 220, 255);
  p.set(kCometTail + 1, 110, 160, 220);
  p.set(kCometTail + 2, 60, 100, 170);
  p.set(kCometTail + 3, 30, 50, 100);
  p.set(kNovaFirst + 0, 255, 255, 255);
  p.set(kNovaFirst + 1, 255, 230, 120);
  p.set(kNovaFirst + 2, 255, 150, 60);
  p.set(kNovaFirst + 3, 170, 50, 40);
  p.set(kBeamOuter, 60, 230, 90);
  p.set(kBeamCore, 220, 255, 220);
  p.set(kWarpStreak + 0, 220, 240, 255);
  p.set(kWarpStreak + 1, 90, 130, 200);
  for (int k = 0; k < kKinds; ++k)
    kSprites[k]->load_colours(p, static_cast<uint8_t>(kShipFirst + k * kShipColours));

  warp_ = false;
  ms_ = 0;
  next_ship_ms_ = 1500;  // the first one soon
  ships_ = {};
  meteors_ = {};
  debris_ = {};
  shower_ms_ = 0;
  comet_ = false;
  nova_ms_ = 0;
  hyper_ms_ = -1;
  hyper_mult_ = 1;
  kill_ms_ = -1;
  streak_ = {};
  drawn_count_ = 0;
  planet_glow_ = {};
  planets_ = {};
  warp_stage_ = Warp::kIdle;

  make_planet(ctx, 0, false);
  make_planet(ctx, 1, false);
  make_deep(ctx);
  set_colours(p, 0);
  repaint_planets(ctx);
  for (auto& star : stars_)
  {
    place(star, ctx, true);
    draw_star(star, ctx, false, streak_.data());
  }
  return true;
}

void Space::end()
{
  image_[0].reset();
  image_[1].reset();
}

// --- Planets -----------------------------------------------------------------

void Space::make_planet(sim::Context& ctx, int i, bool entering)
{
  sim::Rng& rng = ctx.rng;
  Planet& pl = planets_[i];
  const Planet other = planets_[1 - i];
  pl = {};
  pl.seed = static_cast<uint32_t>(rng.below(1 << 30));
  if (i == 0)  // big, low down, partly off a side; mostly the bigger kinds
  {
    static constexpr Look kBig[] = {Look::kGasGiant, Look::kGasGiant, Look::kOcean,
                                    Look::kIceGiant, Look::kRocky,    Look::kDesert};
    pl.look = kBig[rng.below(6)];
    pl.r = static_cast<int16_t>(rng.range(40, 64));
    pl.y = static_cast<int16_t>(rng.range(height_ / 2, height_ - pl.r / 3));
    if (entering)
      pl.x = static_cast<float>(width_ + pl.r * 2 / 3);
    else
      pl.x = static_cast<float>(rng.chance(50) ? width_ + pl.r / 3 : -pl.r / 3);
  }
  else  // small, higher up, maybe ringed, clear of the big one
  {
    pl.look = static_cast<Look>(rng.below(static_cast<int>(Look::kCount)));
    if (pl.look == other.look)
      pl.look = static_cast<Look>((static_cast<int>(pl.look) + 1) % static_cast<int>(Look::kCount));
    pl.r = static_cast<int16_t>(rng.range(8, 14));
    pl.ringed = rng.chance(40);
    for (int attempt = 0; attempt < 20; ++attempt)
    {
      pl.x = entering ? static_cast<float>(width_ + pl.r * 3)
                      : static_cast<float>(rng.range(pl.r * 3, width_ - pl.r * 3));
      pl.y = static_cast<int16_t>(rng.range(pl.r * 2, height_ / 2));
      const float dx = pl.x - other.x;
      const float dy = static_cast<float>(pl.y - other.y);
      const float apart = static_cast<float>(other.r + pl.r * 4);
      if (other.r == 0 || dx * dx + dy * dy > apart * apart)
        break;
    }
  }
  pl.drawn_x = static_cast<int16_t>(pl.x);
  planet_glow_[i] = 0;
  render_planet(i);
}

void Space::half_size(const Planet& pl, int* hw, int* hh) const
{
  if (pl.broken)  // a debris cloud a little wider than the planet was
  {
    *hw = *hh = pl.r * 6 / 5 + 3;
    return;
  }
  *hw = pl.ringed ? pl.r * 21 / 10 + 2 : pl.r + 1;
  *hh = pl.r + 2;
}

gfx::Rect Space::planet_rect(const Planet& pl) const
{
  int hw, hh;
  half_size(pl, &hw, &hh);
  return {static_cast<int>(pl.x) - hw, pl.y - hh, 2 * hw + 1, 2 * hh + 1};
}

void Space::set_colours(gfx::Palette& p, float white)
{
  p.set(kSky, blend(2, white), blend(2, white), blend(10, white));
  p.set(kStarFirst + 0, blend(110, white), blend(110, white), blend(140, white));
  p.set(kStarFirst + 1, blend(180, white), blend(180, white), blend(210, white));
  p.set(kStarFirst + 2, blend(255, white), blend(255, white), blend(240, white));
  for (int i = 0; i < 2; ++i)
  {
    const float w = std::max(white, planet_glow_[i]);
    for (int m = 0; m < kMaterials; ++m)
    {
      const uint8_t* t = kLooks[static_cast<int>(planets_[i].look)][m];
      for (int sh = 0; sh < kShades; ++sh)
      {
        const int f = 16 + sh * (104 - 16) / (kShades - 1);  // 16% .. 104%
        p.set(static_cast<uint8_t>(kPlanetFirst + i * kPlanetColours + m * kShades + sh),
              blend(std::min(255, t[0] * f / 100), w), blend(std::min(255, t[1] * f / 100), w),
              blend(std::min(255, t[2] * f / 100), w));
      }
    }
  }
  p.set(kRing, blend(190, white), blend(180, white), blend(160, white));
  for (int l = 0; l < kDeepLevels; ++l)  // deep sky: faint cool and warm ramps
  {
    p.set(static_cast<uint8_t>(kDeepFirst + l), blend(10 + l * 21, white),
          blend(12 + l * 21, white), blend(30 + l * 24, white));
    p.set(static_cast<uint8_t>(kDeepFirst + kDeepLevels + l), blend(28 + l * 26, white),
          blend(22 + l * 23, white), blend(16 + l * 18, white));
  }
  p.set(kDust, blend(84, white), blend(78, white), blend(76, white));
}

void Space::render_planet(int i)
{
  const Planet& pl = planets_[i];
  int hw, hh;
  half_size(pl, &hw, &hh);
  const int w = 2 * hw + 1;
  const int h = 2 * hh + 1;
  image_w_[i] = w;
  image_h_[i] = h;
  uint8_t* img = image_[i].get();
  if (!img || w * h > kImageBytes[i])
    return;
  std::memset(img, 0, static_cast<size_t>(w * h));
  auto put = [&](int x, int y, uint8_t c)
  {
    x += hw;
    y += hh;
    if (x >= 0 && x < w && y >= 0 && y < h)
      img[y * w + x] = c;
  };
  const uint8_t first = static_cast<uint8_t>(kPlanetFirst + i * kPlanetColours);
  const float r = static_cast<float>(pl.r);

  if (pl.broken)
  {
    // A cloud of debris: fragments in the planet's colours, densest at the
    // middle and thinning outwards, with fine dust further out.
    const float reach = static_cast<float>(hw - 2);
    const int pieces = pl.r * 10 + 40;
    for (int n = 0; n < pieces; ++n)
    {
      const uint32_t h1 = mix(pl.seed, static_cast<uint32_t>(n), 1);
      const uint32_t h2 = mix(pl.seed, static_cast<uint32_t>(n), 2);
      const float a = unit(h1) * 2.0f * kPi;
      const float d = reach * std::pow(unit(h2), 1.4f);
      const int x = static_cast<int>(std::cos(a) * d);
      const int y = static_cast<int>(std::sin(a) * d * 0.85f);
      const int size = (h1 >> 24) < 18 ? 3 : (h1 >> 24) < 80 ? 2 : 1;
      const int m = static_cast<int>((h2 >> 24) % kMaterials);
      const int sh = 2 + static_cast<int>((h2 >> 20) % 5);
      const uint8_t c = static_cast<uint8_t>(first + m * kShades + sh);
      for (int dy = 0; dy < size; ++dy)
        for (int dx = 0; dx < size; ++dx)
          put(x + dx, y + dy, (size == 3 && dx == 2 && dy == 2) ? 0 : c);
    }
    for (int n = 0; n < pieces / 2; ++n)
    {
      const uint32_t h1 = mix(pl.seed, static_cast<uint32_t>(n), 3);
      const float a = unit(h1) * 2.0f * kPi;
      const float d = reach * std::sqrt(unit(mix(pl.seed, static_cast<uint32_t>(n), 4)));
      put(static_cast<int>(std::cos(a) * d), static_cast<int>(std::sin(a) * d * 0.85f), kDust);
    }
    return;
  }

  auto ring = [&](bool front)
  {
    // An ellipse twice the planet's width; the back half is hidden by it.
    const float rx = 2.1f * r;
    const float ry = 0.45f * r;
    for (int a = 0; a < 360; ++a)
    {
      const float t = static_cast<float>(a) * kPi / 180.0f;
      const int x = static_cast<int>(std::cos(t) * rx);
      const int y = static_cast<int>(std::sin(t) * ry - std::cos(t) * ry * 0.4f);
      if ((y >= 0) == front)
        put(x, y, kRing);
    }
  };

  if (pl.ringed)
    ring(false);
  // Lit from the upper left; the surface from the planet's look; shades
  // dithered (in the planet's own coordinates, so they move with it).
  for (int dy = -pl.r; dy <= pl.r; ++dy)
    for (int dx = -pl.r; dx <= pl.r; ++dx)
    {
      if (dx * dx + dy * dy > pl.r * pl.r)
        continue;
      const float nx = static_cast<float>(dx) / r;
      const float ny = static_cast<float>(dy) / r;
      const float nz = std::sqrt(std::max(0.0f, 1.0f - nx * nx - ny * ny));
      const float light = std::max(0.0f, -0.55f * nx - 0.5f * ny + 0.67f * nz);
      const int m = material(pl.look, nx, ny, nz, pl.seed);
      const float v = light * static_cast<float>(kShades - 1) +
                      static_cast<float>(kBayer[(dy + 64) & 3][(dx + 64) & 3]) / 16.0f - 0.5f;
      const int sh = std::clamp(static_cast<int>(std::lround(v)), 0, kShades - 1);
      put(dx, dy, static_cast<uint8_t>(first + m * kShades + sh));
    }
  if (pl.ringed)
    ring(true);
}

void Space::blit_planet(sim::Context& ctx, int i)
{
  const uint8_t* img = image_[i].get();
  if (!img)
    return;
  const Planet& pl = planets_[i];
  const int w = image_w_[i];
  const int h = image_h_[i];
  const int x0 = static_cast<int>(pl.x) - w / 2;
  const int y0 = pl.y - h / 2;
  gfx::IndexedLayer& bg = ctx.surface.bg();
  for (int y = std::max(0, -y0); y < h && y0 + y < height_; ++y)
  {
    uint8_t* row = bg.row(y0 + y);
    const uint8_t* src = img + y * w;
    for (int x = std::max(0, -x0); x < w && x0 + x < width_; ++x)
      if (src[x])
        row[x0 + x] = src[x];
  }
}

void Space::repaint_planets(sim::Context& ctx)
{
  backdrop(ctx, {0, 0, width_, height_});
  for (int i = 0; i < 2; ++i)
  {
    blit_planet(ctx, i);
    planets_[i].drawn_x = static_cast<int16_t>(planets_[i].x);
  }
  ctx.surface.invalidate_all();
}

void Space::drift_planets(sim::Context& ctx, float dt)
{
  bool moved = false;
  gfx::Rect old[2];
  for (int i = 0; i < 2; ++i)
  {
    Planet& pl = planets_[i];
    // Where it is drawn now, before it moves.
    old[i] = planet_rect(pl);
    old[i].x += pl.drawn_x - static_cast<int>(pl.x);
    pl.x -= kDrift[i] * dt;
    if (static_cast<int>(pl.x) != pl.drawn_x)
      moved = true;
    // Gone off the left: a new one comes in from the right.
    if (planet_rect(pl).right() < 0)
    {
      make_planet(ctx, i, true);
      set_colours(ctx.surface.palette(), 0);
      moved = true;
    }
  }
  if (!moved)
    return;
  // Clear where both were, then copy both in again (they may overlap).
  gfx::Canvas bg(ctx.surface.bg());
  for (int i = 0; i < 2; ++i)
  {
    backdrop(ctx, old[i]);
    ctx.surface.invalidate(old[i]);
  }
  for (int i = 0; i < 2; ++i)
  {
    blit_planet(ctx, i);
    planets_[i].drawn_x = static_cast<int16_t>(planets_[i].x);
    ctx.surface.invalidate(planet_rect(planets_[i]));
  }
}

// --- Deep sky ----------------------------------------------------------------

void Space::make_deep(sim::Context& ctx)
{
  // One to three distant objects, apart from each other.
  sim::Rng& rng = ctx.rng;
  deep_count_ = 1 + rng.below(3);
  for (int i = 0; i < deep_count_; ++i)
  {
    DeepObject& d = deep_[i];
    d.kind = static_cast<Deep>(rng.below(static_cast<int>(Deep::kCount)));
    switch (d.kind)
    {
      case Deep::kGlobular:
        d.r = static_cast<int16_t>(rng.range(6, 9));
        break;
      case Deep::kOpen:
        d.r = static_cast<int16_t>(rng.range(14, 22));
        break;
      default:
        d.r = static_cast<int16_t>(rng.range(10, 22));
        break;
    }
    d.ratio = frand(rng, 30, 100) / 100.0f;
    d.angle = frand(rng, 0, 179) * kPi / 180.0f;
    d.seed = static_cast<uint32_t>(rng.below(1 << 30));
    for (int attempt = 0; attempt < 12; ++attempt)
    {
      d.x = static_cast<int16_t>(rng.range(d.r, width_ - d.r));
      d.y = static_cast<int16_t>(rng.range(d.r, height_ - d.r));
      bool clear = true;
      for (int j = 0; j < i && clear; ++j)
      {
        const int dx = d.x - deep_[j].x;
        const int dy = d.y - deep_[j].y;
        const int apart = d.r + deep_[j].r + 12;
        clear = dx * dx + dy * dy > apart * apart;
      }
      if (clear)
        break;
    }
  }
}

void Space::draw_deep(sim::Context& ctx, const DeepObject& d, const gfx::Rect& clip)
{
  const gfx::Rect box =
      gfx::Rect{d.x - d.r - 2, d.y - d.r - 2, 2 * d.r + 5, 2 * d.r + 5}.intersect(clip).intersect(
          {0, 0, width_, height_});
  if (box.empty())
    return;
  gfx::IndexedLayer& bg = ctx.surface.bg();
  const uint8_t cool = kDeepFirst;
  const uint8_t warm = kDeepFirst + kDeepLevels;

  if (d.kind == Deep::kGlobular || d.kind == Deep::kOpen)
  {
    // Stars: a dense ball, or a loose scatter of bright ones.
    const bool ball = d.kind == Deep::kGlobular;
    const int n = ball ? 70 : 16;
    for (int k = 0; k < n; ++k)
    {
      const uint32_t h = mix(d.seed, static_cast<uint32_t>(k), 5);
      const float a = unit(h) * 2.0f * kPi;
      const float u = unit(mix(d.seed, static_cast<uint32_t>(k), 6));
      const float dist = static_cast<float>(d.r) * (ball ? u * u : std::sqrt(u));
      const int x = d.x + static_cast<int>(std::cos(a) * dist);
      const int y = d.y + static_cast<int>(std::sin(a) * dist);
      const int level =
          ball ? 4 + static_cast<int>((h >> 25) % 4) : 6 + static_cast<int>((h >> 25) % 2);
      const int size = !ball && (h >> 28) < 4 ? 2 : 1;
      for (int dy = 0; dy < size; ++dy)
        for (int dx = 0; dx < size; ++dx)
          if (box.contains(x + dx, y + dy))
            bg.row(y + dy)[x + dx] = static_cast<uint8_t>((ball ? warm : cool) + level);
    }
    return;
  }

  // Galaxies: brightness from a core, arms or a bar, or patches; faint, and
  // dithered into the ramp's levels.
  const float r = static_cast<float>(d.r);
  const float ca = std::cos(d.angle);
  const float sa = std::sin(d.angle);
  for (int y = box.y; y < box.bottom(); ++y)
    for (int x = box.x; x < box.right(); ++x)
    {
      const float dx = static_cast<float>(x - d.x);
      const float dy = static_cast<float>(y - d.y);
      const float u = (dx * ca + dy * sa) / r;
      const float v = (-dx * sa + dy * ca) / (r * d.ratio);
      const float rr = std::sqrt(u * u + v * v);
      if (rr > 1.1f)
        continue;
      float b = 0;
      bool warm_part = false;
      switch (d.kind)
      {
        case Deep::kElliptical:
          b = 0.9f * std::exp(-(rr * rr) / 0.16f);
          warm_part = true;
          break;
        case Deep::kIrregular:
        {
          const float n = noise(u * 2.5f, v * 2.5f, 0.5f, d.seed);
          b = std::max(0.0f, (n - 0.35f) * 1.6f) * std::exp(-rr * 1.4f) +
              0.3f * std::exp(-(rr * rr) / 0.02f);
          break;
        }
        default:  // spiral, barred: a core and two winding arms
        {
          const float core = std::exp(-(rr * rr) / 0.03f);
          const float theta = std::atan2(v, u);
          const float arms = std::cos(2.0f * (theta - 3.2f * std::log(rr + 0.08f)));
          b = core + 0.55f * std::pow(std::max(0.0f, arms), 3.0f) * std::exp(-rr * 2.2f);
          if (d.kind == Deep::kBarred && std::fabs(v) < 0.1f && std::fabs(u) < 0.45f)
            b += 0.45f * std::exp(-(u * u) / 0.12f);
          warm_part = rr < 0.22f;
          break;
        }
      }
      const float level = b * static_cast<float>(kDeepLevels) +
                          static_cast<float>(kBayer[y & 3][x & 3]) / 16.0f - 0.5f;
      const int l = std::min(kDeepLevels - 1, static_cast<int>(level));
      if (l >= 1)
        bg.row(y)[x] = static_cast<uint8_t>((warm_part ? warm : cool) + l);
    }
}

void Space::backdrop(sim::Context& ctx, const gfx::Rect& r)
{
  gfx::Canvas bg(ctx.surface.bg());
  bg.fill_rect(r, kSky);
  for (int i = 0; i < deep_count_; ++i)
    draw_deep(ctx, deep_[i], r);
}

// --- Stars -------------------------------------------------------------------

gfx::Rect Space::star_rect(const Star& star, const int* streak) const
{
  // A streak trails to the right, behind a star moving left.
  return {star.x / kOne, star.y, kSize[star.depth] + streak[star.depth], kSize[star.depth]};
}

void Space::place(Star& star, sim::Context& ctx, bool anywhere)
{
  const int w = ctx.surface.width();
  star.depth = static_cast<uint8_t>(ctx.rng.below(10) < 6 ? 0 : ctx.rng.below(10) < 7 ? 1 : 2);
  star.x = (anywhere ? ctx.rng.below(w) : w) * kOne;
  star.y = static_cast<int16_t>(ctx.rng.below(ctx.surface.height() - kSize[star.depth] + 1));
}

void Space::draw_star(const Star& star, sim::Context& ctx, bool erase, const int* streak)
{
  const gfx::Rect r = star_rect(star, streak).intersect({0, 0, width_, height_});
  if (r.empty())
    return;
  gfx::IndexedLayer& fg = ctx.surface.fg();
  const gfx::IndexedLayer& bg = ctx.surface.bg();
  const uint8_t c = erase ? 0 : static_cast<uint8_t>(kStarFirst + star.depth);
  for (int y = r.y; y < r.bottom(); ++y)
  {
    uint8_t* row = fg.row(y);
    const uint8_t* back = bg.row(y);
    for (int x = r.x; x < r.right(); ++x)
      if (erase || back[x] == kSky || back[x] >= kDeepFirst)  // behind planets only
        row[x] = c;
  }
  ctx.surface.invalidate(r);
}

// --- Ships -------------------------------------------------------------------

bool Space::launch(Kind kind, float x, float y, float vx)
{
  for (auto& s : ships_)
    if (!s.alive)
    {
      s = {x, y, vx, 0.0f, kind, true};
      return true;
    }
  return false;
}

void Space::launch_random(sim::Context& ctx)
{
  int total = 0;
  for (int w : kShipWeight)
    total += w;
  int pick = ctx.rng.below(total);
  int k = 0;
  while ((pick -= kShipWeight[k]) >= 0)
    ++k;
  const Kind kind = static_cast<Kind>(k);
  const gfx::Sprite& sp = *kSprites[k];
  const bool right = ctx.rng.chance(50);
  const float speed = kShipSpeed[k] * frand(ctx.rng, 85, 115) / 100.0f;
  const float y = frand(ctx.rng, 8, height_ - sp.h - 8);
  launch(kind, right ? -static_cast<float>(sp.w) : static_cast<float>(width_), y,
         right ? speed : -speed);
}

// --- Events ------------------------------------------------------------------

void Space::start_event(sim::Context& ctx, int index)
{
  sim::Rng& rng = ctx.rng;
  switch (index)
  {
    case kWarpAway:
    {
      // The Explorer or the Tramp flies in, stops a little past the middle,
      // then jumps away the way it was going.
      warp_kind_ = rng.chance(50) ? Kind::kExplorer : Kind::kTramp;
      const gfx::Sprite& sp = *kSprites[static_cast<int>(warp_kind_)];
      const bool right = rng.chance(50);
      warp_vx_ = right ? 1.0f : -1.0f;  // direction; the speed varies by stage
      warp_x_ = right ? -static_cast<float>(sp.w) : static_cast<float>(width_);
      warp_y_ = frand(rng, 16, height_ - sp.h - 16);
      warp_stop_x_ = right ? static_cast<float>(width_) * 0.55f - static_cast<float>(sp.w)
                           : static_cast<float>(width_) * 0.45f;
      warp_stage_ = Warp::kArriving;
      warp_ms_ = 0;
      break;
    }
    case kMeteorShower:
      shower_ms_ = kShowerMs;
      next_meteor_ms_ = 0;
      break;
    case kComet:  // a slow crossing, high up
    {
      const bool right = rng.chance(50);
      comet_ = true;
      comet_x_ = right ? -10.0f : static_cast<float>(width_ + 10);
      comet_y_ = frand(rng, 10, height_ / 2);
      comet_vx_ = (right ? 1.0f : -1.0f) * frand(rng, 18, 26);
      comet_vy_ = frand(rng, 3, 9);
      break;
    }
    case kSupernova:  // somewhere on the sky
      nova_ms_ = kNovaMs;
      for (int attempt = 0; attempt < 10; ++attempt)
      {
        nova_x_ = static_cast<int16_t>(rng.range(30, width_ - 30));
        nova_y_ = static_cast<int16_t>(rng.range(30, height_ - 30));
        const uint8_t back = ctx.surface.bg().row(nova_y_)[nova_x_];
        if (back == kSky || back >= kDeepFirst)  // not on a planet
          break;
      }
      break;
    case kHyperspace:
      hyper_ms_ = 0;
      hyper_stage_ = 0;
      break;
    case kPlanetKiller:
    {
      // The target: an intact planet whose centre is on screen, the small
      // one first; with none, the beam misses into space.
      kill_target_ = -1;
      for (int i : {1, 0})
      {
        const Planet& pl = planets_[i];
        if (!pl.broken && pl.x >= 0 && pl.x < static_cast<float>(width_))
        {
          kill_target_ = i;
          break;
        }
      }
      if (kill_target_ >= 0)
      {
        beam_x1_ = static_cast<int16_t>(planets_[kill_target_].x);
        beam_y1_ = planets_[kill_target_].y;
      }
      else
      {
        beam_x1_ = static_cast<int16_t>(rng.range(width_ / 4, width_ * 3 / 4));
        beam_y1_ = static_cast<int16_t>(rng.range(height_ / 4, height_ * 3 / 4));
      }
      // Fired from beyond the far side, at a slant.
      const bool from_right = beam_x1_ < width_ / 2;
      beam_x0_ = static_cast<int16_t>(from_right ? width_ + 20 : -20);
      beam_y0_ = static_cast<int16_t>(rng.range(0, height_ / 3));
      kill_ms_ = 0;
      break;
    }
    default:
      break;
  }
}

bool Space::event_running() const
{
  if (warp_stage_ != Warp::kIdle)
    return true;
  for (const auto& m : meteors_)
    if (m.alive)
      return true;
  return shower_ms_ > 0 || comet_ || nova_ms_ > 0 || hyper_ms_ >= 0 || kill_ms_ >= 0;
}

void Space::new_view(sim::Context& ctx)
{
  // Somewhere else: new planets and stars, and none of the old ships.
  ships_ = {};
  meteors_ = {};
  debris_ = {};
  comet_ = false;
  nova_ms_ = 0;
  shower_ms_ = 0;
  warp_stage_ = Warp::kIdle;
  planets_ = {};
  make_planet(ctx, 0, false);
  make_planet(ctx, 1, false);
  make_deep(ctx);
  repaint_planets(ctx);
  ctx.surface.fg().clear(0);
  drawn_count_ = 0;
  for (auto& star : stars_)
    place(star, ctx, true);
}

void Space::hyperspace(sim::Context& ctx, uint32_t dt_ms)
{
  if (hyper_ms_ < 0)
    return;
  hyper_ms_ += static_cast<int32_t>(dt_ms);
  const int32_t t = hyper_ms_;
  if (t < kHyperAccelMs)
  {
    const float f = static_cast<float>(t) / kHyperAccelMs;
    hyper_mult_ = 1.0f + f * f * (kHyperTop - 1.0f);
  }
  else if (t < kHyperBackAt)
  {
    hyper_mult_ = kHyperTop;
  }
  else if (t < kHyperMs)
  {
    const float f = 1.0f - static_cast<float>(t - kHyperBackAt) / (kHyperMs - kHyperBackAt);
    hyper_mult_ = 1.0f + f * f * (kHyperTop - 1.0f);
  }
  else
  {
    hyper_ms_ = -1;
    hyper_mult_ = 1;
    return;
  }
  // The flash: a palette change, so each stage redraws the screen once.
  if (hyper_stage_ == 0 && t >= kHyperWhiteAt)
  {
    set_colours(ctx.surface.palette(), 1);
    ctx.surface.invalidate_all();
    hyper_stage_ = 1;
  }
  if (hyper_stage_ == 1 && t >= kHyperArriveAt)
  {
    new_view(ctx);  // unseen: everything is white
    set_colours(ctx.surface.palette(), 1);
    hyper_stage_ = 2;
  }
  if (hyper_stage_ == 2 && t >= kHyperBackAt)
  {
    set_colours(ctx.surface.palette(), 0);
    ctx.surface.invalidate_all();
    hyper_stage_ = 3;
  }
}

void Space::planet_killer(sim::Context& ctx, uint32_t dt_ms)
{
  if (kill_ms_ < 0)
    return;
  const int32_t before = kill_ms_;
  kill_ms_ += static_cast<int32_t>(dt_ms);
  const int i = kill_target_;
  if (i >= 0 && kill_ms_ >= kBeamMs && before < kBurstMs)
  {
    // Glowing white-hot, then bursting into a cloud of debris.
    Planet& pl = planets_[i];
    if (kill_ms_ < kBurstMs)
    {
      planet_glow_[i] = static_cast<float>(kill_ms_ - kBeamMs) / kGlowMs;
    }
    else
    {
      planet_glow_[i] = 0;
      pl.broken = true;
      pl.ringed = false;
      render_planet(i);
      repaint_planets(ctx);
      for (auto& d : debris_)  // flying out in its colours
      {
        const float a = frand(ctx.rng, 0, 359) * kPi / 180.0f;
        const float v = frand(ctx.rng, 25, 90);
        d = {pl.x,
             static_cast<float>(pl.y),
             std::cos(a) * v,
             std::sin(a) * v,
             static_cast<int16_t>(ctx.rng.range(1200, 2400)),
             static_cast<uint8_t>(kPlanetFirst + i * kPlanetColours +
                                  ctx.rng.below(kMaterials) * kShades + ctx.rng.range(3, 7))};
      }
    }
    set_colours(ctx.surface.palette(), 0);
    ctx.surface.invalidate(planet_rect(pl));
  }
  if (kill_ms_ >= kKillMs)
    kill_ms_ = -1;
}

// --- Step ----------------------------------------------------------------------

void Space::warp_away(sim::Context& ctx, float dt)
{
  (void)ctx;
  const int dt_ms = static_cast<int>(dt * 1000.0f);
  warp_ms_ += dt_ms;
  const float dir = warp_vx_ > 0 ? 1.0f : -1.0f;
  const int w = kSprites[static_cast<int>(warp_kind_)]->w;
  switch (warp_stage_)
  {
    case Warp::kArriving:
    {
      // Slowing as it nears its stop.
      const float left = (warp_stop_x_ - warp_x_) * dir;
      const float speed = std::max(6.0f, std::min(kShipSpeed[static_cast<int>(warp_kind_)], left));
      warp_x_ += dir * speed * dt;
      if ((warp_stop_x_ - warp_x_) * dir <= 0.5f)
        warp_stage_ = Warp::kHolding, warp_ms_ = 0;
      break;
    }
    case Warp::kHolding:
      if (warp_ms_ >= kWarpHoldMs)
      {
        warp_stage_ = Warp::kJumping;
        warp_ms_ = 0;
        warp_from_x_ = dir > 0 ? warp_x_ : warp_x_ + static_cast<float>(w);
      }
      break;
    case Warp::kJumping:
      // Faster and faster, until it is off the screen.
      warp_x_ +=
          dir * (40.0f + static_cast<float>(warp_ms_) * static_cast<float>(warp_ms_) * 0.004f) * dt;
      if (warp_x_ > static_cast<float>(width_) || warp_x_ + static_cast<float>(w) < 0)
        warp_stage_ = Warp::kFading, warp_ms_ = 0;
      break;
    case Warp::kFading:
      if (warp_ms_ >= kWarpFadeMs)
        warp_stage_ = Warp::kIdle;
      break;
    default:
      break;
  }
}

void Space::update(sim::Context& ctx, float dt)
{
  const uint32_t dt_ms = static_cast<uint32_t>(dt * 1000.0f);
  if (warp_stage_ != Warp::kIdle)
    warp_away(ctx, dt);

  for (auto& s : ships_)
  {
    if (!s.alive)
      continue;
    s.x += s.vx * dt;
    s.bob += dt * 3.0f;
    const int w = kSprites[static_cast<int>(s.kind)]->w;
    if ((s.vx > 0 && s.x > static_cast<float>(width_ + 2)) ||
        (s.vx < 0 && s.x + static_cast<float>(w) < -2.0f))
      s.alive = false;
  }

  // Now and then a ship crosses by itself (not mid-jump).
  next_ship_ms_ = next_ship_ms_ > dt_ms ? next_ship_ms_ - dt_ms : 0;
  if (next_ship_ms_ == 0)
  {
    if (ships() < kAmbientShips && hyper_ms_ < 0)
      launch_random(ctx);
    next_ship_ms_ = static_cast<uint32_t>(ctx.rng.range(4000, 12000));
  }

  if (shower_ms_ > 0)
  {
    shower_ms_ = shower_ms_ > dt_ms ? shower_ms_ - dt_ms : 0;
    next_meteor_ms_ = next_meteor_ms_ > dt_ms ? next_meteor_ms_ - dt_ms : 0;
    if (next_meteor_ms_ == 0)
    {
      for (auto& m : meteors_)
        if (!m.alive)
        {
          m = {frand(ctx.rng, width_ / 3, width_ + 40), -4.0f, -frand(ctx.rng, 70, 130),
               frand(ctx.rng, 90, 150), true};
          break;
        }
      next_meteor_ms_ = kMeteorEveryMs;
    }
  }
  for (auto& m : meteors_)
  {
    if (!m.alive)
      continue;
    m.x += m.vx * dt;
    m.y += m.vy * dt;
    if (m.y > static_cast<float>(height_ + 4) || m.x < -10.0f)
      m.alive = false;
  }

  for (auto& d : debris_)
  {
    if (d.life_ms <= 0)
      continue;
    d.x += d.vx * dt;
    d.y += d.vy * dt;
    d.life_ms = static_cast<int16_t>(std::max(0, d.life_ms - static_cast<int>(dt_ms)));
  }

  if (comet_)
  {
    comet_x_ += comet_vx_ * dt;
    comet_y_ += comet_vy_ * dt;
    if (comet_x_ < -40.0f || comet_x_ > static_cast<float>(width_ + 40) ||
        comet_y_ > static_cast<float>(height_ + 40))
      comet_ = false;
  }

  nova_ms_ = nova_ms_ > dt_ms ? nova_ms_ - dt_ms : 0;
}

void Space::redraw(sim::Context& ctx)
{
  sim::Surface& s = ctx.surface;
  gfx::Canvas fg(s.fg());
  auto add = [&](const gfx::Rect& r)
  {
    if (drawn_count_ < kMaxDrawn)
      drawn_[drawn_count_++] = r;
    s.invalidate(r);
  };

  if (kill_ms_ >= 0 && kill_ms_ < kBurstMs)
  {
    // The beam reaches out from beyond the edge to its target.
    const float t = std::min(1.0f, static_cast<float>(kill_ms_) / kBeamMs);
    const int x1 = beam_x0_ + static_cast<int>(static_cast<float>(beam_x1_ - beam_x0_) * t);
    const int y1 = beam_y0_ + static_cast<int>(static_cast<float>(beam_y1_ - beam_y0_) * t);
    fg.line(beam_x0_, beam_y0_ - 1, x1, y1 - 1, kBeamOuter);
    fg.line(beam_x0_, beam_y0_ + 1, x1, y1 + 1, kBeamOuter);
    fg.line(beam_x0_, beam_y0_, x1, y1, kBeamCore);
    add({std::min<int>(beam_x0_, x1) - 1, std::min<int>(beam_y0_, y1) - 2,
         std::abs(x1 - beam_x0_) + 3, std::abs(y1 - beam_y0_) + 5});
  }
  if (kill_ms_ >= kBurstMs && kill_ms_ < kBurstMs + kShockMs && kill_target_ >= 0)
  {
    // The burst's shockwave.
    const Planet& pl = planets_[kill_target_];
    const float t = static_cast<float>(kill_ms_ - kBurstMs) / kShockMs;
    const int r = pl.r + static_cast<int>(t * static_cast<float>(pl.r * 2));
    const uint8_t c = static_cast<uint8_t>(kNovaFirst + std::min(3, static_cast<int>(t * 4.0f)));
    fg.circle(static_cast<int>(pl.x), pl.y, r, c);
    add({static_cast<int>(pl.x) - r - 1, pl.y - r - 1, 2 * r + 3, 2 * r + 3});
  }
  for (const auto& d : debris_)
  {
    if (d.life_ms <= 0)
      continue;
    const int size = d.life_ms > 800 ? 2 : 1;
    const gfx::Rect r{static_cast<int>(d.x), static_cast<int>(d.y), size, size};
    fg.fill_rect(r, d.colour);
    add(r);
  }

  if (warp_stage_ != Warp::kIdle)
  {
    // The warping ship, its streak back to where it jumped, and the flash.
    const int k = static_cast<int>(warp_kind_);
    const gfx::Sprite& sp = *kSprites[k];
    const bool left = warp_vx_ < 0;
    const int x = static_cast<int>(warp_x_);
    const int y = static_cast<int>(warp_y_);
    const int mid = y + sp.h / 2;
    if (warp_stage_ == Warp::kJumping || warp_stage_ == Warp::kFading)
    {
      const int from = static_cast<int>(warp_from_x_);
      const int to = warp_stage_ == Warp::kFading ? (left ? 0 : width_ - 1) : (left ? x + sp.w : x);
      const bool faint = warp_stage_ == Warp::kFading && warp_ms_ > kWarpFadeMs / 2;
      const int x0 = std::min(from, to);
      const int len = std::abs(to - from) + 1;
      fg.hline(x0, mid, len, faint ? kWarpStreak + 1 : kWarpStreak);
      if (!faint)
      {
        fg.hline(x0, mid - 1, len, kWarpStreak + 1);
        fg.hline(x0, mid + 1, len, kWarpStreak + 1);
      }
      add({x0, mid - 1, len, 3});
      const int ring = std::min(12, static_cast<int>(warp_ms_ / 30));  // the flash where it jumped
      if (warp_stage_ == Warp::kJumping && ring < 12)
      {
        fg.circle(from, mid, 2 + ring, kNovaFirst + std::min(3, ring / 3));
        add({from - 15, mid - 15, 31, 31});
      }
    }
    if (warp_stage_ != Warp::kFading)
      add(sp.draw(fg, static_cast<int>((ms_ / kFrameMs) & 1), x, y,
                  static_cast<uint8_t>(kShipFirst + k * kShipColours), left));
  }

  for (const auto& sh : ships_)
  {
    if (!sh.alive)
      continue;
    const int k = static_cast<int>(sh.kind);
    const float wobble = sh.kind == Kind::kSaucer ? std::sin(sh.bob) * 2.0f : 0.0f;
    add(kSprites[k]->draw(fg, static_cast<int>((ms_ / kFrameMs) & 1), static_cast<int>(sh.x),
                          static_cast<int>(sh.y + wobble),
                          static_cast<uint8_t>(kShipFirst + k * kShipColours), sh.vx < 0));
  }

  for (const auto& m : meteors_)
  {
    if (!m.alive)
      continue;
    // A bright head and a short fading trail behind it.
    const int x = static_cast<int>(m.x);
    const int y = static_cast<int>(m.y);
    int x0 = x, y0 = y, x1 = x, y1 = y;
    for (int k = 0; k < 3; ++k)
    {
      const int px = static_cast<int>(m.x - m.vx * 0.012f * static_cast<float>(k));
      const int py = static_cast<int>(m.y - m.vy * 0.012f * static_cast<float>(k));
      fg.pixel(px, py, static_cast<uint8_t>(kMeteorFirst + k));
      x0 = std::min(x0, px), y0 = std::min(y0, py), x1 = std::max(x1, px), y1 = std::max(y1, py);
    }
    add({x0, y0, x1 - x0 + 1, y1 - y0 + 1});
  }

  if (comet_)
  {
    // A tail streaming back from the head, widening and fading.
    const float len = std::sqrt(comet_vx_ * comet_vx_ + comet_vy_ * comet_vy_);
    const float ux = comet_vx_ / len;
    const float uy = comet_vy_ / len;
    const int hx = static_cast<int>(comet_x_);
    const int hy = static_cast<int>(comet_y_);
    constexpr int kTail = 20;
    for (int k = kTail; k >= 1; --k)
    {
      const int px = hx - static_cast<int>(ux * static_cast<float>(k));
      const int py = hy - static_cast<int>(uy * static_cast<float>(k));
      const uint8_t c = static_cast<uint8_t>(kCometTail + std::min(3, k * 4 / kTail));
      fg.pixel(px, py, c);
      if (k > 6 && (k & 1))
      {
        fg.pixel(px - static_cast<int>(uy * 2.0f), py + static_cast<int>(ux * 2.0f), c);
        fg.pixel(px + static_cast<int>(uy * 2.0f), py - static_cast<int>(ux * 2.0f), c);
      }
    }
    fg.fill_rect({hx, hy, 2, 2}, kCometHead);
    add({hx - kTail - 3, hy - kTail - 3, 2 * kTail + 8, 2 * kTail + 8});
  }

  if (nova_ms_ > 0)
  {
    // A flash that swells, then a ring that spreads and reddens.
    const float t = 1.0f - static_cast<float>(nova_ms_) / static_cast<float>(kNovaMs);
    int r = 0;
    if (t < 0.2f)
    {
      r = 1 + static_cast<int>(t * 20.0f);
      fg.fill_circle(nova_x_, nova_y_, r, kNovaFirst);
    }
    else
    {
      r = 4 + static_cast<int>((t - 0.2f) * 34.0f);
      const uint8_t c = static_cast<uint8_t>(kNovaFirst + std::min(3, static_cast<int>(t * 4.0f)));
      fg.circle(nova_x_, nova_y_, r, c);
      fg.circle(nova_x_, nova_y_, r - 1, c);
      fg.fill_circle(nova_x_, nova_y_, std::max(1, 3 - static_cast<int>(t * 3.0f)), kNovaFirst);
    }
    add({nova_x_ - r - 1, nova_y_ - r - 1, 2 * r + 3, 2 * r + 3});
  }
}

void Space::step(sim::Context& ctx, uint32_t dt_ms)
{
  const uint32_t ms = dt_ms > 100 ? 100 : dt_ms;
  ms_ += ms;
  sim::Surface& s = ctx.surface;
  gfx::Canvas fg(s.fg());

  // Clear what moved last step; the stars there are put back below.
  for (int i = 0; i < drawn_count_; ++i)
  {
    fg.fill_rect(drawn_[i], 0);
    s.invalidate(drawn_[i]);
  }

  hyperspace(ctx, ms);  // may move to a new view
  planet_killer(ctx, ms);
  drift_planets(ctx, static_cast<float>(ms) / 1000.0f);

  // Stars: faster under warp and in hyperspace. At jump speed each star
  // streaks over a few steps' travel, so successive frames overlap: most of
  // a streak's pixels stay the same and only its ends change (and can tear).
  const float mult = static_cast<float>(warp_ ? kWarp : 1) * hyper_mult_;
  std::array<int32_t, 3> move{};
  std::array<int, 3> streak{};
  for (int d = 0; d < 3; ++d)
  {
    move[d] = static_cast<int32_t>(static_cast<float>(kSpeed[d] * kOne) * mult *
                                   static_cast<float>(ms) / 1000.0f);
    streak[d] = hyper_mult_ > 1.5f
                    ? std::min(kMaxStreak, kStreakOverlap * static_cast<int>(move[d] / kOne))
                    : 0;
  }
  for (auto& star : stars_)
  {
    const int32_t nx = star.x - move[star.depth];
    if (nx / kOne == star.x / kOne && streak[star.depth] == streak_[star.depth])
    {
      star.x = nx;  // still on the same pixel: nothing to redraw
      continue;
    }
    draw_star(star, ctx, true, streak_.data());
    star.x = nx;
    if (star.x < 0)
      place(star, ctx, false);
    draw_star(star, ctx, false, streak.data());
  }
  for (int i = 0; i < drawn_count_; ++i)
    for (const auto& star : stars_)
      if (drawn_[i].intersects(star_rect(star, streak.data())))
        draw_star(star, ctx, false, streak.data());
  streak_ = streak;
  drawn_count_ = 0;

  update(ctx, static_cast<float>(ms) / 1000.0f);
  redraw(ctx);
}

void Space::tap(sim::Context& ctx, int x, int y)
{
  (void)ctx;
  (void)x;
  (void)y;
  warp_ = !warp_;
}

}  // namespace space
