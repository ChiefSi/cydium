// Level generator. A level is a stack of floors from the hatch at the top to
// the goal on the last floor. Each floor's way down (its "link") and any wall
// or gap on it is a challenge with a known solution, recorded as plan steps,
// so every level is built around a way to win it. The game checks each new
// level by playing it out with the autopilot before showing it.

#include <algorithm>

#include "level.h"
#include "sim/rng.h"

namespace dwarves
{
namespace
{

constexpr int kFirstFloor = 40;   // surface row of the top floor
constexpr int kHatchBottom = 22;  // dwarves appear here and drop to the floor
constexpr int kSafeMin = 42;      // floor-to-floor spacing dwarves survive
constexpr int kSafeMax = 50;
constexpr int kDeepMin = 64;  // spacing that needs a ladder
constexpr int kDeepMax = 76;
constexpr int kMaxFloors = 5;
constexpr int kLipHeight = 8;  // wall at the edge of an abyss; turns dwarves
constexpr int kLipWidth = 4;
constexpr int kBottomMargin = 16;  // last floor surface at least this far up

// Per Amount (none, few, normal, many): weights of the obstacle kinds, the
// chance (%) that a floor gets obstacles and that it gets a second, and the
// chances of a lavafall and of lava in the goal floor's gap.
constexpr int kBuildWeight[] = {0, 2, 4, 6};  // a boulder or stalagmite to build over
constexpr int kBashWeight[] = {0, 1, 3, 5};   // a column to bash through
constexpr int kPitWeight[] = {0, 1, 3, 8};    // a lava pit to bridge
constexpr int kObstacleChance[] = {0, 35, 60, 90};
constexpr int kSecondChance[] = {0, 0, 60, 90};
constexpr int kLavafallChance[] = {0, 20, 45, 90};
constexpr int kGapLavaChance[] = {0, 25, 50, 100};

int amount(Amount a)
{
  return static_cast<int>(a);
}

enum class Link : uint8_t
{
  kOpen,     // an open end; a safe drop to the next floor
  kDig,      // closed floor; dig through it
  kLadder,   // an open end; a drop that kills without a ladder
  kWallDig,  // an open end over the abyss, or a lavafall: wall it off, then dig
  kLast,     // the goal floor
};

struct Floor
{
  int y;       // surface row; dwarves' feet are on y - 1
  int t;       // thickness
  int lo, hi;  // solid columns [lo, hi)
  bool lip_lo, lip_hi;
  Link link;
  int entry;  // where dwarves land
};

uint32_t hash(int x, int y)
{
  uint32_t h = static_cast<uint32_t>(x) * 0x8DA6B343u ^ static_cast<uint32_t>(y) * 0xD8163841u;
  h ^= h >> 13;
  h *= 0x85EBCA6Bu;
  return h ^ (h >> 16);
}

class Painter
{
 public:
  explicit Painter(Terrain& t) : t_(t) {}

  // Fills [x0, x1) x [y0, y1); `top` is the surface row the dirt shading
  // counts from.
  void dirt(int x0, int x1, int y0, int y1, int top)
  {
    for (int y = std::max(y0, 0); y < std::min(y1, t_.height()); ++y)
      for (int x = std::max(x0, 0); x < std::min(x1, t_.width()); ++x)
      {
        const int shade = std::min(4, (y - top) / 3);
        t_.pixel(x, y) = static_cast<uint8_t>(pal::kDirtFirst + shade * 8 + (hash(x, y) & 7));
      }
  }

  // Fills [x0, x1) x [y0, y1) with granite: rock mottled in 2 x 2 blocks of
  // two slate tones (coarser than the dirt's per-pixel grain), with single
  // dark and pale flecks, darker with depth below `top`.
  void granite(int x0, int x1, int y0, int y1, int top)
  {
    for (int y = std::max(y0, 0); y < std::min(y1, t_.height()); ++y)
      for (int x = std::max(x0, 0); x < std::min(x1, t_.width()); ++x)
      {
        const int block = static_cast<int>(hash((x >> 1) * 3 + 7, (y >> 1) * 5 + 11) & 1);
        // Flecks: dark 2 in 32 pixels, pale 3 in 32.
        const uint32_t fleck = hash(x + 101, y + 37) & 31;
        const int kind = fleck < 2 ? 2 : fleck < 5 ? 3 : block;
        const int shade = std::clamp((y - top) / 3, 0, 3);
        t_.pixel(x, y) = static_cast<uint8_t>(pal::kGraniteFirst + shade * 4 + kind);
      }
  }

