// First-person body policy: per-view arm separation, crouch clearance and the
// draw gate that keeps native cover / third person / shadows untouched.
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <vector>
#include "../src/first_person_body_policy.h"
#include "fixtures/joanna_shortdress_skeleton.inc"

using namespace fp_body_policy;

static bool Near(float a, float b, float tolerance = 1e-3f) { return std::abs(a - b) <= tolerance; }
static bool Near(const Vec3& a, const Vec3& b, float tolerance = 1e-3f) {
  return Near(a[0], b[0], tolerance) && Near(a[1], b[1], tolerance) && Near(a[2], b[2], tolerance);
}
static Mat4 Identity() { Mat4 m{}; m[0] = m[5] = m[10] = m[15] = 1.f; return m; }
static Mat4 Multiply(const Mat4& a, const Mat4& b) {  // row vectors: p * a * b
  Mat4 r{};
  for (int i = 0; i < 4; ++i)
    for (int j = 0; j < 4; ++j)
      for (int k = 0; k < 4; ++k) r[i * 4 + j] += a[i * 4 + k] * b[k * 4 + j];
  return r;
}
static Mat4 YawTranslate(float degrees, const Vec3& t) {
  const float c = std::cos(degrees * 3.14159265f / 180.f), s = std::sin(degrees * 3.14159265f / 180.f);
  Mat4 m = Identity();
  m[0] = c; m[2] = -s; m[8] = s; m[10] = c;
  m[12] = t[0]; m[13] = t[1]; m[14] = t[2];
  return m;
}
static Mat4 Translate(const Vec3& t) { Mat4 m = Identity(); m[12] = t[0]; m[13] = t[1]; m[14] = t[2]; return m; }
// World -> view for a camera at `eye` with yaw/pitch (row vectors, rigid).
static Mat4 View(const Vec3& eye, float yaw, float pitch) {
  const float cy = std::cos(yaw), sy = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch);
  // Camera basis rows (right, up, forward) in world space.
  const Vec3 right{cy, 0.f, -sy}, forward{sy * cp, -sp, cy * cp};
  const Vec3 up{forward[1] * right[2] - forward[2] * right[1], forward[2] * right[0] - forward[0] * right[2],
                forward[0] * right[1] - forward[1] * right[0]};
  Mat4 v = Identity();  // p_view = p_world * R^T + t
  for (int k = 0; k < 3; ++k) { v[k * 4 + 0] = right[k]; v[k * 4 + 1] = up[k]; v[k * 4 + 2] = forward[k]; }
  for (int c = 0; c < 3; ++c) v[12 + c] = -(eye[0] * v[c] + eye[1] * v[4 + c] + eye[2] * v[8 + c]);
  return v;
}
static Skeleton Joanna() {
  Skeleton s;
  s.count = kFixtureJoints;
  for (unsigned j = 0; j < kFixtureJoints; ++j) {
    s.parent[j] = int16_t(kFixture[j].parent);
    s.bind[j] = {kFixture[j].x, kFixture[j].y, kFixture[j].z};
  }
  return s;
}
static unsigned Joint(const char* name) {
  for (unsigned j = 0; j < kFixtureJoints; ++j) if (!std::strcmp(kFixture[j].name, name)) return j;
  assert(false && "joint missing");
  return 0;
}

