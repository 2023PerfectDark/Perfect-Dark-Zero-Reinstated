#include "../src/nightclub_combat_policy.h"
#include <cstdlib>
#include <iostream>
#include <limits>

namespace {
unsigned checks = 0;
void Check(bool condition, const char* message) {
  ++checks;
  if (!condition) { std::cerr << "FAIL: " << message << '\n'; std::exit(1); }
}
using pdz_population::Point;
using pdz_nightclub::Identification;
using pdz_nightclub::PureCrowdSample;
void Sample(Point guard, Point player, Point dancer, bool near, bool blocks) {
  const auto sample = PureCrowdSample(guard, player, dancer);
  Check(sample.near_line == near && sample.blocks_line == blocks, "crowd sample matches finite line geometry");
}
void Timing(unsigned fps, unsigned crowd, bool attacked) {
  Identification state;
  const double delay = attacked ? .35 + .1 * std::min(crowd, 4u) : 1.2 + .4 * std::min(crowd, 4u);
  double firstFire = -1.;
  for (unsigned frame = 0; frame <= unsigned((delay + 1.) * fps); ++frame) {
    const double elapsed = double(frame) / fps;
    const bool hold = state.Update(100. + elapsed, 0x1000, true, crowd, false, attacked && frame == 0);
    if (!hold && firstFire < 0.) firstFire = elapsed;
    Check(hold == (elapsed + 1.e-9 < delay), "identification timing follows elapsed simulation seconds at every FPS");
  }
  Check(firstFire + 1.e-9 >= delay && firstFire < delay + 1. / fps + 1.e-9,
        "reaction occurs on the first eligible simulation tick");
}
void Acquire(Identification& state, double start = 0.) {
  for (unsigned i = 0; i < 4; ++i) Check(state.Update(start + .3 * i, 1, true, 0, false), "clear target waits for identification");
  Check(!state.Update(start + 1.2, 1, true, 0, false), "clear target is identified at 1.2 seconds");
}
}

int main() {
  const Point guard{0, 100, 0}, player{1000, 100, 0};
  for (float x : {1.f, 500.f, 999.f}) Sample(guard, player, {x, 100, 0}, true, true);
  Sample(guard, player, {500, 100, 65}, true, true);
  Sample(guard, player, {500, 100, 65.01f}, true, false);
  Sample(guard, player, {500, 100, -240}, true, false);
  Sample(guard, player, {500, 100, 240.01f}, false, false);
  Sample(guard, player, {500, 200, 0}, true, true);
  Sample(guard, player, {500, 200.01f, 0}, false, false);
  for (float x : {-100.f, 0.f, 1000.f, 1100.f}) Sample(guard, player, {x, 100, 0}, false, false);
  Sample(guard, guard, {0, 100, 0}, false, false);
  Sample(guard, {0, 500, 0}, {0, 200, 0}, false, false);
  // Rotate and reverse the segment; test sloped vertical interpolation too.
  Sample({100, 0, 100}, {1100, 200, 1100}, {600, 100, 600}, true, true);
  Sample({1100, 200, 1100}, {100, 0, 100}, {600, 100, 600}, true, true);
  Sample({100, 0, 100}, {1100, 200, 1100}, {600, 200.01f, 600}, false, false);
  const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
  for (Point invalid : {Point{nan, 0, 0}, Point{0, inf, 0}, Point{0, 0, -inf}}) {
    Sample(invalid, player, {500, 100, 0}, false, false);
    Sample(guard, invalid, {500, 100, 0}, false, false);
    Sample(guard, player, invalid, false, false);
  }
  // Large finite coordinates must not overflow float distance intermediates.
  Sample({-1.e30f, 0, 0}, {1.e30f, 0, 0}, {0, 0, 65}, true, true);
  for (unsigned fps : {30u, 60u, 120u, 240u, 1000u})
    for (unsigned crowd : {0u, 1u, 4u, 99u})
      for (bool attacked : {false, true}) Timing(fps, crowd, attacked);

  Identification state;
  Check(state.Update(0., 1, true, 0, false), "first observation starts acquisition");
  for (unsigned i = 0; i < 10000; ++i) Check(state.Update(0., 1, true, 0, false), "paused clock never advances acquisition");
  state.Reset(); Acquire(state);
  for (unsigned i = 0; i < 100; ++i) Check(!state.Update(1.2, 1, true, 100, false), "identified target remains identified as crowd increases");
  Check(state.Update(1.3, 1, true, 0, true, true), "blocked line holds even when attacked");
  Acquire(state, 1.4);
  Check(state.Update(2.7, 1, false, 0, false), "lost sight holds fire");
  Acquire(state, 2.8);
  Check(state.Update(4.1, 2, true, 0, false), "changing target starts a fresh acquisition");
  Check(state.Update(4.4, 2, true, 0, false), "new target cannot inherit identification");
  Check(state.Update(4.5, 0, true, 0, false), "null target always holds");
  state.Reset(); Acquire(state);
  Check(state.Update(1.701, 1, true, 0, false), "gap over half a second resets identification");
  Check(state.Update(1., 1, true, 0, false), "backward simulation clock starts fresh");
  Check(state.Update(1.3, 1, true, 0, false), "backward jump does not retain elapsed acquisition");
  for (double invalid : {std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity()}) {
    state.Reset(); Acquire(state);
    Check(state.Update(invalid, 1, true, 0, false), "nonfinite clock holds and resets");
    Check(state.Update(1.3, 1, true, 0, false), "valid clock following nonfinite value starts fresh");
  }
  state.Reset();
  Check(state.Update(0., 1, true, 0, false), "half-second boundary begins acquisition");
  Check(state.Update(.5, 1, true, 0, false), "exactly half-second sampling gaps are accepted");
  Check(state.Update(1., 1, true, 0, false), "half-second gaps continue accumulating");
  Check(!state.Update(1.2, 1, true, 0, false), "valid low-rate sampling identifies normally");
  state.Reset();
  Check(state.Update(0., 1, true, 0, false), "attack scenario begins normally");
  Check(state.Update(.1, 1, true, 0, false, true), "damage pulse shortens delay but never fires instantly");
  Check(!state.Update(.35, 1, true, 0, false), "damage pulse remains effective during this acquisition");
  state.Reset();
  Check(state.Update(0., 1, true, 4, false, true), "crowded attacked target still needs recognition");
  Check(state.Update(.4, 1, true, 4, false), "attacked crowd delay is longer than clear target delay");
  Check(!state.Update(.75, 1, true, 4, false), "attacked crowd delay caps at four samples");

  pdz_nightclub::PureDoorRelease door;
  Check(!door.Released() && !door.Observe(false), "door begins unreleased without alarm");
  Check(door.Observe(true) && door.Released(), "first alarm releases door once");
  for (unsigned i = 0; i < 100; ++i) {
    Check(!door.Observe(i % 2 != 0) && door.Released(), "alarm changes cannot re-release the latched door");
  }
  door.Reset();
  Check(!door.Released() && !door.Observe(false) && door.Observe(true), "new mission reset permits one fresh release");
  std::cout << "PASS: " << checks << " Nightclub combat geometry, simulation-time identification, reacquisition, clock and alarm-latch checks\n";
}
