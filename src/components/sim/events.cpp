#include "sim/events.h"

#include <algorithm>

namespace sim
{
namespace
{

constexpr uint32_t kNever = 0xFFFFFFFFu;  // since_ms_ for an event not yet run
constexpr uint32_t kRetryMs = 5000;       // all events too recent: look again after this
constexpr int kAny = -2;                  // queued_: a random event, by hand

}  // namespace

uint32_t EventScheduler::mean_ms(Frequency f)
{
  switch (f)
  {
    case Frequency::kLow:
      return 120000;
    case Frequency::kNormal:
      return 45000;
    case Frequency::kHigh:
      return 15000;
    default:
      return 0;
  }
}

void EventScheduler::schedule(Rng& rng)
{
  // Anywhere from half to one and a half times the mean.
  const uint32_t mean = mean_ms(frequency_);
  next_ms_ = mean / 2 + rng.below(static_cast<int>(mean) + 1);
}

void EventScheduler::reset(int count, Rng& rng)
{
  count_ = std::clamp(count, 0, kMaxEvents);
  queued_ = -1;
  since_ms_.fill(kNever);
  schedule(rng);
}

void EventScheduler::set_frequency(Frequency f, Rng& rng)
{
  if (f == frequency_)
    return;
  frequency_ = f;
  schedule(rng);
}

void EventScheduler::trigger(int index)
{
  if (index >= 0 && index < count_)
    queued_ = index;
}

void EventScheduler::trigger_random()
{
  if (count_ > 0)
    queued_ = kAny;
}

int EventScheduler::tick(uint32_t dt_ms, const Event* events, int count, bool running, Rng& rng)
{
  count = std::min(count, count_);
  for (int i = 0; i < count; ++i)
    if (since_ms_[i] != kNever)
      since_ms_[i] = since_ms_[i] + dt_ms < since_ms_[i] ? kNever - 1 : since_ms_[i] + dt_ms;
  if (running || count == 0)
    return -1;

  if (queued_ == kAny)
  {
    // By weight, gaps ignored.
    int total = 0;
    for (int i = 0; i < count; ++i)
      total += events[i].weight;
    int pick = rng.below(total > 0 ? total : 1);
    int i = 0;
    while (i < count - 1 && (pick -= events[i].weight) >= 0)
      ++i;
    queued_ = i;
  }
  if (queued_ >= 0)
  {
    const int i = queued_;
    queued_ = -1;
    since_ms_[i] = 0;
    return i;
  }

  if (frequency_ == Frequency::kOff)
    return -1;
  next_ms_ = next_ms_ > dt_ms ? next_ms_ - dt_ms : 0;
  if (next_ms_ > 0)
    return -1;

  // By weight, among those past their minimum gap.
  int total = 0;
  for (int i = 0; i < count; ++i)
    if (since_ms_[i] >= events[i].min_gap_s * 1000u)
      total += events[i].weight;
  if (total == 0)
  {
    next_ms_ = kRetryMs;
    return -1;
  }
  int pick = rng.below(total);
  for (int i = 0; i < count; ++i)
  {
    if (since_ms_[i] < events[i].min_gap_s * 1000u)
      continue;
    if ((pick -= events[i].weight) < 0)
    {
      since_ms_[i] = 0;
      schedule(rng);
      return i;
    }
  }
  return -1;  // not reached
}

}  // namespace sim