  // A floor slab with a slightly ragged underside, of dirt or granite.
  void slab(int x0, int x1, int y, int t, sim::Rng& rng, bool rock = false)
  {
    int extra = 0;
    for (int x = x0; x < x1; ++x)
    {
      extra = std::clamp(extra + rng.range(-1, 1), 0, 3);
      if (rock)
        granite(x, x + 1, y, y + t + extra, y);
      else
        dirt(x, x + 1, y, y + t + extra, y);
    }
  }

 private:
  Terrain& t_;
};

struct Builder
{
  Terrain& terrain;
  Painter paint;
  sim::Rng rng;
  Level& level;
  int w;
  int h;
  int prev_y = -1;  // surface row of the floor above, -1 for the top floor
  Options opt = {};

  bool add(const PlanStep& s)
  {
    if (level.step_count >= Level::kMaxSteps)
      return false;
    level.steps[level.step_count++] = s;
    return true;
  }

  // Top row of the space over column x on a floor with surface row fy: just
  // under the floor above's slab. -1 if open sky lies between (a gap in the
  // floor above); 0 on the top floor.
  int ceiling(int x, int fy) const
  {
    for (int y = fy - 1; y >= 0; --y)
      if (terrain.solid(x, y))
        return y > prev_y ? y + 1 : -1;
    return prev_y < 0 ? 0 : -1;
  }

  // Fills [x0, x1) x [y0, y1) with lava and remembers the area.
  void lava(int x0, int x1, int y0, int y1)
  {
    for (int y = std::max(y0, 0); y < std::min(y1, h); ++y)
      for (int x = std::max(x0, 0); x < std::min(x1, w); ++x)
        terrain.pixel(x, y) = lava_index(x, y);
    if (level.lava_count < Level::kMaxLava)
      level.lava[level.lava_count++] = {x0, y0, x1 - x0, y1 - y0};
  }

  // A stalagmite on the floor with surface row fy: a jagged spike, tallest
  // near the middle. Its sides are at least kMinSide high, so dwarves can't
  // step onto it; over the top it is gentle enough to walk across.
  static constexpr int kMinSide = 7;
  void stalagmite(int x0, int width, int peak, int fy)
  {
    const int mid = x0 + width / 2 + rng.range(-1, 1);
    const int half = std::max(1, width / 2);
    for (int x = x0; x < x0 + width; ++x)
    {
      const int fall = (peak - kMinSide) * std::abs(x - mid) / half;
      const int top = fy - std::clamp(peak - fall + rng.range(-1, 1), kMinSide, peak + 1);
      paint.dirt(x, x + 1, top, fy, top);
    }
  }

  // A granite boulder on the floor with surface row fy: rounded, its sides at
  // least kMinSide high like a stalagmite's.
  void boulder(int x0, int width, int peak, int fy)
  {
    const int mid = x0 + width / 2;
    const int half = std::max(1, (width + 1) / 2);
    for (int x = x0; x < x0 + width; ++x)
    {
      const int d = std::abs(x - mid);
      const int fall = (peak - kMinSide) * d * d / (half * half);
      const int top = fy - std::clamp(peak - fall + rng.range(0, 1), kMinSide, peak + 1);
      paint.granite(x, x + 1, top, fy, fy - peak);
    }
  }

  // A jagged granite outcrop on [x0, x0 + width), at least min_h high.
  void outcrop(int x0, int width, int min_h, int fy)
  {
    for (int x = x0; x < x0 + width; ++x)
    {
      const int top = fy - min_h - rng.range(0, 2);
      paint.granite(x, x + 1, top, fy, fy - min_h - 2);
    }
  }