int main() {
  const Skeleton s = Joanna();
  assert(Humanoid(s));
  // Fixed indices used by the runtime and gore_policy::Root are the named joints.
  assert(Joint("lf_arm") == kLeftArm && Joint("rt_arm") == kRightArm);
  assert(Joint("thorax") == 9 && Joint("neck") == 13 && Joint("head") == 17 && Joint("rt_wrist") == 58);
  for (const auto& sphere : kTorso) assert(sphere.joint < s.count);

  // Arm subtrees: upper arm, elbow, wrist, scaphoid and every finger; never the
  // clavicles, torso, neck or head that the first-person view still shows.
  const auto side = ArmMembership(s);
  unsigned left = 0, right = 0;
  for (unsigned j = 0; j < s.count; ++j) {
    left += side[j] == 1; right += side[j] == 2;
    const char* n = kFixture[j].name;
    const bool arm = !std::strncmp(n, "lf_arm", 6) || !std::strncmp(n, "lf_elbow", 8) ||
                     !std::strncmp(n, "lf_wrist", 8) || !std::strncmp(n, "lf_hand", 7) ||
                     !std::strncmp(n, "lf_scaphoid", 11) || !std::strncmp(n, "lf_thumb", 8) ||
                     !std::strncmp(n, "rt_arm", 6) || !std::strncmp(n, "rt_elbow", 8) ||
                     !std::strncmp(n, "rt_wrist", 8) || !std::strncmp(n, "rt_hand", 7) ||
                     !std::strncmp(n, "rt_scaphoid", 11) || !std::strncmp(n, "rt_thumb", 8);
    assert(arm == (side[j] != 0));
    if (side[j]) assert((side[j] == 1) == (n[0] == 'l'));
  }
  assert(left == 25 && right == 25);
  for (const char* kept : {"lf_shoulder", "rt_shoulder", "thorax", "neck", "head", "lf_breast", "back_mid"})
    assert(side[Joint(kept)] == 0);

  // A skeleton with another layout is rejected, so it is never edited.
  {
    Skeleton other = s; other.parent[kLeftArm] = 9; assert(!Humanoid(other));
    Skeleton mirrored = s; mirrored.bind[kLeftArm][0] = -16.f; assert(!Humanoid(mirrored));
    Skeleton small = s; small.count = 20; assert(!Humanoid(small));
  }

  // Posed skin matrices: a yawed, offset pose (e.g. turning while crouched).
  std::vector<Mat4> skin(s.count, YawTranslate(25.f, {3.f, -40.f, 11.f}));
  skin[Joint("lf_elbow")] = Multiply(skin[Joint("lf_elbow")], Translate({0.f, -9.f, 4.f}));
  const auto native = skin;
  const Vec3 leftPivot = Apply(skin[kLeftArm], s.bind[kLeftArm]);
  const Vec3 rightPivot = Apply(skin[kRightArm], s.bind[kRightArm]);
  auto edited = skin;
  EditForFirstPerson(s, side, edited.data(), 0.f);
  for (unsigned j = 0; j < s.count; ++j) {
    // Any vertex skinned to an arm joint lands on that arm's shoulder pivot.
    for (const Vec3& p : {Vec3{0.f, 0.f, 0.f}, Vec3{70.f, 150.f, -5.f}, s.bind[j]}) {
      const Vec3 q = Apply(edited[j], p);
      if (side[j] == 1) assert(Near(q, leftPivot));
      else if (side[j] == 2) assert(Near(q, rightPivot));
      else assert(Near(q, Apply(native[j], p)));  // torso, legs, neck untouched
    }
    assert(edited[j][15] == native[j][15]);
  }
  // Clearance shift: upper body (arms included) moves back fully, back_low half,
  // pelvis and legs stay planted on the floor and on the native shadow.
  auto shifted = skin;
  EditForFirstPerson(s, side, shifted.data(), 12.5f);
  for (unsigned j = 0; j < s.count; ++j) {
    const Vec3 a = Apply(edited[j], s.bind[j]), b = Apply(shifted[j], s.bind[j]);
    assert(Near(b, {a[0], a[1], a[2] - 12.5f * ShiftWeight(s, j)}));
  }
  for (const char* planted : {"base", "lf_hip", "rt_knee", "lf_foot", "rt_toe_end"})
    assert(ShiftWeight(s, Joint(planted)) == 0.f);
  assert(ShiftWeight(s, Joint("back_low")) == 0.5f);
  for (const char* moved : {"back_mid", "thorax", "neck", "head", "lf_arm", "rt_hand_mid_end", "lf_breast_end"})
    assert(ShiftWeight(s, Joint(moved)) == 1.f);
  for (const auto& sphere : kTorso) assert(ShiftWeight(s, sphere.joint) == 1.f);
  // Body offsets (camera distance + stance; NetShift < 0 moves forward) use the
  // same weights in both directions: the base, pelvis and legs never move,
  // whatever the sliders say (whole-body moves made the camera drift).
  for (float offset : {-20.f, 10.f, 30.f}) {
    auto moved = skin;
    EditForFirstPerson(s, side, moved.data(), NetShift(0.f, offset));
    for (unsigned j = 0; j < s.count; ++j) {
      const Vec3 a = Apply(edited[j], s.bind[j]), b = Apply(moved[j], s.bind[j]);
      assert(Near(b, {a[0], a[1], a[2] + offset * ShiftWeight(s, j)}));
      if (ShiftWeight(s, j) == 0.f) assert(moved[j] == edited[j]);
    }
  }
  assert(NetShift(5.f, 12.f) == -7.f && NetShift(NAN, 3.f) == -3.f && NetShift(2.f, NAN) == 2.f);
  {
    auto bad = skin;  // a non-finite shift never reaches the matrices
    EditForFirstPerson(s, side, bad.data(), NAN);
    for (unsigned j = 0; j < s.count; ++j) assert(bad[j] == edited[j]);
  }

  // Eye recovery: world (yawed body) and view (camera with yaw/pitch).
  {
    const Mat4 world = YawTranslate(-37.f, {1234.f, 56.f, -789.f});
    const Vec3 eyeModel{1.5f, 163.f, 8.f};
    const Vec3 eyeWorld = Apply(world, eyeModel);
    const Mat4 view = View(eyeWorld, 0.7f, -0.9f);
    Vec3 origin{};
    assert(Unapply(view, Vec3{0.f, 0.f, 0.f}, origin) && Near(origin, eyeWorld, 2e-3f));
    Vec3 eye{};
    assert(EyeInModel(world, nullptr, view, eye) && Near(eye, eyeModel, 2e-3f) && PlausibleEye(eye));
    assert(EyeInModel(world, &eyeWorld, view, eye) && Near(eye, eyeModel, 2e-3f));
    Mat4 singular = world; singular[0] = singular[1] = singular[2] = 0.f;
    assert(!EyeInModel(singular, nullptr, view, eye));
    assert(!PlausibleEye({0.f, 500.f, 0.f}) && !PlausibleEye({NAN, 160.f, 0.f}));
  }

  // Standing in the bind pose: the eye sits in front of the head and above the
  // chest, so the body keeps its native position (no forward/back change).
  {
    std::vector<Mat4> rest(s.count, Identity());
    const Vec3 eye = s.bind[Joint("eyeball_left")];
    const Vec3 between{0.f, eye[1], eye[2]};
    assert(TorsoShift(s, rest.data(), between) == 0.f);
    for (float offset : {5.f, 10.f}) assert(TorsoShift(s, rest.data(), between, 0.f, offset) == 0.f);
  }
  // Standing with a body offset, at the standing eye logged in game (log 049):
  // the camera may sink into the neck hole, so the whole offset applies; it
  // never ends up behind the back of the neck, and the chest, back and
  // shoulders always stay in front of it. A negative offset moves the body back.
  {
    std::vector<Mat4> rest(s.count, Identity());
    const Vec3 logged{0.2f, 164.f, 9.f};
    assert(TorsoShift(s, rest.data(), logged) == 0.f);
    for (float offset : {-10.f, 5.f, 10.f}) assert(TorsoShift(s, rest.data(), logged, 0.f, offset) == 0.f);
    const float big = 30.f, need = TorsoShift(s, rest.data(), logged, 0.f, big);
    const float moved = -NetShift(need, big);
    std::printf("standing, offset %.0f cm: upper body moves %.2f cm forward (stops at the back of the neck)\n",
                big, moved);
    assert(need > 0.f && moved > 10.f && moved < big);
    bool stopped = false;
    for (const auto& sphere : kTorso) {
      Vec3 c = s.bind[sphere.joint];
      c[2] += moved;
      const float dx = logged[0] - c[0], dy = logged[1] - c[1];
      const float planar = dx * dx + dy * dy, r2 = sphere.radius * sphere.radius;
      if (planar >= r2) continue;
      const float half = std::sqrt(r2 - planar);
      if (sphere.neck) {
        assert(logged[2] >= c[2] - half - 1e-3f);  // not behind the neck
        stopped |= Near(logged[2], c[2] - half, 1e-2f);
      } else {
        assert(logged[2] >= c[2] + half - 1e-3f);  // in front of the chest
      }
    }
    assert(stopped);
  }
  // Crouched and leaning: the upper body pitches forward over a lowered eye.
  // The camera starts inside the torso; the shift places it in front of every
  // sphere, and applying it leaves no further shift required.
  {
    std::vector<Mat4> crouch(s.count, Identity());
    Mat4 lean = Identity();
    const float a = 0.55f;  // ~31 degrees forward pitch about the hips
    lean[5] = std::cos(a); lean[6] = std::sin(a); lean[9] = -std::sin(a); lean[10] = std::cos(a);
    const Mat4 hips = Translate({0.f, -106.f, 3.f});
    const Mat4 back = Translate({0.f, 66.f, 6.f});
    const Mat4 upper = Multiply(Multiply(hips, lean), back);
    for (unsigned j = 0; j < s.count; ++j)
      if (j != 2 && j != 3 && s.bind[j][1] > 110.f) crouch[j] = upper;
    // Thorax ends near (0,95,22) and the neck near (0,109,32): this eye is
    // inside the chest, as reported when crouching.
    const Vec3 eye{0.f, 105.f, 25.f};
    bool inside = false;
    for (const auto& sphere : kTorso) {
      const Vec3 c = Apply(crouch[sphere.joint], s.bind[sphere.joint]);
      const float d = std::sqrt((eye[0] - c[0]) * (eye[0] - c[0]) + (eye[1] - c[1]) * (eye[1] - c[1]) +
                                (eye[2] - c[2]) * (eye[2] - c[2]));
      inside |= d < sphere.radius;
    }
    assert(inside);
    const float need = TorsoShift(s, crouch.data(), eye);
    std::printf("crouch case: eye inside the chest, body moved back %.2f cm\n", need);
    assert(need > 1.f && need <= kMaxShift);
    auto fixed = crouch;
    EditForFirstPerson(s, side, fixed.data(), need);
    assert(TorsoShift(s, fixed.data(), eye) < 1e-3f);
    for (const auto& sphere : kTorso) {
      const Vec3 c = Apply(fixed[sphere.joint], s.bind[sphere.joint]);
      const float d = std::sqrt((eye[0] - c[0]) * (eye[0] - c[0]) + (eye[1] - c[1]) * (eye[1] - c[1]) +
                                (eye[2] - c[2]) * (eye[2] - c[2]));
      assert(d >= sphere.radius - 1e-3f);
    }
    // Extra clearance (pdz_fp_body_clearance) only ever moves the body further back.
    assert(TorsoShift(s, crouch.data(), eye, 5.f) > need);
    // A body offset never brings the chest, back or shoulders over the crouched
    // eye; the neck may surround it by up to the offset but never block it.
    for (float offset : {-10.f, 10.f, 30.f}) {
      const float with = TorsoShift(s, crouch.data(), eye, 0.f, offset);
      auto moved = crouch;
      EditForFirstPerson(s, side, moved.data(), NetShift(with, offset));
      for (const auto& sphere : kTorso) {
        const Vec3 c = Apply(moved[sphere.joint], s.bind[sphere.joint]);
        const float dx = eye[0] - c[0], dy = eye[1] - c[1];
        const float planar = dx * dx + dy * dy, r2 = sphere.radius * sphere.radius;
        if (planar >= r2) continue;
        const float half = std::sqrt(r2 - planar);
        assert(eye[2] >= c[2] + (sphere.neck ? -half : half) - 1e-3f);
      }
    }
  }
  // Neck allowance: the eye may sit up to `inside` behind a sphere's front
  // surface, never past its back surface; without it the eye stays in front.
  {
    const Vec3 centre{0.f, 160.f, 0.f};
    const float radius = 6.f;
    float inside = 4.f;
    assert(Near(RequiredShift({0.f, 160.f, 1.f}, &centre, &radius, 1), 5.f));
    assert(Near(RequiredShift({0.f, 160.f, 1.f}, &centre, &radius, 1, 0.f, kMaxShift, &inside), 1.f));
    inside = 100.f;
    assert(RequiredShift({0.f, 160.f, 1.f}, &centre, &radius, 1, 0.f, kMaxShift, &inside) == 0.f);
    assert(Near(RequiredShift({0.f, 160.f, -10.f}, &centre, &radius, 1, 0.f, kMaxShift, &inside), 4.f));
    inside = NAN;
    assert(Near(RequiredShift({0.f, 160.f, 1.f}, &centre, &radius, 1, 0.f, kMaxShift, &inside), 5.f));
  }
  // Stance: either hand holding a two-handed weapon (definition+201 == 1).
  assert(StanceOf(1, -1) == kTwoHanded && StanceOf(-1, 1) == kTwoHanded && StanceOf(0, 1) == kTwoHanded);
  assert(StanceOf(0, 0) == kOneHanded && StanceOf(-1, -1) == kOneHanded && StanceOf(0, 2) == kOneHanded);
  // Offsets follow a stance change at a bounded rate; a fresh view starts at the target.
  {
    OffsetBlend blend;
    blend.Reset(10.f);
    assert(blend.value == 10.f);
    assert(Near(blend.Update(-5.f, 0.1f), 10.f - kOffsetPerSecond * 0.1f));
    for (int i = 0; i < 20; ++i) blend.Update(-5.f, 0.1f);
    assert(blend.value == -5.f);
    assert(blend.Update(NAN, 0.1f) == 0.f);
    assert(Near(blend.Update(30.f, 5.f), kOffsetPerSecond * 0.25f));
    blend.Reset(NAN);
    assert(blend.value == 0.f);
  }
  // Large intersections are bounded; invalid inputs never move the body.
  {
    const Vec3 centre{0.f, 140.f, 0.f};
    const float radius = 1000.f;
    assert(RequiredShift({0.f, 140.f, 0.f}, &centre, &radius, 1) == kMaxShift);
    const Vec3 bad{NAN, 0.f, 0.f};
    assert(RequiredShift(bad, &centre, &radius, 1) == 0.f);
    const float none = 5.f;
    assert(RequiredShift({0.f, 200.f, 0.f}, &centre, &none, 1) == 0.f);
  }
  // Smoothing: more clearance at once, less clearance released over time.
  assert(Smooth(0.f, 20.f, 0.016f) == 20.f);
  assert(Near(Smooth(20.f, 0.f, 0.1f), 20.f - kReleasePerSecond * 0.1f));
  assert(Smooth(20.f, 0.f, 5.f) == 0.f);
  assert(Smooth(NAN, 3.f, 0.f) == 3.f && Smooth(3.f, NAN, 0.f) == 3.f);

  // Draw gate. A reveal exists only when native visibility hid the body from
  // its own camera (true first person); cover/third person/rolls never make one.
  {
    Reveal r{7, 0x82E75160u + 512u * 9u, 0x40001000u, 1u, 100u};
    DrawState d;
    d.option = d.scope = d.colour = true;
    d.camera = 1; d.model = r.model; d.definition = r.definition; d.frame = 1; d.tick = 104;
    d.visibility = 1u << (1 * 8 + 1);
    assert(ShouldEdit(r, d));
    auto expect = [&](auto change, bool result) { DrawState x = d; Reveal y = r; change(x, y); assert(ShouldEdit(y, x) == result); };
    expect([](DrawState&, Reveal& y) { y.serial = 0; }, false);              // cover / third person: no reveal
    expect([](DrawState& x, Reveal&) { x.colour = false; }, false);          // shadow pass keeps the full body
    expect([](DrawState& x, Reveal&) { x.camera = 0; }, false);              // another camera (split screen)
    expect([](DrawState& x, Reveal&) { x.scope = false; }, false);           // draw outside the model loops
    expect([](DrawState& x, Reveal&) { x.option = false; }, false);          // option off
    expect([](DrawState& x, Reveal&) { x.model += 512; }, false);            // another character's model
    expect([](DrawState& x, Reveal&) { x.definition ^= 4; }, false);         // pool slot reused
    expect([](DrawState& x, Reveal&) { x.frame = 2; }, false);               // unmatched instance data
    expect([](DrawState& x, Reveal&) { x.visibility = 1u << 1; }, false);    // other buffer's bit only
    expect([](DrawState& x, Reveal&) { x.visibility = 0; }, false);          // body no longer revealed
    expect([](DrawState& x, Reveal&) { x.tick = 100 + kStaleTicks + 1; }, false);  // stale reveal
    expect([](DrawState& x, Reveal&) { x.tick = 100 + kStaleTicks; }, true);
    expect([](DrawState&, Reveal& y) { y.camera = 4; }, false);
  }
  std::puts("PASS: first-person body arm separation, crouch clearance, eye recovery and per-view draw gate");
}
