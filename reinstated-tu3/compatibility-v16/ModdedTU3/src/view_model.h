#pragma once
// First-person view model (hands and held weapon): its own field of view and a
// camera-space position offset (pdz_vm_fov, pdz_vm_offset_x/y/z; math in
// view_model_policy.h). Aim, bullets and other cameras are unchanged.
#include <array>
#include <cstdint>

namespace pdz_view_model {
// Update thread, sub_825B31D0's ADS pose step: the aim-down-sights weight in
// use for `player`'s first-person weapon this frame (offsets fade out with it).
void SetAimWeight(uint32_t player, float weight);

// The pause menu's Extended options are open (`active`): shows the offsets live
// on the frozen frame. The update thread that puts them in the gun's matrix is
// stopped, so the difference since its last update is added to the first-person
// models' world matrices instead (the field of view is read at every draw and
// needs nothing here). Call every UI tick, like PreviewPausedFov.
void PreviewPaused(uint8_t* base, bool active);

// pdz_vm_fov is set (40-120) and differs from the main field of view, so the
// view model draws scaled. (The renderer tracks first-person draws with object
// motion; the pixels are camera-locked for the rest.)
bool FovChanged();

// Render thread scope around one native model draw (sub_82711538, through
// pdz_gore::RenderModel; `caller` is that call's return address). A
// first-person model draws with the pass projection scaled to pdz_vm_fov; the
// native projection is restored when the draw returns. In the game's
// motion-vector pass the model's previous view-projection is scaled to match
// (the sub_8261DB40 hook) and restored by the same scope.
class Draw {
 public:
  Draw(uint8_t* base, uint32_t model, uint32_t frameState, uint32_t caller);
  ~Draw();
  Draw(const Draw&) = delete;
  Draw& operator=(const Draw&) = delete;

 private:
  uint8_t* base_ = nullptr;
  uint32_t model_ = 0;
  bool edited_ = false;
  std::array<uint32_t, 16> saved_{};
};
}  // namespace pdz_view_model