  // A column from the floor with surface row fy up to the floor above, as
  // if a stalagmite and a stalactite had grown together: ragged, narrowest
  // in the middle, flaring out at both ends. Fills *near and *far with its
  // first and last columns on the floor, as seen walking in `dir`. False if
  // the floor above isn't over all of it.
  bool column(int cx, int fy, int dir, int* near, int* far)
  {
    constexpr int kFlare = 5;
    const int core = rng.range(3, 4);  // half width at the narrowest
    const int reach = core + kFlare + 1;
    int top = fy;
    for (int x = cx - reach; x <= cx + reach; ++x)
    {
      const int c = ceiling(x, fy);
      if (c < 0)
        return false;
      top = std::min(top, c);
    }
    int jag = 0;
    int lo = cx;
    int hi = cx;
    for (int y = top; y < fy; ++y)
    {
      jag = std::clamp(jag + rng.range(-1, 1), -1, 1);
      const int from_end = std::min(y - top, fy - 1 - y);
      const int half = core + std::max(0, kFlare - from_end) + jag;
      paint.dirt(cx - half, cx + half + 1, y, y + 1, top);
      if (y == fy - 1)
        lo = cx - half, hi = cx + half;
    }
    *near = dir > 0 ? lo : hi;
    *far = dir > 0 ? hi : lo;
    return true;
  }

  // Whether column x of the floor with surface row fy is where a builder
  // works: from its zone to past what it builds over. A bump there would stop
  // the staircase at its first steps.
  bool builds_over(int x, int fy) const
  {
    for (int i = 0; i < level.step_count; ++i)
    {
      const PlanStep& s = level.steps[i];
      if (s.skill != Skill::kBuilder || s.y != fy - 1)
        continue;
      if (x >= std::min<int>(s.x0, s.success.x) - 4 &&
          x <= std::max<int>(s.x1, s.success.right()) + 4)
        return true;
    }
    return false;
  }

  // Roughens the floor surface on row fy: a gentle relief of 0-2 px, like the
  // undersides, on dirt and granite; flat around [keep_lo, keep_hi] (the door), where
  // builders work, and at lava, so pits keep clean edges.
  void roughen(int fy, int keep_lo, int keep_hi)
  {
    int bump = 0;
    for (int x = 0; x < w; ++x)
    {
      bump = std::clamp(bump + rng.range(-1, 1), 0, 2);
      if (bump == 0 || (x >= keep_lo && x <= keep_hi) || builds_over(x, fy))
        continue;
      const Material m = terrain.at(x, fy);
      if ((m != Material::kDirt && m != Material::kGranite) || terrain.solid(x, fy - 1))
        continue;
      bool lava_near = false;
      for (int dx = -2; dx <= 2; ++dx)
        lava_near = lava_near || terrain.lava(x + dx, fy);
      if (lava_near)
        continue;
      if (m == Material::kGranite)  // in the floor's own material
        paint.granite(x, x + 1, fy - bump, fy, fy - bump);
      else
        paint.dirt(x, x + 1, fy - bump, fy, fy - bump);
    }
  }

  // Stalactites under the floor with surface row fy, only where they leave
  // headroom below for a dwarf on top of a builder's staircase, and away
  // from the slab's ends, lava and where dwarves dig through.
  void stalactites(int fy)
  {
    constexpr int kHeadroom = 26;  // a dwarf (10) on 12 bricks, and a margin
    for (int x = rng.range(4, 16); x < w - 4; x += rng.range(8, 26))
    {
      int u = fy;  // first air row under the slab
      while (u < h && terrain.solid(x, u))
        ++u;
      if (u == fy || u >= h || terrain.at(x, u - 1) != Material::kDirt)
        continue;
      bool ok = true;
      for (int dx = -4; dx <= 4 && ok; ++dx)
        ok = terrain.at(x + dx, fy) == Material::kDirt && !terrain.lava(x + dx, u) &&
             !terrain.lava(x + dx, u + 1);
      for (int i = 0; i < level.step_count && ok; ++i)
      {
        const PlanStep& s = level.steps[i];
        ok = s.skill != Skill::kDigger || std::abs(x - (s.x0 + s.x1) / 2) > 16;
      }
      int room = 0;
      while (u + room < h && terrain.at(x, u + room) == Material::kAir)
        ++room;
      const int len = std::min(rng.range(4, 12), room - kHeadroom);
      if (!ok || len < 3)
        continue;
      const int base = rng.range(1, 2);  // half width at the root
      for (int k = 0; k < len; ++k)
      {
        const int half = (len - k) * base / len;
        for (int dx = -half; dx <= half; ++dx)
          if (terrain.at(x + dx, u + k) == Material::kAir)
            paint.dirt(x + dx, x + dx + 1, u + k, u + k + 1, u - 12);
      }
    }
  }

