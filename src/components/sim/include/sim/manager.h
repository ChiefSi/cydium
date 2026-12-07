#pragma once

#include <array>
#include <cstdint>

#include "sim/events.h"
#include "sim/rng.h"
#include "sim/simulation.h"
#include "sim/surface.h"

namespace sim
{

// Holds the registered simulations and runs the active one on the surface.
// Simulations are registered once at boot and must outlive the Manager.
class Manager
{
 public:
  static constexpr int kMaxSimulations = 16;

  explicit Manager(Surface& surface, uint32_t seed = 1) : surface_(surface), rng_(seed) {}

  void seed(uint32_t seed)
  {
    rng_.seed_with(seed);
  }

  // Registers a simulation; its index is the registration order. Returns
  // false when the list is full.
  bool add(Simulation& s);

  int count() const
  {
    return count_;
  }
  const Simulation& at(int index) const
  {
    return *sims_[index];
  }

  // Index of the running simulation, or -1 if none.
  int active() const
  {
    return active_;
  }

  // Ends the current simulation and begins the one at index (an index out of
  // range selects 0). Returns false if it failed to begin; nothing runs then
  // and the screen is blank.
  bool select(int index);

  // Begins the active simulation again on a cleared surface, e.g. after the
  // orientation changed.
  bool restart();

  void step(uint32_t dt_ms);
  void tap(int x, int y);  // a whole touch: down and up at (x, y)
  void touch(Touch phase, int x, int y);

  // The active simulation's events: how many, their names, triggering one by
  // hand, and how often they start at random.
  int event_count() const
  {
    return active_ >= 0 ? sims_[active_]->event_count() : 0;
  }
  const char* event_name(int index) const
  {
    return sims_[active_]->events()[index].name;
  }
  void trigger(int index)
  {
    events_.trigger(index);
  }
  void trigger_random()
  {
    events_.trigger_random();
  }
  void set_event_frequency(Frequency f)
  {
    events_.set_frequency(f, rng_);
  }
  // The name of the event that started in the last step(), once; else null.
  const char* take_started_event()
  {
    const char* name = started_;
    started_ = nullptr;
    return name;
  }

  // The active simulation's menu actions (none if nothing runs).
  int action_count() const
  {
    return active_ >= 0 ? sims_[active_]->action_count() : 0;
  }
  const char* action_name(int index) const
  {
    return sims_[active_]->action_name(index);
  }
  void action(int index);

 private:
  bool begin_active();
  void clear_surface();

  Context context()
  {
    return Context{surface_, rng_, &events_};
  }

  Surface& surface_;
  Rng rng_;
  EventScheduler events_;
  const char* started_ = nullptr;
  std::array<Simulation*, kMaxSimulations> sims_{};
  int count_ = 0;
  int active_ = -1;
};

}  // namespace sim
