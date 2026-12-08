#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

#include "gfx/canvas.h"
#include "gfx/rect.h"

namespace iso
{

// Something that stands in the scene and doesn't move (a tree, a house): at
// a world point (its base, at the front), of the scene's kind and variant.
struct Prop
{
  float u;
  float v;
  uint8_t kind;
  uint8_t variant;
  gfx::Rect area;  // what it covered when last drawn
};

// Draws a scene's props.
class PropPainter
{
 public:
  virtual ~PropPainter() = default;
  // Draws one, returning the area it covered.
  virtual gfx::Rect paint(gfx::Canvas& c, const Prop& prop) = 0;
};

// The scene's props, kept back to front. They are drawn once onto the
// background layer; anything moving is drawn on the foreground, over them,
// so a mover that goes behind a prop must have that prop drawn again over
// it: cover() does that.
template <int N>
class Props
{
 public:
  void clear()
  {
    count_ = 0;
  }
  int count() const
  {
    return count_;
  }
  const Prop& operator[](int i) const
  {
    return props_[i];
  }

  // Adds one (ignored when full). Call sort() before drawing.
  bool add(float u, float v, uint8_t kind, uint8_t variant = 0)
  {
    if (count_ >= N)
      return false;
    props_[count_++] = {u, v, kind, variant, {}};
    return true;
  }

  // Back to front: by depth (u + v), then left to right.
  void sort()
  {
    std::sort(props_.begin(), props_.begin() + count_,
              [](const Prop& a, const Prop& b)
              {
                const float da = a.u + a.v;
                const float db = b.u + b.v;
                return da != db ? da < db : a.u - a.v < b.u - b.v;
              });
  }

  // Draws all of them, remembering what each covered.
  void draw(gfx::Canvas& c, PropPainter& painter)
  {
    for (int i = 0; i < count_; ++i)
      props_[i].area = painter.paint(c, props_[i]);
  }

  // After something has been drawn at depth `depth` over `area` (on the
  // foreground): draws again, over it, every prop nearer the viewer whose
  // area overlaps it, back to front. Writes the areas drawn to `out` (up to
  // `max`) for the caller to clear next time; returns how many.
  int cover(gfx::Canvas& c, PropPainter& painter, float depth, const gfx::Rect& area,
            gfx::Rect* out, int max)
  {
    int n = 0;
    for (int i = 0; i < count_; ++i)
    {
      const Prop& p = props_[i];
      if (p.u + p.v <= depth || !p.area.intersects(area))
        continue;
      const gfx::Rect r = painter.paint(c, p);
      if (n < max)
        out[n++] = r;
    }
    return n;
  }

 private:
  std::array<Prop, N> props_{};
  int count_ = 0;
};

}  // namespace iso