  // An obstacle on floor f between x = entry and x = target, with the step
  // that gets past it: a wall to build over, a wall up to the floor above to
  // bash through, or (if `lava_ok`) a lava pit to bridge. Lava only where
  // dwarves past it never come back: they would meet the bridge's high end
  // and walk into the pit. At least `lead` px from entry, for dwarves to come
  // up to it. Returns the step index, or -1 if there is no room.
  int wall(const Floor& f, int target, int after, bool lava_ok, int lead = 44)
  {
    const int dist = std::abs(target - f.entry);
    if (dist < lead + 44)
      return -1;
    const int dir = target > f.entry ? 1 : -1;
    const int build_w = kBuildWeight[amount(opt.walls)];
    const int bash_w = kBashWeight[amount(opt.walls)];
    const int pit_w = lava_ok ? kPitWeight[amount(opt.lava)] : 0;
    if (build_w + bash_w + pit_w == 0)
      return -1;
    const int roll = rng.below(build_w + bash_w + pit_w);
    const bool pit = roll >= build_w + bash_w;
    const bool bash = !pit && roll >= build_w;
    const int face = f.entry + dir * rng.range(lead, dist - 40);  // first column
    PlanStep s{};
    s.dir = static_cast<int8_t>(dir);
    s.after = static_cast<int8_t>(after);
    s.y = static_cast<int16_t>(f.y - 1);

    if (pit)  // a lava pit in the floor: build across it
    {
      const int width = rng.range(8, 12);
      const int x0 = dir > 0 ? face : face - width + 1;
      lava(x0, x0 + width, f.y, f.y + 5);
      const int edge = face - dir;  // last solid column
      const int far = dir > 0 ? x0 + width : x0 - 1;
      s.skill = Skill::kBuilder;
      s.critical = true;
      s.x0 = static_cast<int16_t>(std::min(edge - dir * 2, edge - dir * 9));
      s.x1 = static_cast<int16_t>(std::max(edge - dir * 2, edge - dir * 9));
      s.success = {dir > 0 ? far + 2 : far - 32, f.y - 16, 31, 16};
      ++level.challenges;
      return add(s) ? level.step_count - 1 : -2;
    }

    int near = 0;
    int far = 0;
    if (bash && column(face + dir * 9, f.y, dir, &near, &far))
    {
      // A column up to the floor above: bash through it.
      s.skill = Skill::kBasher;
      s.x0 = static_cast<int16_t>(std::min(near - dir * 30, near - dir * 2));
      s.x1 = static_cast<int16_t>(std::max(near - dir * 30, near - dir * 2));
      s.success = {dir > 0 ? far + 3 : far - 33, f.y - 16, 31, 16};
      ++level.challenges;
      return add(s) ? level.step_count - 1 : -2;
    }

    // Something to build over: a granite boulder, or a stalagmite.
    const int width = rng.range(6, 10);
    far = face + dir * (width - 1);
    const int x0 = std::min(face, far);
    const int sx = dir > 0 ? far + 3 : far - 3 - 30;
    int height = rng.range(7, 11);
    if (rng.chance(50))
    {
      height = rng.range(8, 10);
      boulder(x0, width, height, f.y);
      ++height;  // its uneven top
    }
    else
    {
      // Peaks within what a staircase clears, as for the boulders.
      height = rng.range(8, 10);
      stalagmite(x0, width, height, f.y);
      ++height;  // its jagged peak
    }

    const int dmin = 2 * height - 5;
    const int dmax = 22;
    s.skill = Skill::kBuilder;
    s.x0 = static_cast<int16_t>(std::min(face - dir * dmin, face - dir * dmax));
    s.x1 = static_cast<int16_t>(std::max(face - dir * dmin, face - dir * dmax));
    s.success = {sx, f.y - height - 3, 31, height + 3};
    ++level.challenges;
    return add(s) ? level.step_count - 1 : -2;
  }

