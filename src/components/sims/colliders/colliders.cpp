#include "colliders.h"

#include <algorithm>
#include <cmath>

#include "gfx/canvas.h"

namespace colliders
{
namespace
{

// Palette layout.
constexpr uint8_t kBackground = 1;  // one dark colour (a gradient banded on the panel)
constexpr uint8_t kGrid = 2;
constexpr uint8_t kShine = 3;     // highlight on every ball
constexpr uint8_t kHeldRing = 4;  // around the ball being held
constexpr uint8_t kButtonFill = 5;
constexpr uint8_t kButtonEdge = 6;
constexpr uint8_t kButtonSign = 7;
constexpr uint8_t kBallFirst = 48;  // 48..111: a colour per whole ball, shared by its pieces
constexpr int kBallColours = 64;

constexpr int kGridStep = 40;
constexpr int kButtonSize = 28;
constexpr int kButtonMargin = 6;
constexpr int kButtonSlack = 6;        // a press this far outside the button still counts
constexpr uint32_t kRespawnMs = 2000;  // an empty field gets a new ball after this
constexpr int kPopMs = 300;

// A bright colour of random hue.
void random_colour(gfx::Palette& p, uint8_t index, sim::Rng& rng)
{
  const int h = rng.below(360);
  const int sector = h / 60;
  const int f = (h % 60) * 255 / 60;  // 0..255 within the sector
  const int hi = 255;
  const int lo = 70;  // keeps it saturated but not harsh
  const int up = lo + (hi - lo) * f / 255;
  const int down = hi - (hi - lo) * f / 255;
  int r = hi, g = lo, b = lo;
  switch (sector)
  {
    case 0:
      r = hi, g = up, b = lo;
      break;
    case 1:
      r = down, g = hi, b = lo;
      break;
    case 2:
      r = lo, g = hi, b = up;
      break;
    case 3:
      r = lo, g = down, b = hi;
      break;
    case 4:
      r = up, g = lo, b = hi;
      break;
    default:
      r = hi, g = lo, b = down;
      break;
  }
  p.set(index, static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b));
}

gfx::Rect ball_rect(const Ball& b, int extra = 0)
{
  const int r = b.radius() + extra;
  return {static_cast<int>(b.x) - r, static_cast<int>(b.y) - r, 2 * r + 1, 2 * r + 1};
}

}  // namespace

bool Colliders::begin(sim::Context& ctx)
{
  sim::Surface& s = ctx.surface;
  gfx::Palette& p = s.palette();
  p.set(kBackground, 8, 16, 40);
  p.set(kGrid, 40, 70, 110);
  p.set(kShine, 255, 255, 255);
  p.set(kHeldRing, 255, 255, 255);
  p.set(kButtonFill, 24, 40, 72);
  p.set(kButtonEdge, 110, 140, 190);
  p.set(kButtonSign, 235, 240, 255);

  s.bg().clear(kBackground);
  gfx::Canvas bg(s.bg());
  for (int x = 0; x < s.width(); x += kGridStep)
    bg.vline(x, 0, s.height(), kGrid);
  for (int y = 0; y < s.height(); y += kGridStep)
    bg.hline(0, y, s.width(), kGrid);

  // The button: bottom right, or bottom left if the menu icon is there.
  button_ = {s.width() - kButtonMargin - kButtonSize, s.height() - kButtonMargin - kButtonSize,
             kButtonSize, kButtonSize};
  if (!s.reserved().intersect(button_).empty())
    button_.x = kButtonMargin;
  draw_button(ctx);

  field_.begin(s.width(), s.height());
  effects_ = {};
  drawn_count_ = 0;
  empty_ms_ = 0;
  for (int i = 0; i < kStartBalls; ++i)
    new_ball(ctx);
  redraw(ctx);
  return true;
}

uint8_t Colliders::free_colour(sim::Context& ctx)
{
  // A palette slot no living ball uses, so a new ball never recolours others.
  std::array<bool, kBallColours> used{};
  for (int i = 0; i < field_.capacity(); ++i)
  {
    const Ball& b = field_.ball(i);
    if (b.alive)
      used[b.colour - kBallFirst] = true;
  }
  int slot = ctx.rng.below(kBallColours);
  for (int n = 0; n < kBallColours && used[slot]; ++n)
    slot = (slot + 1) % kBallColours;
  const uint8_t index = static_cast<uint8_t>(kBallFirst + slot);
  random_colour(ctx.surface.palette(), index, ctx.rng);
  return index;
}

