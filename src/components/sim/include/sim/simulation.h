#pragma once

#include <cstdint>

#include "sim/events.h"
#include "sim/rng.h"
#include "sim/surface.h"

namespace sim
{

// A touch's phases: a new press, the finger moving while held, and its
// release (at the last place it was seen).
enum class Touch : uint8_t
{
  kDown,
  kMove,
  kUp,
};

// What a simulation gets from the Manager on every call.
struct Context
{
  Surface& surface;
  Rng& rng;
  // To trigger one of the simulation's own events by hand (e.g. from an
  // on-screen button), so it goes the same way as a random one. Null when
  // nothing schedules events (some tests).
  EventScheduler* events = nullptr;
};

// One scene. Only the active simulation holds resources: the Manager calls
// begin() when it is selected and end() before switching away, so anything
// larger than a few hundred bytes should be allocated in begin() and freed in
// end(), never per step.
class Simulation
{
 public:
  virtual ~Simulation() = default;

  virtual const char* name() const = 0;
  virtual const char* description() const = 0;  // one short line, for the menu

  // Sets up the palette and state and draws the whole scene at the surface's
  // current size. On entry both layers are cleared to 0, the palette is all
  // black and everything is marked dirty. Also called again after the size
  // changes (orientation), without end() in between. Returns false if it
  // cannot run (e.g. out of memory); end() is still called.
  virtual bool begin(Context& ctx) = 0;

  // Frees what begin() allocated.
  virtual void end() {}

  // Advances by dt_ms and draws the changes, invalidating what it touched.
  virtual void step(Context& ctx, uint32_t dt_ms) = 0;

  // A tap at screen coordinates that the menu didn't use.
  virtual void tap(Context& ctx, int x, int y)
  {
    (void)ctx;
    (void)x;
    (void)y;
  }

  // Every phase of a touch the menu didn't take. By default a press is a
  // tap; override for holding and dragging.
  virtual void touch(Context& ctx, Touch phase, int x, int y)
  {
    if (phase == Touch::kDown)
      tap(ctx, x, y);
  }

  // Things the menu offers to do to this simulation while it runs, such as
  // skipping to the next level or triggering an event: how many, their menu
  // labels, and running one (on the same task as step()).
  virtual int action_count() const
  {
    return 0;
  }
  virtual const char* action_name(int index) const
  {
    (void)index;
    return "";
  }
  virtual void action(Context& ctx, int index)
  {
    (void)ctx;
    (void)index;
  }

  // Events (simulations; games don't need them): what can happen now and
  // then, started at random by the Manager's scheduler or triggered by hand.
  virtual int event_count() const
  {
    return 0;
  }
  virtual const Event* events() const
  {
    return nullptr;
  }
  virtual void start_event(Context& ctx, int index)
  {
    (void)ctx;
    (void)index;
  }
  // True while an event is still playing out; nothing else starts meanwhile.
  virtual bool event_running() const
  {
    return false;
  }
};

}  // namespace sim
