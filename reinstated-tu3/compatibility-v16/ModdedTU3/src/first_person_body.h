#pragma once
// First-person body: the third-person body is revealed to the local player's
// own first-person camera (visible_holsters.cpp, sub_825A8688). Only the draws
// of that camera's colour passes see edited skin matrices: both arm subtrees
// collapse onto the shoulders and the torso is kept behind the eye. Native
// cover, third person, shadows, other cameras and simulation keep the native
// pose, so nothing persists once first person ends.
#include <cstdint>
#include <vector>

namespace pdz_fp_body {
// Main entity tick (sub_8251B718): ages reveal records.
void Tick();
// Update thread, after the native visibility pass for `player`: forget this
// render frame's reveal before deciding again.
void BeginVisibility(uint8_t* base, uint32_t player);
// Update thread: native visibility hid `model` (player+72) from camera
// `camera` in render frame `frame` and the option revealed it. Recorded only
// when that really is first person (see NativeFirstPerson in the .cpp).
void RecordReveal(uint8_t* base, uint32_t player, uint32_t model, uint32_t camera, uint32_t frame);

// The option is on and the body is currently revealed to the player's own
// first-person camera (a recent reveal record; self_shot.cpp uses it).
bool BodyVisible();

// Render thread scope around one native model draw (sub_82711538). Edits the
// pinned model's render-frame skin matrices only for a recorded first-person
// reveal, and restores the exact native bytes when the draw returns.
class Draw {
public:
  Draw(uint8_t* base, uint32_t model, uint32_t graph, uint32_t frameState);
  ~Draw();
  Draw(const Draw&) = delete;
  Draw& operator=(const Draw&) = delete;
private:
  uint8_t* base_ = nullptr;
  uint32_t block_ = 0;
  std::vector<uint8_t> saved_;
};
}  // namespace pdz_fp_body