  // Up to two obstacles in a row on floor f between entry and target, each
  // after the one before. Lava (if `lava_ok`) only as the last: dwarves
  // turned back by a later one would walk into the pit. Returns the last
  // step, -1 if none, or -2 if the plan is full.
  int obstacles(const Floor& f, int target, bool lava_ok)
  {
    const int most = std::max(amount(opt.walls), lava_ok ? amount(opt.lava) : 0);
    if (!rng.chance(kObstacleChance[most]))
      return -1;
    const int dir = target > f.entry ? 1 : -1;
    const int dist = std::abs(target - f.entry);
    // Two if there is room: the first in the near part of the floor, the
    // next a shorter walk on (dwarves arrive at it already walking).
    const int count = dist >= 150 && rng.chance(kSecondChance[most]) ? 2 : 1;
    Floor g = f;
    int last = -1;
    for (int n = 0; n < count; ++n)
    {
      const int to = n + 1 < count ? f.entry + dir * (dist - 70) : target;
      const int st = wall(g, to, last, lava_ok && n == count - 1, n == 0 ? 44 : 30);
      if (st < -1)
        return -2;
      if (st < 0)
        break;
      last = st;
      const gfx::Rect& past = level.steps[st].success;  // dwarves through it
      g.entry = dir > 0 ? past.x + 8 : past.right() - 8;
    }
    return last;
  }

