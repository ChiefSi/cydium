#include "world.h"

#include <algorithm>
#include <cstdlib>

namespace walkers
{

void World::start(Terrain& terrain, const LevelParams& params, uint32_t seed)
{
  terrain_ = &terrain;
  params_ = params;
  params_.total = std::min(params_.total, kMaxWalkers);
  params_.needed = std::min(params_.needed, params_.total);
  rng_.seed_with(seed);
  skills_ = params_.skills;
  count_ = saved_ = lost_ = assigned_ = 0;
  effect_count_ = 0;
  ticks_ = 0;
}

void World::spawn()
{
  Walker& w = walkers_[count_++];
  w = {};
  w.x = static_cast<int16_t>(params_.spawn_x);
  w.y = static_cast<int16_t>(params_.spawn_y);
  w.dir = params_.spawn_dir;
  w.state = State::kFalling;
  w.hair = static_cast<uint8_t>(rng_.below(kHairColours));
  w.fall_from = w.y;
  w.fuse = -1;
}

void World::tick()
{
  if (count_ < params_.total && ticks_ >= static_cast<uint32_t>(params_.first_spawn) &&
      (ticks_ - params_.first_spawn) % params_.spawn_interval == 0)
    spawn();
  for (int i = 0; i < count_; ++i)
    if (walkers_[i].active())
      update(walkers_[i]);
  ++ticks_;
}

void World::effect(Effect::Kind kind, int x, int y)
{
  if (effect_count_ < kMaxEffects)
    effects_[effect_count_++] = {kind, static_cast<int16_t>(x), static_cast<int16_t>(y)};
}

int World::take_effects(Effect* out, int max)
{
  const int n = std::min(max, effect_count_);
  std::copy(effects_.begin(), effects_.begin() + n, out);
  effect_count_ = 0;
  return n;
}

void World::finish(Walker& w, State end)
{
  w.state = end;
  w.timer = 0;
  if (end == State::kSaved)
    ++saved_;
  else
    ++lost_;
}

void World::update(Walker& w)
{
  if (w.timer < 255)
    ++w.timer;
  if (!w.doomed() && in_lava(w))
  {
    w.state = State::kBurning;
    w.timer = 0;
    w.fuse = -1;
    w.rope = false;
    effect(Effect::Kind::kBurn, w.x, w.y - kWalkerH / 2);
    return;
  }
  if (w.fuse > 0 && !w.doomed() && --w.fuse == 0)
  {
    explode(w);
    return;
  }
  switch (w.state)
  {
    case State::kFalling:
      fall(w);
      break;
    case State::kWalking:
      walk(w);
      break;
    case State::kDigging:
      dig(w);
      break;
    case State::kBuilding:
      build(w);
      break;
    case State::kUnrolling:
      unroll(w);
      break;
    case State::kClimbing:
      climb(w);
      break;
    case State::kShrugging:
      if (w.timer >= kShrugTicks)
        w.state = State::kWalking, w.timer = 0;
      break;
    case State::kBashing:
      bash(w);
      break;
    case State::kWalling:
      build_wall(w);
      break;
    case State::kBurning:
      if (w.timer >= kBurnTicks)
        finish(w, State::kDead);
      break;
    case State::kSplatting:
      if (w.timer >= kSplatTicks)
        finish(w, State::kDead);
      break;
    case State::kExiting:
      if (w.timer >= kExitTicks)
      {
        finish(w, State::kSaved);
        effect(Effect::Kind::kSaved, w.x, w.y);
      }
      break;
    default:
      break;
  }
}

void World::fall(Walker& w)
{
  for (int i = 0; i < kFallSpeed; ++i)
  {
    if (w.y >= terrain_->height() + kWalkerH)  // out of the bottom
    {
      finish(w, State::kDead);
      effect(Effect::Kind::kLost, w.x, terrain_->height() - 1);
      return;
    }
    if (terrain_->ladder(w.x, w.y + 1))  // grabs a ladder on the way past
    {
      w.state = State::kClimbing;
      w.timer = 0;
      return;
    }
    if (terrain_->solid(w.x, w.y + 1))
    {
      w.timer = 0;
      if (w.y - w.fall_from > kSplatFall)
      {
        w.state = State::kSplatting;
        effect(Effect::Kind::kSplat, w.x, w.y);
      }
      else
      {
        w.state = State::kWalking;
      }
      return;
    }
    ++w.y;
  }
}

void World::walk(Walker& w)
{
  if (params_.goal.contains(w.x, w.y))
  {
    w.state = State::kExiting;
    w.timer = 0;
    return;
  }
  const int nx = w.x + w.dir;
  if (terrain_->solid(nx, w.y))
  {
    for (int s = 1; s <= kStepUp; ++s)
      if (!terrain_->solid(nx, w.y - s))
      {
        w.x = static_cast<int16_t>(nx);
        w.y = static_cast<int16_t>(w.y - s);
        return;
      }
    w.dir = static_cast<int8_t>(-w.dir);  // a wall
    return;
  }
  w.x = static_cast<int16_t>(nx);
  if (terrain_->solid(w.x, w.y + 1))
    return;
  if (terrain_->ladder(w.x, w.y + 1))
  {
    w.state = State::kClimbing;
    w.timer = 0;
    return;
  }
  for (int s = 1; s <= kStepDown; ++s)
    if (terrain_->solid(w.x, w.y + 1 + s))
    {
      w.y = static_cast<int16_t>(w.y + s);
      return;
    }
  if (w.rope)  // a ledge, however low: let the ladder down from here
  {
    w.rope = false;
    w.state = State::kUnrolling;
    w.ladder_y = static_cast<int16_t>(w.y + 1);
    w.timer = 0;
    return;
  }
  w.state = State::kFalling;
  w.fall_from = w.y;
  w.timer = 0;
}

void World::dig(Walker& w)
{
  if (w.timer % kDigTicks != 0)
    return;
  if (!w.bricks)
  {
    // First swing: clear any bumps across the hole's width above the feet,
    // so none are left floating over the hole on a rough floor.
    for (int y = w.y - kStepUp; y <= w.y; ++y)
      terrain_->dig_row(w.x - kDigHalfWidth, w.x + kDigHalfWidth, y);
    w.bricks = 1;
  }
  const int row = w.y + 1;
  bool any = false;
  for (int x = w.x - kDigHalfWidth; x <= w.x + kDigHalfWidth; ++x)
  {
    const Material m = terrain_->at(x, row);
    if (m == Material::kGranite && x >= 0 && x < terrain_->width())
    {
      w.state = State::kWalking;  // can't dig granite
      w.timer = 0;
      return;
    }
    any = any || m == Material::kDirt;
  }
  if (!any)  // broke through
  {
    w.state = State::kFalling;
    w.fall_from = w.y;
    w.timer = 0;
    return;
  }
  terrain_->dig_row(w.x - kDigHalfWidth, w.x + kDigHalfWidth, row);
  ++w.y;
}

void World::build(Walker& w)
{
  if (w.timer % kBuildTicks != 0)
    return;
  if (w.bricks >= kBuildBricks)
  {
    w.state = State::kShrugging;
    w.timer = 0;
    return;
  }
  terrain_->brick(w.x + w.dir, w.x + w.dir * kBrickWidth, w.y);
  ++w.bricks;
  const int nx = w.x + 2 * w.dir;
  const int ny = w.y - 1;
  if (terrain_->solid(nx, ny) || terrain_->solid(w.x + w.dir, ny) ||
      terrain_->solid(nx, ny - kWalkerH + 1))
  {
    w.state = State::kWalking;  // up against something: stop and walk on
    w.timer = 0;
    return;
  }
  w.x = static_cast<int16_t>(nx);
  w.y = static_cast<int16_t>(ny);
}

bool World::in_lava(const Walker& w) const
{
  for (int dy : {1, 0, -kWalkerH / 2, -(kWalkerH - 1)})
    if (terrain_->lava(w.x, w.y + dy))
      return true;
  return false;
}

void World::bash(Walker& w)
{
  // What is ahead at body height: dirt to clear, up to any granite. Only
  // above step height: a bump in the floor, dirt or granite, is walked over.
  const int top = w.y - kWalkerH + 1;
  const int bottom = w.y - kStepUp;
  int dirt = 0;
  int rock = 0;  // distance to the nearest granite column, 0 if none
  for (int d = 1; d <= kBashReach && rock == 0; ++d)
    for (int y = top; y <= bottom; ++y)
    {
      const Material m = terrain_->at(w.x + d * w.dir, y);
      if (m == Material::kGranite)
      {
        rock = d;
        break;
      }
      dirt += m == Material::kDirt;
    }
  if (rock == 1 || (dirt == 0 && w.bricks))
  {
    // Against granite, or through into open space: walk on.
    w.state = State::kWalking;
    w.timer = 0;
    return;
  }
  if (dirt == 0)
  {
    // Nothing to bash yet: walk on until there is. Turned back by something
    // it can't bash, it gives up.
    const int8_t dir = w.dir;
    walk(w);
    if (w.state == State::kBashing && w.dir != dir)
      w.state = State::kWalking, w.timer = 0;
    return;
  }
  if (w.timer % kBashTicks != 0)
    return;
  const int reach = rock ? rock - 1 : kBashReach;
  const int x0 = w.x + w.dir;
  const int x1 = w.x + w.dir * reach;
  for (int y = top; y <= w.y; ++y)
    terrain_->dig_row(std::min(x0, x1), std::max(x0, x1), y);
  w.bricks = 1;  // has bashed: stops at the next open space
  w.x = static_cast<int16_t>(x0);
  if (terrain_->solid(w.x, w.y + 1))
    return;
  for (int s = 1; s <= kStepDown; ++s)  // a small dip: step down and bash on
    if (terrain_->solid(w.x, w.y + 1 + s))
    {
      w.y = static_cast<int16_t>(w.y + s);
      return;
    }
  w.state = State::kFalling;
  w.fall_from = w.y;
  w.timer = 0;
}

void World::build_wall(Walker& w)
{
  if (w.bricks >= kWalkerH)
  {
    w.dir = static_cast<int8_t>(-w.dir);  // as if it had walked into it
    w.state = State::kWalking;
    w.timer = 0;
    return;
  }
  const int x0 = w.x + w.dir * 2;
  const int x1 = w.x + w.dir * (1 + kWallWidth);
  if (w.bricks == 0)
  {
    // Down to the ground under each column first, so that on a rough floor
    // nobody walks under the wall.
    for (int x = std::min(x0, x1); x <= std::max(x0, x1); ++x)
      for (int y = w.y + 1; y <= w.y + kStepDown && !terrain_->solid(x, y); ++y)
        terrain_->brick(x, x, y);
  }
  terrain_->brick(x0, x1, w.y - w.bricks);
  ++w.bricks;
}

void World::unroll(Walker& w)
{
  for (int i = 0; i < kUnrollSpeed; ++i)
  {
    // Down to the first floor under the rail, or out of the bottom.
    if (w.ladder_y >= terrain_->height() || terrain_->solid(w.x, w.ladder_y))
    {
      w.state = State::kClimbing;
      w.timer = 0;
      return;
    }
    terrain_->ladder_row(w.x, w.dir, w.ladder_y);
    ++w.ladder_y;
  }
}

void World::climb(Walker& w)
{
  for (int i = 0; i < kClimbSpeed; ++i)
  {
    if (terrain_->solid(w.x, w.y + 1))
    {
      w.state = State::kWalking;
      w.timer = 0;
      return;
    }
    if (!terrain_->ladder(w.x, w.y + 1))  // the end of a ladder that found no floor
    {
      w.state = State::kFalling;
      w.fall_from = w.y;
      w.timer = 0;
      return;
    }
    ++w.y;
  }
}

void World::explode(Walker& w)
{
  terrain_->blast(w.x, w.y - kWalkerH / 2, kBlastRadius);
  effect(Effect::Kind::kExplosion, w.x, w.y - kWalkerH / 2);
  w.fuse = -1;
  finish(w, State::kDead);
}

bool World::can_assign(int i, Skill s) const
{
  if (i < 0 || i >= count_)
    return false;
  const Walker& w = walkers_[i];
  if (w.doomed() || skills_[static_cast<int>(s)] == 0)
    return false;
  switch (s)
  {
    case Skill::kLadder:
      return w.state == State::kWalking && w.fuse < 0 && !w.rope;
    case Skill::kExploder:
      return w.fuse < 0;
    default:  // one skill at a time, given while walking
      return w.state == State::kWalking && w.fuse < 0;
  }
}

bool World::assign(int i, Skill s)
{
  if (!can_assign(i, s))
    return false;
  int& left = skills_[static_cast<int>(s)];
  if (left != kUnlimited)
    --left;
  ++assigned_;
  Walker& w = walkers_[i];
  switch (s)
  {
    case Skill::kDigger:
      w.state = State::kDigging;
      w.bricks = 0;
      break;
    case Skill::kBuilder:
      w.state = State::kBuilding;
      w.bricks = 0;
      break;
    case Skill::kBasher:
      w.state = State::kBashing;
      w.bricks = 0;
      break;
    case Skill::kWaller:
      w.state = State::kWalling;
      w.bricks = 0;
      break;
    case Skill::kExploder:
      w.fuse = kFuseTicks;
      return true;
    case Skill::kLadder:
      w.rope = true;  // keeps walking
      return true;
    default:
      return false;
  }
  w.timer = 0;
  return true;
}

}  // namespace walkers
