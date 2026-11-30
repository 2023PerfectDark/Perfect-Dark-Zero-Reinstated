#pragma once
// First-person body: keep the first-person camera with Joanna's animated body
// during an obstacle climb (climb_camera_policy.h explains why they separate).
// Only with pdz_first_person_body on; the body itself is never moved.
#include <cstdint>

namespace pdz_climb_camera {
// After the native pose evaluation (sub_821EB9C8) of `actor`: remember the
// local player's head position (model space) and body rotation.
void CapturePose(uint8_t* base, uint32_t actor);
// Gameplay camera update (sub_82214C48), after the native update and the
// mod's own camera motion. `own_view`: the player's own first-person view (no
// camera offset, no cinematic camera). Moves the camera with the head while
// player+3896 marks a climb, easing in and out.
void Apply(uint8_t* base, uint32_t mode, uint32_t target, float seconds, bool own_view);
}  // namespace pdz_climb_camera
