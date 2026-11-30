#pragma once
// Pure view model math (no guest memory access; tests/view_model_test.cpp).
//
// The first-person hands and gun draw with the world's own view and
// projection: sub_8261D310 sets both globals and every draw re-reads them. A
// separate view model field of view is therefore emulated per draw, by
// scaling the projection's upper-left 2x2 block. That block maps view-space
// x/y to clip x/y in row- and column-major layouts alike, and leaves depth,
// off-centre and upscaler jitter terms untouched. The screen centre, where the
// sights line up, stays put.
#include <algorithm>
#include <array>
#include <cmath>

namespace vm_policy {
using Vec3 = std::array<float, 3>;
using Mat4 = std::array<float, 16>;

// Scale for clip x/y that draws at `view_model_fov` what the scene draws at
// `world_fov` (full angles in degrees, on the same axis). 1 when either is
// outside (1, 179) degrees.
inline float FovScale(float world_fov, float view_model_fov) {
  if (!(world_fov > 1.f && world_fov < 179.f && view_model_fov > 1.f && view_model_fov < 179.f))
    return 1.f;
  constexpr float kHalfDegree = 3.14159265f / 360.f;
  const float scale = std::tan(world_fov * kHalfDegree) / std::tan(view_model_fov * kHalfDegree);
  return std::isfinite(scale) && scale > 0.f ? scale : 1.f;
}

inline void ScaleProjection(Mat4& projection, float scale) {
  if (!std::isfinite(scale) || scale <= 0.f) return;
  for (int element : {0, 1, 4, 5}) projection[element] *= scale;
}

// Elements of a row-vector view-projection (clip = point * M) that make clip x
// and y: columns 0 and 1 of every row.
inline constexpr std::array<int, 8> kClipColumns{0, 1, 4, 5, 8, 9, 12, 13};

// ScaleProjection for a combined view-projection matrix: scales clip x/y about
// the principal point, i.e. x' = k*(x - ox*w) + ox*w, where ox*w is the
// projection's off-centre (jitter) part or a texture-space bias of the product
// (the part of the x column along the w column; view rotations are
// orthonormal, so the dot product separates them). ScaleProjection leaves the
// same part unscaled, so a previous view-projection scaled this way matches
// the scaled projection exactly.
inline void ScaleClip(Mat4& m, float scale) {
  if (!std::isfinite(scale) || scale <= 0.f) return;
  const float length = m[3] * m[3] + m[7] * m[7] + m[11] * m[11];
  for (int c : {0, 1}) {
    float offset = length > 1e-12f ? (m[c] * m[3] + m[4 + c] * m[7] + m[8 + c] * m[11]) / length : 0.f;
    if (!std::isfinite(offset)) offset = 0.f;
    for (int row = 0; row < 4; ++row) {
      float& element = m[row * 4 + c];
      const float w = offset * m[row * 4 + 3];
      element = scale * (element - w) + w;
    }
  }
}

// Whether two points are within `reach` of each other; false for anything not
// finite.
inline bool Near(const Vec3& a, const Vec3& b, float reach) {
  float square = 0.f;
  for (int axis = 0; axis < 3; ++axis) {
    const float d = a[axis] - b[axis];
    square += d * d;
  }
  return std::isfinite(square) && square <= reach * reach;
}

// View model position offset in world space. `offset` is (right, up, forward)
// in centimetres; `camera` is the camera's row-vector world matrix, rows 0-2
// its local x, y, z axes. Camera-local +X is the camera's left, as in
// Joanna's model space (+X left, +Y up, +Z forward), so right is -row 0. The
// offset fades out with the aim-down-sights weight so the sights line up.
inline Vec3 CameraOffset(const Mat4& camera, const Vec3& offset, float aim) {
  if (!std::isfinite(aim)) aim = 0.f;
  const float keep = 1.f - std::clamp(aim, 0.f, 1.f);
  constexpr float kSign[3] = {-1.f, 1.f, 1.f};
  Vec3 out{};
  for (int axis = 0; axis < 3; ++axis) {
    if (!std::isfinite(offset[axis])) continue;
    const float x = camera[axis * 4], y = camera[axis * 4 + 1], z = camera[axis * 4 + 2];
    const float length = std::sqrt(x * x + y * y + z * z);
    if (!std::isfinite(length) || length < 1e-6f) continue;
    const float amount = offset[axis] * kSign[axis] * keep / length;
    out[0] += amount * x;
    out[1] += amount * y;
    out[2] += amount * z;
  }
  return out;
}
}  // namespace vm_policy
