#include "field.h"

#include <algorithm>
#include <cmath>

namespace colliders
{
namespace
{

constexpr float kSplitAngle = 0.45f;  // radians each half turns from the parent's path
constexpr float kMinSplitSpeed = 40.0f;
constexpr int kStillMs = 160;  // a held ball not moved for this long is held still

float speed(const Ball& b)
{
  return std::sqrt(b.vx * b.vx + b.vy * b.vy);
}

void cap(Ball& b)
{
  const float s = speed(b);
  if (s > kMaxSpeed)
  {
    b.vx *= kMaxSpeed / s;
    b.vy *= kMaxSpeed / s;
  }
}

}  // namespace

void Field::begin(int w, int h)
{
  w_ = w;
  h_ = h;
  balls_ = {};
  pop_count_ = 0;
  held_ = -1;
}

int Field::free_slot() const
{
  for (int i = 0; i < kMaxBalls; ++i)
    if (!balls_[i].alive)
      return i;
  return -1;
}

int Field::alive() const
{
  int n = 0;
  for (const Ball& b : balls_)
    n += b.alive;
  return n;
}

int Field::add(float x, float y, float vx, float vy, uint8_t colour, int generation)
{
  const int i = free_slot();
  if (i < 0)
    return -1;
  Ball& b = balls_[i];
  b = {x,      y, vx,  vy, static_cast<uint8_t>(std::clamp(generation, 0, kDivisions - 1)),
       colour, 0, true};
  cap(b);
  walls(b);
  return i;
}

void Field::walls(Ball& b)
{
  const float r = static_cast<float>(b.radius());
  const float hi_x = static_cast<float>(w_ - 1) - r;
  const float hi_y = static_cast<float>(h_ - 1) - r;
  if (b.x < r)
    b.x = r, b.vx = std::fabs(b.vx);
  else if (b.x > hi_x)
    b.x = hi_x, b.vx = -std::fabs(b.vx);
  if (b.y < r)
    b.y = r, b.vy = std::fabs(b.vy);
  else if (b.y > hi_y)
    b.y = hi_y, b.vy = -std::fabs(b.vy);
}

void Field::step(int dt_ms)
{
  dt_ms = std::clamp(dt_ms, 0, 100);  // no jumps after stalls
  const float dt = static_cast<float>(dt_ms) / 1000.0f;

  for (int i = 0; i < kMaxBalls; ++i)
  {
    Ball& b = balls_[i];
    if (!b.alive)
      continue;
    b.immune = static_cast<uint16_t>(std::max(0, b.immune - dt_ms));
    if (i == held_)
    {
      // Follows the finger. Its speed is measured from the drags, smoothed,
      // so a release throws it the way it was moving.
      if (moved_)
      {
        const float span = static_cast<float>(still_ms_ + dt_ms) / 1000.0f;
        if (span > 0)
        {
          b.vx = 0.5f * b.vx + 0.5f * (target_x_ - b.x) / span;
          b.vy = 0.5f * b.vy + 0.5f * (target_y_ - b.y) / span;
        }
        b.x = target_x_;
        b.y = target_y_;
        moved_ = false;
        still_ms_ = 0;
      }
      else if ((still_ms_ += dt_ms) > kStillMs)
      {
        b.vx = b.vy = 0;  // held still
      }
      const float vx = b.vx;
      const float vy = b.vy;
      walls(b);  // keeps it inside, but a held ball isn't bounced
      b.vx = vx;
      b.vy = vy;
      continue;
    }
    b.x += b.vx * dt;
    b.y += b.vy * dt;
    walls(b);
  }

  for (int i = 0; i < kMaxBalls; ++i)
    for (int j = i + 1; j < kMaxBalls; ++j)
      if (balls_[i].alive && balls_[j].alive)
        collide(i, j);
}

void Field::collide(int i, int j)
{
  Ball& a = balls_[i];
  Ball& b = balls_[j];
  const float dx = b.x - a.x;
  const float dy = b.y - a.y;
  const float reach = static_cast<float>(a.radius() + b.radius());
  const float d2 = dx * dx + dy * dy;
  if (d2 >= reach * reach || d2 <= 0.0f)
    return;
  const float d = std::sqrt(d2);
  const float nx = dx / d;
  const float ny = dy / d;

  // Push apart, by mass (area); a held ball doesn't give way.
  const float ma = static_cast<float>(a.radius() * a.radius());
  const float mb = static_cast<float>(b.radius() * b.radius());
  const float overlap = reach - d;
  const float share_a = i == held_ ? 0.0f : j == held_ ? 1.0f : mb / (ma + mb);
  a.x -= nx * overlap * share_a;
  a.y -= ny * overlap * share_a;
  b.x += nx * overlap * (1.0f - share_a);
  b.y += ny * overlap * (1.0f - share_a);

  const float rel = (b.vx - a.vx) * nx + (b.vy - a.vy) * ny;
  if (rel >= 0.0f)
    return;  // already moving apart: not a new collision

  const float speed_a = speed(a);
  const float speed_b = speed(b);
  if (i == held_)
  {
    b.vx -= 2.0f * rel * nx;
    b.vy -= 2.0f * rel * ny;
  }
  else if (j == held_)
  {
    a.vx += 2.0f * rel * nx;
    a.vy += 2.0f * rel * ny;
  }
  else
  {
    const float impulse = 2.0f * rel / (1.0f / ma + 1.0f / mb);
    a.vx += impulse / ma * nx;
    a.vy += impulse / ma * ny;
    b.vx -= impulse / mb * nx;
    b.vy -= impulse / mb * ny;
  }
  cap(a);
  cap(b);

  // The slower one splits, unless it is held or has only just split.
  const int slower = speed_a <= speed_b ? i : j;
  if (slower != held_ && balls_[slower].immune == 0)
    split(slower);
}

void Field::split(int i)
{
  const Ball parent = balls_[i];
  if (parent.generation + 1 >= kDivisions)
  {
    // Its last division: gone.
    if (pop_count_ < kMaxPops)
      pops_[pop_count_++] = {parent.x, parent.y, parent.colour};
    balls_[i].alive = false;
    return;
  }
  // One half takes the parent's slot, the other a free one (the parent is
  // alive, so that's never its own). A full field just bounces.
  const int second = free_slot();
  if (second < 0)
    return;

  float s = speed(parent);
  float ux = 1.0f;
  float uy = 0.0f;
  if (s > 0.0f)
    ux = parent.vx / s, uy = parent.vy / s;
  s = std::min(kMaxSpeed, std::max(s, kMinSplitSpeed) * kSplitSpeedUp);
  const float c = std::cos(kSplitAngle);
  const float sn = std::sin(kSplitAngle);
  const uint8_t gen = static_cast<uint8_t>(parent.generation + 1);
  const float apart = static_cast<float>(kRadius[gen] + 1);
  const float px = -uy;  // perpendicular to its path
  const float py = ux;

  Ball& one = balls_[i];
  one = parent;
  one.generation = gen;
  one.immune = kImmuneMs;
  one.x = parent.x + px * apart;
  one.y = parent.y + py * apart;
  one.vx = (ux * c - uy * sn) * s;  // turned towards its side
  one.vy = (ux * sn + uy * c) * s;

  Ball& two = balls_[second];
  two = one;
  two.x = parent.x - px * apart;
  two.y = parent.y - py * apart;
  two.vx = (ux * c + uy * sn) * s;
  two.vy = (-ux * sn + uy * c) * s;

  walls(one);
  walls(two);
}

int Field::grab(int x, int y)
{
  int best = -1;
  float best_d2 = 0;
  for (int i = 0; i < kMaxBalls; ++i)
  {
    const Ball& b = balls_[i];
    if (!b.alive)
      continue;
    const float dx = b.x - static_cast<float>(x);
    const float dy = b.y - static_cast<float>(y);
    const float reach = static_cast<float>(b.radius() + kGrabSlack);
    const float d2 = dx * dx + dy * dy;
    if (d2 <= reach * reach && (best < 0 || d2 < best_d2))
      best = i, best_d2 = d2;
  }
  held_ = best;
  if (best >= 0)
  {
    Ball& b = balls_[best];
    b.vx = b.vy = 0;
    target_x_ = b.x;  // stays put until dragged
    target_y_ = b.y;
    moved_ = false;
    still_ms_ = 0;
  }
  return best;
}

void Field::drag(int x, int y)
{
  if (held_ < 0)
    return;
  target_x_ = static_cast<float>(x);
  target_y_ = static_cast<float>(y);
  moved_ = true;
}

void Field::release()
{
  if (held_ >= 0)
    cap(balls_[held_]);
  held_ = -1;
}

int Field::take_pops(Pop* out, int max)
{
  const int n = std::min(max, pop_count_);
  std::copy(pops_.begin(), pops_.begin() + n, out);
  pop_count_ = 0;
  return n;
}

}  // namespace colliders
