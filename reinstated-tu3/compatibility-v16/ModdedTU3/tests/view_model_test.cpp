// View model FOV and offset math (src/view_model_policy.h) and the climb
// camera math (src/climb_camera_policy.h).
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "../src/view_model_policy.h"
#include "../src/climb_camera_policy.h"

using vm_policy::Mat4;
using vm_policy::Vec3;

static bool Near(float a, float b, float tolerance = 1e-4f) { return std::abs(a - b) <= tolerance; }
static Mat4 Identity() { Mat4 m{}; m[0] = m[5] = m[10] = m[15] = 1.f; return m; }

// Row-vector D3D-style perspective (clip = p * P) with an upscaler jitter in
// row 2, and its column-vector (transposed) layout.
static Mat4 Perspective(float fov_degrees, float aspect, float jitter_x, float jitter_y) {
  const float y = 1.f / std::tan(fov_degrees * 3.14159265f / 360.f), x = y / aspect;
  const float near = 5.f, far = 500000.f;
  Mat4 p{};
  p[0] = x; p[5] = y;
  p[8] = jitter_x; p[9] = jitter_y; p[10] = far / (far - near); p[11] = 1.f;
  p[14] = -near * far / (far - near);
  return p;
}
static Mat4 Transposed(const Mat4& m) {
  Mat4 t{};
  for (int r = 0; r < 4; ++r)
    for (int c = 0; c < 4; ++c) t[c * 4 + r] = m[r * 4 + c];
  return t;
}
static void ClipRow(const Mat4& p, const Vec3& v, float out[4]) {
  for (int c = 0; c < 4; ++c) out[c] = v[0] * p[c] + v[1] * p[4 + c] + v[2] * p[8 + c] + p[12 + c];
}
static void ClipColumn(const Mat4& p, const Vec3& v, float out[4]) {
  for (int r = 0; r < 4; ++r) out[r] = p[r * 4] * v[0] + p[r * 4 + 1] * v[1] + p[r * 4 + 2] * v[2] + p[r * 4 + 3];
}

