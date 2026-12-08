#include "countryside.h"

#include <algorithm>
#include <cmath>

#include "gfx/canvas.h"

namespace countryside
{
namespace
{

// Palette: every colour goes through iso::Daylight, which tints it for the
// time of day.
enum : uint8_t
{
  kGrass1 = 1,
  kGrass2,
  kGrass3,
  kFlowerYellow,
  kFlowerWhite,
  kWheat1,
  kWheat2,
  kCropGreen,
  kSoil,
  kPlough1,
  kPlough2,
  kWater1,
  kWater2,
  kRipple,
  kBank1,
  kBank2,
  kTrack1,
  kTrack2,
  kYard1,
  kYard2,
  kSideSoil,
  kSideDark,
  kShadow,
  kTrunk,
  kLeafDark,
  kLeafMid,
  kLeafLight,
  kWallLeft,
  kWallRight,
  kRoofNear,
  kRoofFar,
  kWindow,  // glows at night
  kDoor,
  kChimney,
  kBarnLeft,
  kBarnRight,
  kBarnRoofNear,
  kBarnRoofFar,
  kBarnDoor,
  kTractorTop,
  kTractorLeft,
  kTractorRight,
  kGlass,
  kTyre,
  kTyreSide,
  kWoolTop,
  kWoolLeft,
  kWoolRight,
  kFace,
  kColours,
};

constexpr uint8_t kRgb[kColours][3] = {
    {0, 0, 0},       {92, 168, 64},   {110, 184, 74},  {70, 140, 52},   {244, 222, 80},
    {244, 244, 236}, {228, 192, 84},  {190, 150, 56},  {62, 162, 62},   {122, 88, 52},
    {136, 96, 60},   {102, 70, 42},   {52, 120, 192},  {66, 140, 212},  {160, 206, 244},
    {198, 172, 122}, {172, 148, 102}, {178, 148, 102}, {152, 126, 86},  {170, 162, 148},
    {148, 142, 130}, {124, 92, 60},   {98, 72, 46},    {64, 128, 48},   {98, 66, 40},
    {34, 112, 42},   {52, 142, 54},   {104, 188, 76},  {214, 200, 170}, {238, 226, 198},
    {180, 72, 52},   {150, 60, 44},   {64, 84, 104},   {110, 70, 44},   {150, 100, 80},
    {170, 52, 40},   {198, 68, 52},   {112, 112, 118}, {90, 90, 96},    {90, 40, 30},
    {70, 162, 66},   {42, 124, 46},   {56, 144, 56},   {40, 56, 72},    {36, 36, 40},
    {60, 60, 64},    {244, 244, 236}, {206, 206, 198}, {226, 226, 218}, {52, 46, 42},
};

// Props.
enum : uint8_t
{
  kTree,
  kHouse,
  kBarn,
};

// The farm's buildings: footprint (from the anchor, its front corner, back
// by su, sv), wall height and roof.
constexpr float kHouseSu = 1.6f, kHouseSv = 1.2f, kHouseWall = 1.6f;
constexpr float kBarnSu = 1.4f, kBarnSv = 1.8f, kBarnWall = 2.0f;

constexpr float kTractorSpeed = 0.3f;  // tiles per second
constexpr float kSheepSpeed = 0.2f;
constexpr int kWorkFrom = 7 * 60;  // the tractor works by day
constexpr int kWorkTo = 19 * 60;

uint32_t mix(uint32_t a, uint32_t b)
{
  uint32_t h = a * 0x9E3779B1u ^ b * 0x85EBCA77u;
  h ^= h >> 15;
  h *= 0x2C1B3C6Du;
  return h ^ (h >> 13);
}

float frac(float x)
{
  return x - std::floor(x);
}

float frand(sim::Rng& rng, float lo, float hi)
{
  return lo + (hi - lo) * static_cast<float>(rng.below(10000)) / 10000.0f;
}

}  // namespace

// --- The land -------------------------------------------------------------------

void Countryside::make_land(sim::Rng& rng)
{
  map_.reset(kMapSize, kGrass, 1);
  blocked_ = {};
  auto block = [&](int col, int row)
  {
    if (map_.inside(col, row))
      blocked_[(row * kMapSize + col) >> 5] |= 1u << ((row * kMapSize + col) & 31);
  };

  // The screen shows a band along the map's diagonal (u - v within about
  // +-7 in portrait, +-10 in landscape), so everything is laid out along it.
  //
  // A river crossing the upper part, in a bed a step below, with banks;
  // meadow beyond it.
  river_ = static_cast<float>(frand(rng, 0, 6.28f));
  for (int row = 0; row < kMapSize; ++row)
  {
    const int c = river_col(row);
    for (int col = 0; col < c - 2; ++col)
      map_.set(col, row, kMeadow, 1);
    map_.set(c - 2, row, kBank, 1);
    map_.set(c - 1, row, kWater, 0);
    map_.set(c, row, kWater, 0);
    map_.set(c + 1, row, kBank, 1);
  }

  // A low hill, meadow, to the right.
  for (int row = 3; row < 14; ++row)
    for (int col = 15; col < 25; ++col)
    {
      const float d = std::hypot(static_cast<float>(col) - 20.0f, static_cast<float>(row) - 8.0f);
      if (d < 2.4f)
        map_.set(col, row, kMeadow, 2);
      else if (d < 3.6f)
        map_.set(col, row, kMeadow, 1);
    }

  // Three fields, below.
  constexpr uint8_t kCrops[] = {kWheat, kCrop, kPlough};
  const int first = rng.below(3);
  fields_ = {Field{11, 17, 15, 22, kCrops[first]}, Field{19, 16, 24, 20, kCrops[(first + 1) % 3]},
             Field{17, 23, 22, 27, kCrops[(first + 2) % 3]}};
  for (const Field& f : fields_)
    for (int row = f.row0; row <= f.row1; ++row)
      for (int col = f.col0; col <= f.col1; ++col)
        map_.set_kind(col, row, f.kind);

  // The farmyard in the middle, with a house and a barn, and a track out
  // to the right.
  for (int row = 12; row <= 15; ++row)
    for (int col = 14; col <= 17; ++col)
      map_.set_kind(col, row, kYard);
  for (int col = 18; col < kMapSize; ++col)
    map_.set_kind(col, 14, kTrack);
  props_.clear();
  props_.add(14.3f + kHouseSu, 14.3f + kHouseSv, kHouse);  // at the front
  props_.add(16.2f + kBarnSu, 12.1f + kBarnSv, kBarn);    // behind, to the right
  for (int row = 12; row <= 15; ++row)
    for (int col = 14; col <= 17; ++col)
      block(col, row);

  // Trees: some along the river and the fields' edges, some scattered.
  int trees = 0;
  for (int tries = 0; tries < 400 && trees < 40; ++tries)
  {
    const int col = rng.below(kMapSize);
    const int row = rng.below(kMapSize);
    const uint8_t k = map_.kind(col, row);
    if ((k != kGrass && k != kMeadow) || map_.height(col, row) != 1)
      continue;
    const bool blocked =
        (blocked_[(row * kMapSize + col) >> 5] >> ((row * kMapSize + col) & 31)) & 1;
    if (blocked)
      continue;
    // Likelier next to the river or a field.
    bool edge = false;
    for (int d = 0; d < 4; ++d)
    {
      const uint8_t n = map_.kind(col + (d == 0) - (d == 1), row + (d == 2) - (d == 3));
      edge = edge || n == kBank || n == kWheat || n == kCrop || n == kPlough;
    }
    if (!edge && !rng.chance(35))
      continue;
    props_.add(static_cast<float>(col) + frand(rng, 0.35f, 0.65f),
               static_cast<float>(row) + frand(rng, 0.35f, 0.65f), kTree,
               static_cast<uint8_t>(rng.below(3)));
    block(col, row);
    ++trees;
  }
  props_.sort();
}

int Countryside::river_col(int row) const
{
  return static_cast<int>(
      std::lround(8.0f + 1.6f * std::sin(static_cast<float>(row) * 0.3f + river_)));
}

float Countryside::ground(float u, float v) const
{
  return static_cast<float>(
      map_.height(static_cast<int>(std::floor(u)), static_cast<int>(std::floor(v))));
}

bool Countryside::walkable(float u, float v) const
{
  // Grass or meadow at the usual height, nothing on it, and nothing higher
  // in front to hide behind.
  const int col = static_cast<int>(std::floor(u));
  const int row = static_cast<int>(std::floor(v));
  if (!map_.inside(col, row) || col > kMapSize - 2 || row > kMapSize - 2)
    return false;
  const uint8_t k = map_.kind(col, row);
  if ((k != kGrass && k != kMeadow) || map_.height(col, row) != 1)
    return false;
  if (map_.height(col + 1, row) > 1 || map_.height(col, row + 1) > 1 ||
      map_.height(col + 1, row + 1) > 1)
    return false;
  return !((blocked_[(row * kMapSize + col) >> 5] >> ((row * kMapSize + col) & 31)) & 1);
}

uint8_t Countryside::top(int col, int row, int x, int y, float u, float v) const
{
  const uint32_t h = mix(static_cast<uint32_t>(x) + seed_, static_cast<uint32_t>(y));
  switch (map_.kind(col, row))
  {
    case kMeadow:
      if (h % 23 == 0)
        return kFlowerYellow;
      if (h % 31 == 1)
        return kFlowerWhite;
      [[fallthrough]];
    case kGrass:
      return h % 11 == 0 ? kGrass3 : (h % 4 == 0 ? kGrass2 : kGrass1);
    case kWheat:  // rows along u
      return frac(v * 4.0f) < 0.3f || h % 13 == 0 ? kWheat2 : kWheat1;
    case kCrop:
      return frac(v * 3.0f) < 0.5f ? (h % 9 == 0 ? kGrass3 : kCropGreen) : kSoil;
    case kPlough:
      return frac(v * 4.0f) < 0.5f ? kPlough2 : kPlough1;
    case kWater:
      // Ripples: short light dashes, along the flow.
      if ((x + 3 * y + static_cast<int>(seed_ % 7)) % 29 == 0 ||
          (x + 3 * y + static_cast<int>(seed_ % 7)) % 29 == 1)
        return kRipple;
      return h % 5 == 0 ? kWater2 : kWater1;
    case kBank:
      return h % 3 == 0 ? kBank2 : kBank1;
    case kTrack:
      return frac(u * 2.0f + v) < 0.1f || h % 4 == 0 ? kTrack2 : kTrack1;
    case kYard:
      return h % 3 == 0 ? kYard2 : kYard1;
    default:
      return kGrass1;
  }
}

uint8_t Countryside::side(int col, int row, bool left, int x, int y, int depth) const
{
  // Earth, with grass over its top edge where the top is grassy.
  const uint8_t k = map_.kind(col, row);
  if (depth < 2 && (k == kGrass || k == kMeadow))
    return kGrass3;
  const uint32_t h = mix(static_cast<uint32_t>(x), static_cast<uint32_t>(y) + 7);
  return left ? (h % 4 == 0 ? kSideSoil : kSideDark) : (h % 4 == 0 ? kSideDark : kSideSoil);
}

void Countryside::set_colours(sim::Context& ctx)
{
  light_.reset();
  for (int i = 1; i < kColours; ++i)
    light_.set(static_cast<uint8_t>(i), kRgb[i][0], kRgb[i][1], kRgb[i][2]);
  light_.set_glow(kWindow, kRgb[kWindow][0], kRgb[kWindow][1], kRgb[kWindow][2], 255, 214, 110);
  light_.apply(ctx.surface.palette(), minute(), true);
}

// --- Props ----------------------------------------------------------------------

gfx::Rect Countryside::paint(gfx::Canvas& c, const iso::Prop& p)
{
  switch (p.kind)
  {
    case kTree:
    {
      // A trunk and a round crown, lit from the upper left.
      const float z = ground(p.u, p.v);
      gfx::Rect r = iso::box(c, proj_, p.u - 0.06f, p.v - 0.06f, z, 0.12f, 0.12f, 1.2f,
                             {kTrunk, kTrunk, kTrunk});
      const int radius = 6 + p.variant;
      const iso::Point m = proj_.to_screen(p.u, p.v, z + 1.2f + static_cast<float>(radius) / 8.0f);
      c.fill_circle(m.x + 1, m.y + 1, radius, kLeafDark);
      c.fill_circle(m.x, m.y, radius - 1, kLeafMid);
      c.fill_circle(m.x - radius / 3, m.y - radius / 3, radius / 2, kLeafLight);
      for (int k = 0; k < 6; ++k)  // a few dark gaps in the leaves
      {
        const uint32_t h = mix(static_cast<uint32_t>(m.x * 7 + k), static_cast<uint32_t>(m.y));
        c.pixel(m.x + static_cast<int>(h % 9) - 4, m.y + static_cast<int>((h >> 8) % 7) - 3,
                kLeafDark);
      }
      return iso::unite(r, {m.x - radius - 1, m.y - radius - 1, 2 * radius + 4, 2 * radius + 4});
    }
    case kHouse:
    {
      const float u = p.u - kHouseSu;
      const float v = p.v - kHouseSv;
      const float z = ground(u, v);
      gfx::Rect r = iso::box(c, proj_, u, v, z, kHouseSu, kHouseSv, kHouseWall,
                             {kWallRight, kWallLeft, kWallRight});
      // Windows on both walls, a door at the front.
      for (int k = 0; k < 3; ++k)
      {
        const float wu = u + 0.25f + 0.5f * static_cast<float>(k);
        const iso::Point w = proj_.to_screen(wu, v + kHouseSv, z + 0.9f);
        if (k == 1)
          c.fill_rect({w.x - 1, w.y - 1, 3, 9}, kDoor);
        else
          c.fill_rect({w.x - 1, w.y - 2, 3, 4}, kWindow);
      }
      for (int k = 0; k < 2; ++k)
      {
        const iso::Point w =
            proj_.to_screen(u + kHouseSu, v + 0.35f + 0.5f * static_cast<float>(k), z + 0.9f);
        c.fill_rect({w.x - 1, w.y - 2, 3, 4}, kWindow);
      }
      r = iso::unite(r, iso::box(c, proj_, u + 0.25f, v + 0.25f, z + kHouseWall, 0.22f, 0.22f, 1.5f,
                                 {kChimney, kChimney, kChimney}));
      r = iso::unite(r, iso::roof(c, proj_, u, v, z + kHouseWall, kHouseSu, kHouseSv, 1.2f, true,
                                  {kRoofNear, kRoofFar, kWallRight}));
      return r;
    }
    case kBarn:
    {
      const float u = p.u - kBarnSu;
      const float v = p.v - kBarnSv;
      const float z = ground(u, v);
      gfx::Rect r = iso::box(c, proj_, u, v, z, kBarnSu, kBarnSv, kBarnWall,
                             {kBarnRight, kBarnLeft, kBarnRight});
      // Big doors on the end facing the yard.
      const float du = u + kBarnSu;
      const iso::Point door[4] = {
          proj_.to_screen(du, v + 0.5f, z), proj_.to_screen(du, v + 1.3f, z),
          proj_.to_screen(du, v + 1.3f, z + 1.4f), proj_.to_screen(du, v + 0.5f, z + 1.4f)};
      r = iso::unite(r, iso::fill_poly(c, door, 4, kBarnDoor));
      r = iso::unite(r, iso::roof(c, proj_, u, v, z + kBarnWall, kBarnSu, kBarnSv, 1.1f, false,
                                  {kBarnRoofNear, kBarnRoofFar, kBarnLeft}));
      return r;
    }
    default:
      return {};
  }
}

// --- Setup ----------------------------------------------------------------------

bool Countryside::begin(sim::Context& ctx)
{
  sim::Surface& s = ctx.surface;
  proj_.centre_on(s.width(), s.height(), kMapSize / 2.0f, kMapSize / 2.0f);
  seed_ = ctx.rng.next();
  make_land(ctx.rng);
  day_ms_ = 9 * 60 * kMsPerMinute;  // nine in the morning
  set_colours(ctx);

  gfx::Canvas bg(s.bg());
  bg.clear(kGrass1);
  iso::draw_terrain(bg, proj_, map_, *this);
  // The trees' shadows, on the ground below and to the right of them.
  for (int i = 0; i < props_.count(); ++i)
  {
    const iso::Prop& p = props_[i];
    if (p.kind != kTree)
      continue;
    const float z = ground(p.u, p.v);
    const float su = p.u + 0.25f;
    const float sv = p.v - 0.05f;
    const iso::Point sh[4] = {proj_.to_screen(su - 0.35f, sv, z), proj_.to_screen(su, sv - 0.3f, z),
                              proj_.to_screen(su + 0.35f, sv, z),
                              proj_.to_screen(su, sv + 0.3f, z)};
    iso::fill_poly(bg, sh, 4, kShadow);
  }
  props_.draw(bg, *this);

  // The tractor starts on the first field; the sheep in the meadow.
  tractor_field_ = 0;
  const Field& f = fields_[0];
  tractor_ = {static_cast<float>(f.col0) + 0.4f, static_cast<float>(f.row0) + 0.25f, 1,
              static_cast<float>(f.row0) + 0.25f, false};
  int placed = 0;
  for (int tries = 0; tries < 2000 && placed < kSheep; ++tries)
  {
    // On the grass this side of the river, in view.
    const float v = frand(ctx.rng, 6.0f, 15.0f);
    const float u = frand(ctx.rng, static_cast<float>(river_col(static_cast<int>(v)) + 2), 13.0f);
    if (!walkable(u, v))
      continue;
    sheep_[placed] = {u,
                      v,
                      u,
                      v,
                      static_cast<uint16_t>(ctx.rng.range(500, 4000)),
                      ctx.rng.chance(50),
                      ctx.rng.chance(50)};
    ++placed;
  }
  for (int i = placed; i < kSheep; ++i)
    sheep_[i] = sheep_[0];
  drawn_count_ = 0;
  s.invalidate_all();
  return true;
}

int Countryside::sheep() const
{
  return kSheep;
}

bool Countryside::sheep_on_grass() const
{
  for (const Sheep& s : sheep_)
    if (!walkable(s.u, s.v))
      return false;
  return true;
}

// --- Moving -----------------------------------------------------------------------

void Countryside::move_tractor(float dt)
{
  // Up and down the field's rows by day: along u to the end, over to the
  // next row, and back; at the last row, back the other way.
  const int m = minute();
  if (m < kWorkFrom || m >= kWorkTo)
    return;
  const Field& f = fields_[tractor_field_];
  const float u0 = static_cast<float>(f.col0) + 0.4f;
  const float u1 = static_cast<float>(f.col1 + 1) - 0.4f;
  const float v0 = static_cast<float>(f.row0) + 0.25f;
  const float v1 = static_cast<float>(f.row1 + 1) - 0.25f;
  Tractor& t = tractor_;
  const float step = kTractorSpeed * dt;
  if (t.turning)
  {
    const float d = t.lane - t.v;
    if (std::fabs(d) <= step)
    {
      t.v = t.lane;
      t.turning = false;
      t.dir = -t.dir;
    }
    else
    {
      t.v += d > 0 ? step : -step;
    }
    return;
  }
  t.u += static_cast<float>(t.dir) * step;
  if ((t.dir > 0 && t.u >= u1) || (t.dir < 0 && t.u <= u0))
  {
    t.u = std::clamp(t.u, u0, u1);
    float next = t.lane + 0.5f;
    if (next > v1)
      next = v0;  // done: start again from the top
    t.lane = next;
    t.turning = true;
  }
}

void Countryside::move_sheep(sim::Context& ctx, float dt)
{
  for (Sheep& s : sheep_)
  {
    if (s.graze_ms > 0)
    {
      s.graze_ms = static_cast<uint16_t>(
          std::max(0, static_cast<int>(s.graze_ms) - static_cast<int>(dt * 1000.0f)));
      if (s.graze_ms == 0)
      {
        // Somewhere near to graze next.
        for (int tries = 0; tries < 12; ++tries)
        {
          const float u = s.u + frand(ctx.rng, -2.0f, 2.0f);
          const float v = s.v + frand(ctx.rng, -2.0f, 2.0f);
          if (walkable(u, v))
          {
            s.tu = u;
            s.tv = v;
            break;
          }
        }
      }
      continue;
    }
    const float du = s.tu - s.u;
    const float dv = s.tv - s.v;
    const float d = std::hypot(du, dv);
    if (d < 0.05f)
    {
      s.graze_ms = static_cast<uint16_t>(ctx.rng.range(2000, 8000));
      continue;
    }
    // One axis at a time, so it faces the way it walks.
    s.along_u = std::fabs(du) > std::fabs(dv);
    const float step = std::min(d, kSheepSpeed * dt);
    float nu = s.u;
    float nv = s.v;
    if (s.along_u)
    {
      nu += du > 0 ? step : -step;
      s.back = du < 0;
    }
    else
    {
      nv += dv > 0 ? step : -step;
      s.back = dv < 0;
    }
    if (walkable(nu, nv))
    {
      s.u = nu;
      s.v = nv;
    }
    else
    {
      s.tu = s.u;  // something in the way: stop and graze
      s.tv = s.v;
    }
  }
}

// --- Drawing ----------------------------------------------------------------------

gfx::Rect Countryside::draw_tractor(gfx::Canvas& c)
{
  // Boxes: a bonnet, a cab with windows at the back, big rear wheels and
  // small front ones; facing along u.
  const Tractor& t = tractor_;
  const float z = ground(t.u, t.v);
  const float len = 0.7f;
  const float wid = 0.34f;
  const float back = t.dir > 0 ? t.u - len / 2 : t.u + len / 2;  // the rear's u
  const float d = static_cast<float>(t.dir);
  auto span = [&](float a0, float a1, float* u, float* su)
  {
    // From a0 to a1 along the tractor (from the rear), as u and size.
    const float x0 = back + d * a0;
    const float x1 = back + d * a1;
    *u = std::min(x0, x1);
    *su = std::fabs(x1 - x0);
  };
  const iso::BoxColours body{kTractorTop, kTractorLeft, kTractorRight};
  const iso::BoxColours tyre{kTyre, kTyreSide, kTyre};
  const float v0 = t.v - wid / 2;
  float u, su;
  gfx::Rect r;
  // The far wheels, then the body and cab, then the near wheels.
  span(0.02f, 0.26f, &u, &su);
  r = iso::unite(r, iso::box(c, proj_, u, v0 - 0.06f, z, su, 0.06f, 0.55f, tyre));
  span(0.52f, 0.66f, &u, &su);
  r = iso::unite(r, iso::box(c, proj_, u, v0 - 0.05f, z, su, 0.05f, 0.35f, tyre));
  span(0.0f, len, &u, &su);
  r = iso::unite(r, iso::box(c, proj_, u, v0, z + 0.15f, su, wid, 0.45f, body));
  span(0.0f, 0.3f, &u, &su);
  r = iso::unite(r, iso::box(c, proj_, u, v0 + 0.02f, z + 0.6f, su, wid - 0.04f, 0.6f,
                             {kTractorTop, kGlass, kGlass}));
  r = iso::unite(r, iso::box(c, proj_, u - 0.02f, v0, z + 1.2f, su + 0.04f, wid, 0.08f, body));
  span(0.02f, 0.26f, &u, &su);
  r = iso::unite(r, iso::box(c, proj_, u, v0 + wid, z, su, 0.06f, 0.55f, tyre));
  span(0.52f, 0.66f, &u, &su);
  r = iso::unite(r, iso::box(c, proj_, u, v0 + wid, z, su, 0.05f, 0.35f, tyre));
  return r;
}

gfx::Rect Countryside::draw_sheep(gfx::Canvas& c, const Sheep& s)
{
  // A woolly body on dark legs, a dark face forward.
  const float z = ground(s.u, s.v);
  const float len = 0.34f;
  const float wid = 0.2f;
  const iso::BoxColours wool{kWoolTop, kWoolLeft, kWoolRight};
  const iso::BoxColours face{kFace, kFace, kFace};
  gfx::Rect r;
  const float d = s.back ? -1.0f : 1.0f;
  if (s.along_u)
  {
    r = iso::box(c, proj_, s.u - len / 2, s.v - wid / 2, z, len, wid, 0.2f, face);  // legs
    r = iso::unite(
        r, iso::box(c, proj_, s.u - len / 2, s.v - wid / 2, z + 0.15f, len, wid, 0.35f, wool));
    const float hu = s.u + d * (len / 2 + 0.04f) - 0.05f;
    r = iso::unite(r, iso::box(c, proj_, hu, s.v - 0.05f, z + 0.3f, 0.1f, 0.1f, 0.25f, face));
  }
  else
  {
    r = iso::box(c, proj_, s.u - wid / 2, s.v - len / 2, z, wid, len, 0.2f, face);
    r = iso::unite(
        r, iso::box(c, proj_, s.u - wid / 2, s.v - len / 2, z + 0.15f, wid, len, 0.35f, wool));
    const float hv = s.v + d * (len / 2 + 0.04f) - 0.05f;
    r = iso::unite(r, iso::box(c, proj_, s.u - 0.05f, hv, z + 0.3f, 0.1f, 0.1f, 0.25f, face));
  }
  return r;
}

void Countryside::add_drawn(sim::Context& ctx, const gfx::Rect& r)
{
  if (r.empty())
    return;
  if (drawn_count_ < kMaxDrawn)
    drawn_[drawn_count_++] = r;
  ctx.surface.invalidate(r);
}

void Countryside::step(sim::Context& ctx, uint32_t dt_ms)
{
  const uint32_t ms = dt_ms > 100 ? 100 : dt_ms;
  const float dt = static_cast<float>(ms) / 1000.0f;
  sim::Surface& s = ctx.surface;
  gfx::Canvas fg(s.fg());
  for (int i = 0; i < drawn_count_; ++i)
  {
    fg.fill_rect(drawn_[i], 0);
    s.invalidate(drawn_[i]);
  }
  drawn_count_ = 0;

  day_ms_ = (day_ms_ + ms) % (1440 * kMsPerMinute);
  if (light_.apply(s.palette(), minute()))
    s.invalidate_all();

  move_tractor(dt);
  move_sheep(ctx, dt);

  // Movers back to front, each with the props in front of it drawn again
  // over it.
  struct Mover
  {
    float depth;
    int sheep;  // -1: the tractor
  };
  std::array<Mover, kSheep + 1> movers{};
  movers[0] = {tractor_.u + tractor_.v + 0.4f, -1};
  for (int i = 0; i < kSheep; ++i)
    movers[i + 1] = {sheep_[i].u + sheep_[i].v + 0.2f, i};
  std::sort(movers.begin(), movers.end(),
            [](const Mover& a, const Mover& b) { return a.depth < b.depth; });
  for (const Mover& m : movers)
  {
    const gfx::Rect r = m.sheep < 0 ? draw_tractor(fg) : draw_sheep(fg, sheep_[m.sheep]);
    add_drawn(ctx, r);
    gfx::Rect over[8];
    const int n = props_.cover(fg, *this, m.depth, r, over, 8);
    for (int k = 0; k < n; ++k)
      add_drawn(ctx, over[k]);
  }
}

void Countryside::tap(sim::Context& ctx, int x, int y)
{
  // The sheep come to grass that is tapped.
  float u, v;
  proj_.to_world(static_cast<float>(x), static_cast<float>(y + iso::Projection::kStep), &u, &v);
  if (!walkable(u, v))
    return;
  for (Sheep& s : sheep_)
  {
    for (int tries = 0; tries < 8; ++tries)
    {
      const float tu = u + frand(ctx.rng, -0.8f, 0.8f);
      const float tv = v + frand(ctx.rng, -0.8f, 0.8f);
      if (walkable(tu, tv))
      {
        s.tu = tu;
        s.tv = tv;
        s.graze_ms = 0;
        break;
      }
    }
  }
}

}  // namespace countryside