  int dig(const Floor& f, int c, int next_y, int after)
  {
    PlanStep s{};
    s.skill = Skill::kDigger;
    s.after = static_cast<int8_t>(after);
    s.y = static_cast<int16_t>(f.y - 1);
    s.x0 = static_cast<int16_t>(c - 6);
    s.x1 = static_cast<int16_t>(c + 6);
    s.success = {c - 8, f.y + f.t + 5, 17, std::max(1, next_y - (f.y + f.t + 5))};
    ++level.challenges;
    return add(s) ? level.step_count - 1 : -2;
  }
};

int pick(sim::Rng& rng, const int* weights, int n)
{
  int total = 0;
  for (int i = 0; i < n; ++i)
    total += weights[i];
  if (total == 0)
    return -1;
  int r = rng.below(total);
  for (int i = 0; i < n; ++i)
    if ((r -= weights[i]) < 0)
      return i;
  return n - 1;
}

}  // namespace

bool generate(uint32_t seed, Terrain& terrain, const gfx::Rect& avoid, Level* out,
              const Options& options)
{
  Level& level = *out;
  level = Level{};
  level.seed = seed;
  terrain.clear();
  Builder b{terrain, Painter(terrain), sim::Rng(seed * 2654435761u + 1),
            level,   terrain.width(),  terrain.height()};
  b.opt = options;
  sim::Rng& rng = b.rng;
  const int w = b.w;
  const int h = b.h;

  // The hatch, near one side, facing the middle.
  const int side = rng.chance(50) ? -1 : 1;
  level.hatch_x = side < 0 ? rng.range(24, w / 3) : rng.range(w - w / 3, w - 24);
  level.hatch_y = kHatchBottom - kDwarfH;
  if (avoid.intersects({level.hatch_x - 14, 0, 28, kHatchBottom + 2}))
    return false;

  int abyss_lo = 0;  // floors below a block-and-dig stop short of the abyss
  int abyss_hi = w;
  int entry = level.hatch_x;
  int y = kFirstFloor;

  std::array<int, kMaxFloors> surfaces{};
  int floors = 0;
  for (int n = 0;; ++n)
  {
    Floor f{};
    f.y = y;
    surfaces[floors++] = y;
    f.t = rng.range(10, 14);
    f.lo = abyss_lo;
    f.hi = abyss_hi;
    f.lip_lo = abyss_lo > 0;
    f.lip_hi = abyss_hi < w;
    f.entry = entry;
    if (entry < f.lo + 12 || entry > f.hi - 12)
      return false;

    // How this floor leads down.
    const int room = h - kBottomMargin - y;
    f.link = Link::kLast;
    if (n + 1 < kMaxFloors && room >= kSafeMin)
    {
      // More walled-off floors when lavafalls are wanted.
      const int wall_dig = options.lava == Amount::kMany ? 4 : 2;
      const int weights[] = {1, 3, room >= kDeepMin ? 2 : 0, wall_dig};
      f.link = static_cast<Link>(pick(rng, weights, 4));
    }

    // Lips at the edges of an abyss.
    if (f.lip_lo)
      b.outcrop(f.lo, kLipWidth, kLipHeight, f.y);
    if (f.lip_hi)
      b.outcrop(f.hi - kLipWidth, kLipWidth, kLipHeight, f.y);

    if (f.link == Link::kLast)
    {
      // Goal floor: solid to the bottom, maybe with a wall or a gap first.
      const int dir = f.hi - entry >= entry - f.lo ? 1 : -1;
      const int r = rng.below(3);
      int beyond = entry;  // the goal goes past this
      if (r == 0)          // a gap over the abyss, or a lava pit: build across it
      {
        const int edge = entry + dir * rng.range(36, 60);  // last solid column
        const int gap = rng.range(8, 12);
        const int g0 = dir > 0 ? edge + 1 : edge - gap;
        if (g0 < f.lo + 20 || g0 + gap > f.hi - 50)
          return false;
        if (rng.chance(kGapLavaChance[amount(options.lava)]))
        {
          b.paint.slab(f.lo, f.hi, f.y, h - f.y, rng);
          b.lava(g0, g0 + gap, f.y, f.y + 6);
        }
        else
        {
          b.paint.slab(f.lo, g0, f.y, h - f.y, rng);
          b.paint.slab(g0 + gap, f.hi, f.y, h - f.y, rng);
        }
        PlanStep s{};
        s.skill = Skill::kBuilder;
        s.dir = static_cast<int8_t>(dir);
        s.after = -1;
        s.critical = true;
        s.y = static_cast<int16_t>(f.y - 1);
        s.x0 = static_cast<int16_t>(std::min(edge - dir * 2, edge - dir * 9));
        s.x1 = static_cast<int16_t>(std::max(edge - dir * 2, edge - dir * 9));
        const int far = dir > 0 ? g0 + gap : g0 - 1;
        s.success = {dir > 0 ? far + 2 : far - 32, f.y - 16, 31, 16};
        if (!b.add(s))
          return false;
        ++level.challenges;
        beyond = far + dir * 24;
      }
      else
      {
        b.paint.slab(f.lo, f.hi, f.y, h - f.y, rng);
        if (r == 1)
        {
          const int goal_room = dir > 0 ? f.hi - 40 : f.lo + 40;
          if (b.obstacles(f, goal_room, true) < -1)
            return false;
          if (level.step_count > 0 && level.steps[level.step_count - 1].y == f.y - 1)
            beyond = level.steps[level.step_count - 1].success.x + (dir > 0 ? 6 : 24);
          else
            beyond = entry + dir * 50;
        }
        else
        {
          beyond = entry + dir * 50;
        }
      }
      const int lo = dir > 0 ? beyond : f.lo + 14;
      const int hi = dir > 0 ? f.hi - 14 : beyond;
      if (hi - lo < 4)
        return false;
      level.goal_x = rng.range(lo, hi);
      level.goal_y = f.y - 1;
      if (avoid.intersects({level.goal_x - 10, f.y - 22, 20, 22}))
        return false;
      break;
    }

    const int spacing =
        f.link == Link::kLadder ? rng.range(kDeepMin, kDeepMax) : rng.range(kSafeMin, kSafeMax);
    const int next_y = y + spacing;

    if (f.link == Link::kDig)
    {
      // Closed floor; a dig zone away from where dwarves land, maybe behind
      // a wall, maybe the only dirt in a granite floor.
      const int lo = f.lo + 18;
      const int hi = f.hi - 18;
      int c = rng.range(lo, hi);
      for (int tries = 0; std::abs(c - entry) < 30 && tries < 8; ++tries)
        c = rng.range(lo, hi);
      if (std::abs(c - entry) < 30)
        return false;
      if (rng.chance(30))
      {
        b.paint.slab(f.lo, f.hi, f.y, f.t, rng, true);
        for (int yy = f.y; yy < f.y + f.t + 4;
             ++yy)  // the dirt patch, through its ragged underside
          for (int xx = c - 12; xx <= c + 12; ++xx)
            if (terrain.solid(xx, yy))
              b.paint.dirt(xx, xx + 1, yy, yy + 1, f.y);
      }
      else
      {
        b.paint.slab(f.lo, f.hi, f.y, f.t, rng);
      }
      const int after = b.obstacles(f, c, false);
      if (after < -1)
        return false;
      if (b.dig(f, c, next_y, after) < 0)
        return false;
      entry = c;
    }
    else
    {
      // An open end on the side away from where dwarves land, not over an
      // abyss already used.
      int dir = f.hi - entry >= entry - f.lo ? 1 : -1;
      if ((dir > 0 && f.lip_hi) || (dir < 0 && f.lip_lo))
        dir = -dir;
      if ((dir > 0 && f.lip_hi) || (dir < 0 && f.lip_lo))
        return false;
      const int margin = f.link == Link::kWallDig ? 70 : 50;
      const int lo = dir > 0 ? std::max(entry + margin, f.lo + 60) : f.lo + 24;
      const int hi = dir > 0 ? f.hi - 24 : std::min(entry - margin, f.hi - 60);
      if (hi < lo)
        return false;
      const int end = rng.range(lo, hi);  // first open column

      // Instead of the open end, sometimes a lavafall from the floor above
      // into a pool, with the floor carrying on beyond it.
      int lava_top[3];
      bool lavafall = f.link == Link::kWallDig && rng.chance(kLavafallChance[amount(options.lava)]);
      for (int i = 0; i < 3 && lavafall; ++i)
        lavafall = (lava_top[i] = b.ceiling(end - 1 + i, f.y)) >= 0;
      if (lavafall)
        b.paint.slab(f.lo, f.hi, f.y, f.t, rng);
      else if (dir > 0)
        b.paint.slab(f.lo, end, f.y, f.t, rng);
      else
        b.paint.slab(end + 1, f.hi, f.y, f.t, rng);

      if (f.link == Link::kWallDig)
      {
        if (lavafall)
        {
          const int top = std::min({lava_top[0], lava_top[1], lava_top[2]});
          for (int i = 0; i < 3; ++i)
            for (int y = lava_top[i]; y < f.y; ++y)
              terrain.pixel(end - 1 + i, y) = lava_index(end - 1 + i, y);
          if (level.lava_count < Level::kMaxLava)
            level.lava[level.lava_count++] = {end - 1, top, 3, f.y - top};
          b.lava(end - 3, end + 4, f.y, f.y + 4);  // the pool
        }
        // A wall short of the edge or the lava turns dwarves back; then dig
        // on the safe side of it.
        const int bx = end - dir * rng.range(12, 16);
        PlanStep s{};
        s.skill = Skill::kWaller;
        s.dir = static_cast<int8_t>(dir);
        s.after = -1;
        s.critical = true;
        s.y = static_cast<int16_t>(f.y - 1);
        s.x0 = static_cast<int16_t>(bx - 3);
        s.x1 = static_cast<int16_t>(bx + 3);
        // Done once a wall stands in front of the zone: a solid pixel on this
        // row, near the top of where it is built.
        s.success = {dir > 0 ? bx - 1 : bx - 7, f.y - 8, 9, 1};
        if (!b.add(s))
          return false;
        const int block_step = level.step_count - 1;
        ++level.challenges;
        const int dlo = dir > 0 ? f.lo + 18 : bx + 18;
        const int dhi = dir > 0 ? bx - 18 : f.hi - 18;
        if (dhi < dlo)
          return false;
        // Away from where dwarves land, as for a dig floor: dwarves arriving
        // over the hole would fall through it, two floors at once.
        int c = rng.range(dlo, dhi);
        for (int tries = 0; std::abs(c - entry) < 30 && tries < 8; ++tries)
          c = rng.range(dlo, dhi);
        if (std::abs(c - entry) < 30)
          return false;
        if (b.dig(f, c, next_y, block_step) < 0)
          return false;
        level.challenges--;  // wall-and-dig counts once
        if (!lavafall)       // below a lavafall the floor carries on: no abyss
        {
          if (dir > 0)
            abyss_hi = end;
          else
            abyss_lo = end + 1;
        }
        entry = c;
      }
      else
      {
        // Before a ladder drop, leave room past the obstacles to hand over
        // the coil (a bridge's far end comes down 20-odd px on).
        const int wall_step = b.obstacles(f, f.link == Link::kLadder ? end - dir * 40 : end, true);
        if (wall_step < -1)
          return false;
        if (f.link == Link::kLadder)
        {
          // The dwarf in front carries the coil to the edge (the only deep
          // drop on this floor), once past any wall, and the ladder it lets
          // down at `end` takes everyone to the next floor.
          PlanStep s{};
          s.skill = Skill::kLadder;
          s.dir = static_cast<int8_t>(dir);
          s.after = static_cast<int8_t>(wall_step);
          s.critical = true;
          s.y = static_cast<int16_t>(f.y - 1);
          s.x0 = static_cast<int16_t>(dir > 0 ? f.lo : end + 4);
          s.x1 = static_cast<int16_t>(dir > 0 ? end - 4 : f.hi - 1);
          if (wall_step >= 0)
          {
            // Only to dwarves past the obstacle: a carrier crossing it would
            // let the ladder down off the far side of a wall or a bridge.
            const gfx::Rect& past = level.steps[wall_step].success;
            if (dir > 0)
              s.x0 = static_cast<int16_t>(std::max<int>(s.x0, past.x));
            else
              s.x1 = static_cast<int16_t>(std::min<int>(s.x1, past.right() - 1));
          }
          s.success = {end - 8, next_y - 6, 17, 6};
          if (!b.add(s))
            return false;
          ++level.challenges;
        }
        entry = end;
      }
    }
    b.prev_y = y;
    y = next_y;
  }

  // Scenery, once the layout is fixed: rough floors (flat at the door) and
  // stalactites.
  for (int i = 0; i < floors; ++i)
  {
    const bool goal_floor = i + 1 == floors;
    b.roughen(surfaces[i], goal_floor ? level.goal_x - 12 : -1,
              goal_floor ? level.goal_x + 12 : -2);
  }
  for (int i = 0; i < floors; ++i)
    b.stalactites(surfaces[i]);

  // Dwarf numbers: the plan loses nobody; leave some slack.
  LevelParams& p = level.params;
  p.total = rng.range(10, 20);
  p.needed = std::max(1, p.total - rng.range(1, 3));
  p.spawn_interval = rng.range(40, 60);
  p.first_spawn = 30;
  p.spawn_x = level.hatch_x;
  p.spawn_y = level.hatch_y + kDwarfH;
  p.spawn_dir = static_cast<int8_t>(-side);
  p.goal = {level.goal_x - 2, level.goal_y - 2, 5, 3};
  p.skills.fill(0);
  for (int i = 0; i < level.step_count; ++i)
    ++p.skills[static_cast<int>(level.steps[i].skill)];
  return level.challenges >= (h > 240 ? 3 : 2);
}

}  // namespace dwarves
