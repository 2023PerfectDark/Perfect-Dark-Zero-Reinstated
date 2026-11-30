#pragma once
// Pure decisions for the Mission 0 (DataCore) left-behind line
// (mission0_scientist.cpp; tests/mission0_scientist_test.cpp).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string>

namespace mission0_policy {
// Lift A states (DP_Lift update sub_825A0350): 1 idle at the start, 7 doors
// closing there, 2 moving away from it; 4 arriving and 0 idle at the far end;
// 5/3/6 the way back.
constexpr int kAtStart = 1, kClosingAtStart = 7, kLeavingStart = 2, kArriving = 4, kAtFarEnd = 0;
// Pressing A on the lift (its use handler sub_825A0790) or its other start
// paths turn state 1 into 7: in state 1 the press starts a ride away from the
// start, where the scientists wait. In state 0 it only calls the lift back.
inline bool PressStartsRide(int state) { return state == kAtStart; }
// The lift starts moving away from the start: the fallback when a ride began
// without a start function the hooks saw.
inline bool Departing(int previous, int state) {
  return state == kLeavingStart && (previous == kClosingAtStart || previous == kAtStart);
}
// The ride from the start is over (arriving, at the far end or on the way
// back): the next ride from the start can be judged.
inline bool RideOver(int state) {
  return state != kAtStart && state != kClosingAtStart && state != kLeavingStart;
}

// A scientist farther than this from Joanna was not waiting at the lift (30 m).
constexpr float kNearby = 3000.f;

struct Scientist {
  bool alive = false;     // living and not knocked out
  bool aboard = false;    // the lift is its parent ([actor+92])
  bool sci1 = false;      // Scientist 1 voice: the clip's own voice
  float distance2 = 0.f;  // squared distance to Joanna (NaN when unknown)
};
enum class Decision {
  kSpeak,            // yell; the attempt's line is used
  kScientistAboard,  // Joanna brought one along: no line this attempt
  kJoannaNotAboard,  // someone else's ride: wait for Joanna's
  kNoneNearby,       // nobody living waits at the lift: wait for a later ride
};
struct Result {
  Decision decision;
  int speaker = -1;
};
// The attempt has one opportunity: a ride Joanna takes from the start with a
// living scientist waiting there or aboard.
inline bool Settles(Decision decision) {
  return decision == Decision::kSpeak || decision == Decision::kScientistAboard;
}

// Joanna rides away and no living scientist is aboard: the living scientist
// left at the lift speaks, a Scientist 1 voice first, then the nearest. Dead
// or knocked-out scientists neither stop the line nor speak it.
inline Result Decide(bool joanna_aboard, const Scientist* scientists, size_t count) {
  if (!joanna_aboard) return {Decision::kJoannaNotAboard};
  int best = -1;
  for (size_t i = 0; i < count; ++i) {
    const auto& s = scientists[i];
    if (!s.alive) continue;
    if (s.aboard) return {Decision::kScientistAboard};
    if (!(s.distance2 <= kNearby * kNearby)) continue;  // also rejects NaN
    if (best < 0) { best = int(i); continue; }
    const auto& b = scientists[size_t(best)];
    if (s.sci1 != b.sci1 ? s.sci1 : s.distance2 < b.distance2) best = int(i);
  }
  if (best < 0) return {Decision::kNoneNearby};
  return {Decision::kSpeak, best};
}
inline const char* Name(Decision decision) {
  switch (decision) {
    case Decision::kSpeak: return "speak";
    case Decision::kScientistAboard: return "scientist aboard";
    case Decision::kJoannaNotAboard: return "Joanna not aboard";
    case Decision::kNoneNearby: return "no living scientist at the lift";
  }
  return "?";
}

// Voice language folders, the pdz_dub_language order (death_voice.cpp).
constexpr const char* kLanguages[] = {"english", "german", "japanese", "latam", "spanish", "french", "italian"};
inline const char* LanguageFolder(int dub) { return kLanguages[std::clamp(dub, 0, 6)]; }
// Clip files under the asset root, best first: the dub language, English,
// then the single English file earlier builds shipped.
inline std::array<std::string, 3> ClipPaths(int dub) {
  return {std::string("mod_assets/mission0/") + LanguageFolder(dub) + "/scientist-elevator.wav",
          "mod_assets/mission0/english/scientist-elevator.wav",
          "mod_assets/mission0/scientist-elevator.wav"};
}

// Stereo gains: the game's voice volume, softened with distance but never
// below kFloor of it (a shout carries), and panned equal-power along the
// camera's right axis like the death voices (`side` = offset . right).
constexpr float kReference = 1500.f, kFloor = 0.35f;
inline std::array<float, 2> Gains(float volume, float distance2, float side) {
  if (!std::isfinite(volume) || !std::isfinite(distance2) || !std::isfinite(side)) return {0.f, 0.f};
  volume = std::clamp(volume, 0.f, 1.f);
  distance2 = std::max(0.f, distance2);
  const float pan = std::clamp(side / std::max(100.f, std::sqrt(distance2)), -1.f, 1.f);
  const float gain = volume * std::max(kFloor, 1.f / (1.f + distance2 / (kReference * kReference)));
  return {gain * std::sqrt((1.f - pan) * .5f), gain * std::sqrt((1.f + pan) * .5f)};
}
}  // namespace mission0_policy
