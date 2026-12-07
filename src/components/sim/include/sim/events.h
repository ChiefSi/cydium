#pragma once

#include <array>
#include <cstdint>

#include "sim/rng.h"

namespace sim
{

// Something a simulation does now and then, at random or when triggered by
// hand: a meteor shower, a feeding, a new ball.
struct Event
{
  const char* name;    // shown in a toast and on the menu's Events page
  uint16_t min_gap_s;  // at least this long between random starts
  uint8_t weight;      // relative chance when one is picked at random
};

// How often random events happen: the Events setting.
enum class Frequency : uint8_t
{
  kOff,
  kLow,
  kNormal,
  kHigh,
};

// Decides when the running simulation's events start. One at a time: while
// one runs, nothing starts, and a trigger by hand waits for it. Random
// events come at a random interval around a mean set by the frequency, and
// each respects its minimum gap; a trigger by hand ignores the gap.
// Hardware-free and deterministic for a given Rng.
class EventScheduler
{
 public:
  static constexpr int kMaxEvents = 16;

  // Starts over for a simulation with `count` events: no history, and the
  // first random event a full interval away.
  void reset(int count, Rng& rng);
  void set_frequency(Frequency f, Rng& rng);
  Frequency frequency() const
  {
    return frequency_;
  }

  // By hand: starts at the next tick that nothing is running. A newer
  // trigger replaces one still waiting.
  void trigger(int index);
  // By hand, any event: one picked by weight when it starts, gaps ignored.
  void trigger_random();

  // Advances by dt_ms. Returns the event to start now, or -1. `running`
  // says whether the simulation is still busy with an event.
  int tick(uint32_t dt_ms, const Event* events, int count, bool running, Rng& rng);

  // Mean time between random events at a frequency, in ms (0 if off).
  static uint32_t mean_ms(Frequency f);

 private:
  void schedule(Rng& rng);

  Frequency frequency_ = Frequency::kNormal;
  int count_ = 0;
  int queued_ = -1;                              // by hand: an event, kAny, or -1 for none
  uint32_t next_ms_ = 0;                         // until the next random pick
  std::array<uint32_t, kMaxEvents> since_ms_{};  // since each last started
};

}  // namespace sim
