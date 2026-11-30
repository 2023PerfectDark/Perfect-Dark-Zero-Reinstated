#pragma once
// Pure climb camera math (no guest memory access; tests/climb_camera_test.cpp).
//
// During an obstacle climb (player+3896 set; sub_824FC280) the first-person
// camera is the player position plus a fixed eye height on a scripted ease,
// while the drawn body plays the vault animation, so the two separate. The
// camera is moved by how far Joanna's head moved in model space since just
// before the climb, turned into world space by the body's rotation. The body
// itself is never moved (whole-body moves make the game re-place it).
#include <algorithm>
#include <array>
#include <cmath>

namespace climb_policy {
using Vec3 = std::array<float, 3>;
using Rotation = std::array<float, 9>;  // body world matrix rows 0-2

constexpr float kBlendSeconds = 0.15f;  // ease in/out at the climb's start and end
constexpr float kMaxMove = 90.f;        // cm; longer moves are cut to this length

// Weight of the head follow: towards 1 while climbing, 0 otherwise, linearly
// over kBlendSeconds.
inline float Blend(float weight, bool climbing, float seconds) {
  if (!std::isfinite(weight)) weight = 0.f;
  if (!std::isfinite(seconds) || seconds < 0.f) seconds = 0.f;
  const float step = std::min(seconds, 0.25f) / kBlendSeconds;
  return std::clamp(climbing ? weight + step : weight - step, 0.f, 1.f);
}

// World-space camera move for the head's model-space movement head - start.
inline Vec3 CameraMove(const Vec3& head, const Vec3& start, const Rotation& rotation, float weight) {
  Vec3 move{};
  if (!std::isfinite(weight) || weight <= 0.f) return move;
  weight = std::min(weight, 1.f);
  for (int axis = 0; axis < 3; ++axis) {
    const float delta = (head[axis] - start[axis]) * weight;
    if (!std::isfinite(delta)) return {};
    for (int k = 0; k < 3; ++k) move[k] += delta * rotation[axis * 3 + k];
  }
  const float length = std::sqrt(move[0] * move[0] + move[1] * move[1] + move[2] * move[2]);
  if (!std::isfinite(length)) return {};
  if (length > kMaxMove)
    for (auto& v : move) v *= kMaxMove / length;
  return move;
}
}  // namespace climb_policy