int main() {
  using namespace vm_policy;
  assert(FovScale(58.f, 58.f) == 1.f);
  assert(Near(FovScale(90.f, 60.f), 1.f / std::tan(3.14159265f / 6.f)));
  assert(FovScale(60.f, 90.f) < 1.f && FovScale(NAN, 60.f) == 1.f && FovScale(60.f, 0.f) == 1.f);

  // Scaling the projection's 2x2 block draws exactly what a projection with
  // the view model FOV draws, in either matrix layout, with the jitter kept.
  const float world_fov = 102.f, view_model_fov = 70.f, aspect = 16.f / 9.f;
  const float scale = FovScale(world_fov, view_model_fov);
  const Vec3 points[] = {{3.f, -2.f, 25.f}, {-6.f, 4.f, 40.f}, {0.f, 0.f, 30.f}};
  for (bool column : {false, true}) {
    Mat4 edited = Perspective(world_fov, aspect, 0.0007f, -0.0004f);
    Mat4 wanted = Perspective(view_model_fov, aspect, 0.0007f, -0.0004f);
    if (column) { edited = Transposed(edited); wanted = Transposed(wanted); }
    const Mat4 native = edited;
    ScaleProjection(edited, scale);
    for (const Vec3& p : points) {
      float a[4], b[4];
      if (column) { ClipColumn(edited, p, a); ClipColumn(wanted, p, b); }
      else { ClipRow(edited, p, a); ClipRow(wanted, p, b); }
      assert(Near(a[0] / a[3], b[0] / b[3]) && Near(a[1] / a[3], b[1] / b[3]));
      assert(Near(a[2], b[2]) && Near(a[3], b[3]));  // depth unchanged
    }
    for (int i = 0; i < 16; ++i)  // only the 2x2 block changes (not jitter/depth)
      if (i != 0 && i != 1 && i != 4 && i != 5) assert(edited[i] == native[i]);
  }
  {  // The screen centre (where the sights line up) stays at the centre.
    Mat4 p = Perspective(world_fov, aspect, 0.f, 0.f);
    ScaleProjection(p, scale);
    float c[4];
    ClipRow(p, {0.f, 0.f, 50.f}, c);
    assert(Near(c[0], 0.f) && Near(c[1], 0.f));
    Mat4 q = Perspective(world_fov, aspect, 0.f, 0.f);
    const Mat4 before = q;
    ScaleProjection(q, NAN);
    ScaleProjection(q, -2.f);
    assert(std::memcmp(q.data(), before.data(), sizeof q) == 0);
  }

  // The motion-vector pass: scaling a whole previous view-projection (V * P,
  // and V * P * a texture-space bias) must draw what scaling P draws, so the
  // gun's previous position matches its current one (no false velocity).
  {
    // Orthonormal view rotations (camera turned and rolled), with translation.
    const float turn[3] = {0.4f, -0.9f, 1.7f}, tilt = 0.31f;
    for (int variant = 0; variant < 3; ++variant) {
      const float cy = std::cos(turn[variant]), sy = std::sin(turn[variant]);
      const float cx = std::cos(tilt * (variant + 1)), sx = std::sin(tilt * (variant + 1));
      Mat4 view = Identity();  // row-vector world -> view (rotation, then translation)
      const float rx[3] = {cy, sy * sx, -sy * cx}, ry[3] = {0.f, cx, sx}, rz[3] = {sy, -cy * sx, cy * cx};
      for (int c = 0; c < 3; ++c) { view[c] = rx[c]; view[4 + c] = ry[c]; view[8 + c] = rz[c]; }
      // World-to-view rows: transpose so clip = point * view * projection.
      Mat4 rotation = Identity();
      for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) rotation[r * 4 + c] = view[c * 4 + r];
      rotation[12] = 12.f; rotation[13] = -5.f; rotation[14] = 30.f;
      const auto multiply = [](const Mat4& a, const Mat4& b) {
        Mat4 o{};
        for (int r = 0; r < 4; ++r) for (int c = 0; c < 4; ++c)
          for (int k = 0; k < 4; ++k) o[r * 4 + c] += a[r * 4 + k] * b[k * 4 + c];
        return o;
      };
      const Mat4 projection = Perspective(world_fov, aspect, 0.0007f, -0.0004f);
      Mat4 edited = projection;
      ScaleProjection(edited, scale);
      Mat4 bias = Identity();  // texture space: x' = x/2 + w/2, y' = -y/2 + w/2
      bias[0] = .5f; bias[5] = -.5f; bias[12] = .5f; bias[13] = .5f;
      for (bool texture : {false, true}) {
        Mat4 actual = multiply(rotation, projection);
        Mat4 wanted = multiply(rotation, edited);
        if (texture) { actual = multiply(actual, bias); wanted = multiply(wanted, bias); }
        ScaleClip(actual, scale);
        for (const Vec3& p : points) {
          float a[4], b[4];
          ClipRow(actual, p, a); ClipRow(wanted, p, b);
          for (int c = 0; c < 4; ++c) assert(Near(a[c], b[c], 1e-3f * (1.f + std::abs(b[c]))));
        }
        // Depth and w columns are untouched (clip z, w of the scaled current).
        Mat4 native = multiply(rotation, projection);
        if (texture) native = multiply(native, bias);
        for (int row = 0; row < 4; ++row) {
          assert(actual[row * 4 + 2] == native[row * 4 + 2] && actual[row * 4 + 3] == native[row * 4 + 3]);
        }
      }
      // Identity-like cases and bad scales leave the matrix alone.
      Mat4 kept = multiply(rotation, projection), same = kept;
      ScaleClip(same, NAN); ScaleClip(same, 0.f); ScaleClip(same, -1.f);
      assert(std::memcmp(same.data(), kept.data(), sizeof kept) == 0);
      Mat4 one = kept;
      ScaleClip(one, 1.f);
      for (int i = 0; i < 16; ++i) assert(Near(one[i], kept[i], 1e-3f));
    }
    Mat4 orthographic = Identity();  // no w direction: plain scaling
    orthographic[0] = 2.f; orthographic[5] = 3.f;
    ScaleClip(orthographic, 1.5f);
    assert(Near(orthographic[0], 3.f) && Near(orthographic[5], 4.5f));
    // A gadget screen: scaling its world * view matrix equals drawing it with the
    // scaled (off-centre) projection.
    {
      Mat4 placed{.6f, .64f, -.48f, 0, -.8f, .48f, -.36f, 0, 0, .6f, .8f, 0, 12.f, -20.f, 35.f, 1.f};
      Mat4 proj{.58f, 0, 0, 0, 0, 1.03f, 0, 0, .004f, -.003f, 1.f, 1.f, 0, 0, -5.f, 0};
      const auto apply = [](const std::array<float, 4>& p, const Mat4& m) {
        std::array<float, 4> out{};
        for (int c = 0; c < 4; ++c)
          for (int row = 0; row < 4; ++row) out[c] += p[row] * m[row * 4 + c];
        return out;
      };
      for (const float k : {.5f, 1.283f, 4.633f}) {
        Mat4 screen = placed, gadget = proj;
        ScaleClip(screen, k);
        ScaleProjection(gadget, k);
        for (const std::array<float, 4> p : {std::array<float, 4>{0, 0, 0, 1}, {3, 1, -2, 1}, {-7, 4, 5, 1}}) {
          const auto a = apply(apply(p, screen), proj), b = apply(apply(p, placed), gadget);
          for (int c = 0; c < 4; ++c) assert(std::abs(a[c] - b[c]) < 1e-3f);
        }
      }
    }
    // The saved elements are exactly the ones ScaleClip changes.
    Mat4 changed = Perspective(world_fov, aspect, 0.001f, 0.001f);
    const Mat4 before = changed;
    ScaleClip(changed, scale);
    for (int i = 0; i < 16; ++i) {
      bool listed = false;
      for (int element : kClipColumns) listed = listed || element == i;
      if (!listed) assert(changed[i] == before[i]);
    }
  }

  // Offsets: right is -camera X (camera-local +X is left), up +Y, forward +Z;
  // they fade out with the aim-down-sights weight.
  {
    Mat4 camera = Identity();  // turned 90 degrees: local +Z (forward) is world +X
    camera[0] = 0.f; camera[2] = -1.f;   // local +X (left) -> world -Z
    camera[8] = 1.f; camera[10] = 0.f;   // local +Z (forward) -> world +X
    const Vec3 right = CameraOffset(camera, {2.f, 0.f, 0.f}, 0.f);
    assert(Near(right[0], 0.f) && Near(right[1], 0.f) && Near(right[2], 2.f));
    const Vec3 up = CameraOffset(camera, {0.f, 3.f, 0.f}, 0.f);
    assert(Near(up[1], 3.f) && Near(up[0], 0.f) && Near(up[2], 0.f));
    const Vec3 forward = CameraOffset(camera, {0.f, 0.f, 4.f}, 0.f);
    assert(Near(forward[0], 4.f) && Near(forward[2], 0.f));
    const Vec3 half = CameraOffset(camera, {0.f, 0.f, 4.f}, 0.5f);
    assert(Near(half[0], 2.f));
    const Vec3 aimed = CameraOffset(camera, {5.f, 5.f, 5.f}, 1.f);
    assert(aimed[0] == 0.f && aimed[1] == 0.f && aimed[2] == 0.f);
    Mat4 scaled = camera;  // a scaled camera matrix still moves by centimetres
    for (int k = 0; k < 12; ++k) scaled[k] *= 3.f;
    const Vec3 same = CameraOffset(scaled, {0.f, 0.f, 4.f}, 0.f);
    assert(Near(same[0], 4.f));
    const Vec3 bad = CameraOffset(camera, {NAN, 0.f, 0.f}, NAN);
    assert(bad[0] == 0.f && bad[1] == 0.f && bad[2] == 0.f);
  }

  // Paused preview: the models near the eye move by the difference of two
  // offsets, which is the offset of the difference (camera-space offsets are
  // linear, faded by the same aim weight).
  {
    Mat4 camera = Identity();
    camera[0] = 0.8f; camera[2] = -0.6f; camera[8] = 0.6f; camera[10] = 0.8f;  // turned around Y
    camera[5] = 0.9f; camera[6] = 0.1f;  // slightly tilted (not orthonormal on purpose)
    const Vec3 from{1.5f, -2.f, 3.f}, to{-4.f, 0.5f, 3.f};
    const Vec3 change{to[0] - from[0], to[1] - from[1], to[2] - from[2]};
    for (const float aim : {0.f, 0.25f, 1.f}) {
      const Vec3 a = CameraOffset(camera, to, aim), b = CameraOffset(camera, from, aim);
      const Vec3 move = CameraOffset(camera, change, aim);
      for (int k = 0; k < 3; ++k) assert(Near(move[k], a[k] - b[k], 1e-4f));
    }
    const Vec3 still = CameraOffset(camera, change, 1.f);  // aiming down sights: nothing moves
    for (int k = 0; k < 3; ++k) assert(still[k] == 0.f);
    const Vec3 eye{10.f, 160.f, -20.f};
    assert(vm_policy::Near(eye, eye, 300.f));
    assert(vm_policy::Near(eye, {10.f, 160.f, 279.f}, 300.f) && !vm_policy::Near(eye, {10.f, 160.f, 300.f}, 300.f));
    assert(vm_policy::Near(eye, {310.f, 160.f, -20.f}, 300.f) && !vm_policy::Near(eye, {311.f, 160.f, -20.f}, 300.f));
    assert(!vm_policy::Near(eye, {NAN, 160.f, -20.f}, 300.f) && !vm_policy::Near(eye, {10.f, INFINITY, -20.f}, 300.f));
  }

  // Climb camera: eases in and out, follows the head's model-space movement
  // through the body rotation, and caps long moves.
  {
    using namespace climb_policy;
    float w = 0.f;
    for (int i = 0; i < 3; ++i) w = Blend(w, true, kBlendSeconds / 3.f);
    assert(Near(w, 1.f, 1e-5f));
    assert(Blend(1.f, true, 0.1f) == 1.f);
    w = Blend(1.f, false, kBlendSeconds / 2.f);
    assert(Near(w, 0.5f, 1e-5f));
    assert(Blend(0.f, false, 1.f) == 0.f && Blend(NAN, true, NAN) == 0.f);
    const Rotation turned{0.f, 0.f, -1.f, 0.f, 1.f, 0.f, 1.f, 0.f, 0.f};  // model +Z -> world +X
    const Vec3 start{0.f, 163.f, -2.f}, head{0.f, 140.f, 18.f};  // head dips 23 cm, leans 20 cm forward
    const Vec3 full = CameraMove(head, start, turned, 1.f);
    assert(Near(full[0], 20.f) && Near(full[1], -23.f) && Near(full[2], 0.f));
    const Vec3 eased = CameraMove(head, start, turned, 0.5f);
    assert(Near(eased[0], 10.f) && Near(eased[1], -11.5f));
    const Vec3 none = CameraMove(head, start, turned, 0.f);
    assert(none[0] == 0.f && none[1] == 0.f && none[2] == 0.f);
    const Vec3 far = CameraMove({0.f, 400.f, 0.f}, {0.f, 0.f, 0.f}, turned, 1.f);
    assert(Near(std::sqrt(far[0] * far[0] + far[1] * far[1] + far[2] * far[2]), kMaxMove, 1e-3f));
    const Vec3 broken = CameraMove({NAN, 0.f, 0.f}, start, turned, 1.f);
    assert(broken[0] == 0.f && broken[1] == 0.f && broken[2] == 0.f);
  }
  std::puts("PASS: view model FOV/offsets and climb camera math");
}
