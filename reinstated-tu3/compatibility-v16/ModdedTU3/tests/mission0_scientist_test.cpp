// Mission 0 left-behind line decisions (src/mission0_scientist_policy.h).
#include <cassert>
#include <cmath>
#include <cstdio>
#include "../src/mission0_scientist_policy.h"

using namespace mission0_policy;

static bool Near(float a, float b, float tolerance = 1e-4f) { return std::abs(a - b) <= tolerance; }
static Scientist Living(float metres, bool sci1 = true, bool aboard = false) {
  Scientist s;
  s.alive = true;
  s.aboard = aboard;
  s.sci1 = sci1;
  s.distance2 = metres * 100.f * metres * 100.f;
  return s;
}

int main() {
  // Departure: only leaving the start, whether or not the doors closed first.
  assert(Departing(kClosingAtStart, kLeavingStart));
  assert(Departing(kAtStart, kLeavingStart));
  assert(!Departing(kLeavingStart, kLeavingStart));  // already moving
  assert(!Departing(-1, kLeavingStart));             // first sample while moving
  assert(!Departing(kAtStart, kClosingAtStart));     // doors only
  assert(!Departing(kClosingAtStart, kAtStart));     // doors reopened
  for (int previous : {0, 3, 4, 5, 6}) assert(!Departing(previous, kLeavingStart));
  for (int state : {0, 3, 4, 5, 6}) assert(!Departing(kClosingAtStart, state));  // return trip
  // Pressing A starts a ride only at the start; at the far end it calls the lift.
  assert(PressStartsRide(kAtStart));
  for (int state : {0, 2, 3, 4, 5, 6, 7}) assert(!PressStartsRide(state));
  // A ride from the start lasts through doors closing and leaving.
  assert(!RideOver(kAtStart) && !RideOver(kClosingAtStart) && !RideOver(kLeavingStart));
  for (int state : {0, 3, 4, 5, 6}) assert(RideOver(state));

  // Everyone left behind: the line plays, from the Scientist 1 voice first.
  {
    const Scientist all[] = {Living(4.f, false), Living(9.f, true), Living(2.f, false), Living(12.f, true)};
    const auto r = Decide(true, all, 4);
    assert(r.decision == Decision::kSpeak && r.speaker == 1);
    assert(Settles(r.decision));
  }
  // Among the same voice, the nearest speaks.
  {
    const Scientist all[] = {Living(8.f), Living(3.f), Living(5.f)};
    assert(Decide(true, all, 3).speaker == 1);
    const Scientist sci2[] = {Living(8.f, false), Living(3.f, false)};
    const auto r = Decide(true, sci2, 2);
    assert(r.decision == Decision::kSpeak && r.speaker == 1);
  }
  // One scientist aboard: no line, and the attempt's opportunity is used.
  {
    const Scientist all[] = {Living(4.f), Living(0.5f, false, true), Living(6.f)};
    const auto r = Decide(true, all, 3);
    assert(r.decision == Decision::kScientistAboard && r.speaker == -1 && Settles(r.decision));
  }
  // Joanna not aboard (someone else's ride, or she stepped off): wait.
  {
    const Scientist all[] = {Living(4.f)};
    const auto r = Decide(false, all, 1);
    assert(r.decision == Decision::kJoannaNotAboard && !Settles(r.decision));
  }
  // Dead or knocked-out scientists neither speak nor count as brought along.
  {
    Scientist dead = Living(1.f, true, true);
    dead.alive = false;
    const Scientist all[] = {dead, Living(7.f, false)};
    const auto r = Decide(true, all, 2);
    assert(r.decision == Decision::kSpeak && r.speaker == 1);
    const Scientist none[] = {dead};
    assert(Decide(true, none, 1).decision == Decision::kNoneNearby);
    assert(!Settles(Decision::kNoneNearby));
    assert(Decide(true, nullptr, 0).decision == Decision::kNoneNearby);
  }
  // Scientists far from the lift (elsewhere in the level) were not left at it;
  // an unknown position never speaks.
  {
    Scientist unknown = Living(1.f);
    unknown.distance2 = NAN;
    const Scientist far[] = {Living(45.f), unknown};
    assert(Decide(true, far, 2).decision == Decision::kNoneNearby);
    const Scientist edge[] = {Living(29.9f, false), Living(31.f, true)};
    const auto r = Decide(true, edge, 2);
    assert(r.decision == Decision::kSpeak && r.speaker == 0);
  }
  // A living scientist aboard settles it even when listed after a speaker.
  {
    const Scientist all[] = {Living(3.f), Living(9.f), Living(0.f, true, true)};
    assert(Decide(true, all, 3).decision == Decision::kScientistAboard);
  }

  // Languages follow pdz_dub_language and fall back to English files.
  assert(std::string(LanguageFolder(0)) == "english" && std::string(LanguageFolder(6)) == "italian");
  assert(std::string(LanguageFolder(-3)) == "english" && std::string(LanguageFolder(42)) == "italian");
  {
    const auto paths = ClipPaths(5);
    assert(paths[0] == "mod_assets/mission0/french/scientist-elevator.wav");
    assert(paths[1] == "mod_assets/mission0/english/scientist-elevator.wav");
    assert(paths[2] == "mod_assets/mission0/scientist-elevator.wav");
  }

  // Gains: voice volume, softer with distance down to the floor, panned
  // equal-power; invalid input is silent.
  {
    const auto close = Gains(1.f, 0.f, 0.f);
    assert(Near(close[0], std::sqrt(.5f)) && Near(close[1], std::sqrt(.5f)));
    const auto reference = Gains(1.f, kReference * kReference, 0.f);
    assert(Near(reference[0], .5f * std::sqrt(.5f)));
    const auto far = Gains(1.f, 100000.f * 100000.f, 0.f);
    assert(Near(far[0], kFloor * std::sqrt(.5f)) && Near(far[1], far[0]));
    const auto right = Gains(.8f, 500.f * 500.f, 500.f);
    assert(Near(right[0], 0.f) && right[1] > .7f && right[1] <= .8f);
    const auto left = Gains(.8f, 500.f * 500.f, -500.f);
    assert(Near(left[1], 0.f) && Near(left[0], right[1]));
    const auto muted = Gains(0.f, 0.f, 0.f);
    assert(muted[0] == 0.f && muted[1] == 0.f);
    const auto loud = Gains(7.f, 0.f, 0.f);
    assert(Near(loud[0], std::sqrt(.5f)));
    const auto bad = Gains(1.f, NAN, 0.f);
    assert(bad[0] == 0.f && bad[1] == 0.f);
    const auto bad_side = Gains(1.f, 0.f, INFINITY);
    assert(bad_side[0] == 0.f && bad_side[1] == 0.f);
    // Panning keeps the total power.
    for (float side : {-300.f, -50.f, 0.f, 120.f, 300.f}) {
      const auto g = Gains(1.f, 300.f * 300.f, side);
      const float base = 1.f / (1.f + 300.f * 300.f / (kReference * kReference));
      assert(Near(g[0] * g[0] + g[1] * g[1], base * base, 1e-4f));
    }
  }
  std::puts("mission0 scientist policy: all checks passed");
  return 0;
}
