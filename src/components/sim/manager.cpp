#include "sim/manager.h"

namespace sim
{

bool Manager::add(Simulation& s)
{
  if (count_ >= kMaxSimulations)
    return false;
  sims_[count_++] = &s;
  return true;
}

void Manager::clear_surface()
{
  surface_.bg().clear(0);
  surface_.fg().clear(0);
  surface_.palette() = gfx::Palette{};
  surface_.invalidate_all();
}

bool Manager::begin_active()
{
  clear_surface();
  Context ctx = context();
  started_ = nullptr;
  events_.reset(sims_[active_]->event_count(), rng_);
  if (sims_[active_]->begin(ctx))
    return true;
  sims_[active_]->end();
  active_ = -1;
  clear_surface();
  return false;
}

bool Manager::select(int index)
{
  if (count_ == 0)
    return false;
  if (index < 0 || index >= count_)
    index = 0;
  if (active_ >= 0)
    sims_[active_]->end();
  active_ = index;
  return begin_active();
}

bool Manager::restart()
{
  return active_ >= 0 && begin_active();
}

void Manager::step(uint32_t dt_ms)
{
  if (active_ < 0)
    return;
  Context ctx = context();
  Simulation& sim = *sims_[active_];
  sim.step(ctx, dt_ms);
  const int e = events_.tick(dt_ms, sim.events(), sim.event_count(), sim.event_running(), rng_);
  if (e >= 0)
  {
    sim.start_event(ctx, e);
    started_ = sim.events()[e].name;
  }
}

void Manager::action(int index)
{
  if (active_ < 0 || index < 0 || index >= sims_[active_]->action_count())
    return;
  Context ctx = context();
  sims_[active_]->action(ctx, index);
}

void Manager::tap(int x, int y)
{
  touch(Touch::kDown, x, y);
  touch(Touch::kUp, x, y);
}

void Manager::touch(Touch phase, int x, int y)
{
  if (active_ < 0)
    return;
  Context ctx = context();
  sims_[active_]->touch(ctx, phase, x, y);
}

}  // namespace sim