void Colliders::new_ball(sim::Context& ctx)
{
  const int r = kRadius[0];
  const int w = field_.width();
  const int h = field_.height();
  // Somewhere clear of the others, if a few tries find it.
  float x = 0;
  float y = 0;
  for (int attempt = 0; attempt < 12; ++attempt)
  {
    x = static_cast<float>(ctx.rng.range(r, w - r - 1));
    y = static_cast<float>(ctx.rng.range(r, h - r - 1));
    bool clear = true;
    for (int i = 0; i < field_.capacity() && clear; ++i)
    {
      const Ball& b = field_.ball(i);
      const float reach = static_cast<float>(b.radius() + r + 2);
      clear = !b.alive || (b.x - x) * (b.x - x) + (b.y - y) * (b.y - y) > reach * reach;
    }
    if (clear)
      break;
  }
  const float angle = static_cast<float>(ctx.rng.below(360)) * 3.14159265f / 180.0f;
  const float speed = static_cast<float>(ctx.rng.range(60, 120));
  field_.add(x, y, std::cos(angle) * speed, std::sin(angle) * speed, free_colour(ctx));
}

void Colliders::step(sim::Context& ctx, uint32_t dt_ms)
{
  const int dt = static_cast<int>(std::min<uint32_t>(dt_ms, 100));
  field_.step(dt);

  Pop pops[Field::kMaxPops];
  const int n = field_.take_pops(pops, Field::kMaxPops);
  for (int k = 0; k < n; ++k)
    for (auto& e : effects_)
      if (e.age_ms == 0)
      {
        e = {static_cast<int16_t>(pops[k].x), static_cast<int16_t>(pops[k].y), pops[k].colour, 1};
        break;
      }
  for (auto& e : effects_)
    if (e.age_ms)
      e.age_ms = static_cast<uint16_t>(e.age_ms + dt >= kPopMs ? 0 : e.age_ms + dt);

  // Never left empty for long.
  if (field_.alive() == 0)
  {
    if ((empty_ms_ += dt) >= kRespawnMs)
    {
      new_ball(ctx);
      empty_ms_ = 0;
    }
  }
  else
  {
    empty_ms_ = 0;
  }
  redraw(ctx);
}

void Colliders::redraw(sim::Context& ctx)
{
  sim::Surface& s = ctx.surface;
  gfx::Canvas fg(s.fg());
  for (int i = 0; i < drawn_count_; ++i)
  {
    fg.fill_rect(drawn_[i], 0);
    s.invalidate(drawn_[i]);
  }
  drawn_count_ = 0;
  auto add = [&](const gfx::Rect& r)
  {
    if (drawn_count_ < kMaxDrawn)
      drawn_[drawn_count_++] = r;
    s.invalidate(r);
  };

  for (const auto& e : effects_)
  {
    if (!e.age_ms)
      continue;
    const int r = 3 + e.age_ms * 10 / kPopMs;
    fg.circle(e.x, e.y, r, e.colour);
    add({e.x - r, e.y - r, 2 * r + 1, 2 * r + 1});
  }
  for (int i = 0; i < field_.capacity(); ++i)
  {
    const Ball& b = field_.ball(i);
    if (!b.alive)
      continue;
    const int x = static_cast<int>(b.x);
    const int y = static_cast<int>(b.y);
    const int r = b.radius();
    fg.fill_circle(x, y, r, b.colour);
    const int shine = r >= 7 ? 2 : 1;
    fg.fill_rect({x - r / 3 - 1, y - r / 3 - 1, shine, shine}, kShine);
    if (i == field_.held())
    {
      fg.circle(x, y, r + 2, kHeldRing);
      add(ball_rect(b, 2));
    }
    else
    {
      add(ball_rect(b));
    }
  }
}

void Colliders::draw_button(sim::Context& ctx)
{
  // On the background: drawn once, and balls pass over it.
  gfx::Canvas bg(ctx.surface.bg());
  const gfx::Rect& b = button_;
  bg.fill_rect(b, kButtonFill);
  bg.rect(b, kButtonEdge);
  const int cx = b.x + b.w / 2;
  const int cy = b.y + b.h / 2;
  constexpr int kArm = 8;
  bg.fill_rect({cx - kArm, cy - 1, 2 * kArm + 1, 3}, kButtonSign);
  bg.fill_rect({cx - 1, cy - kArm, 3, 2 * kArm + 1}, kButtonSign);
  ctx.surface.invalidate(b);
}

void Colliders::touch(sim::Context& ctx, sim::Touch phase, int x, int y)
{
  const gfx::Rect hit{button_.x - kButtonSlack, button_.y - kButtonSlack,
                      button_.w + 2 * kButtonSlack, button_.h + 2 * kButtonSlack};
  switch (phase)
  {
    case sim::Touch::kDown:
      if (hit.contains(x, y))
        new_ball(ctx);  // the button: no grab
      else
        field_.grab(x, y);
      break;
    case sim::Touch::kMove:
      field_.drag(x, y);
      break;
    case sim::Touch::kUp:
      field_.release();
      break;
  }
}

}  // namespace colliders
