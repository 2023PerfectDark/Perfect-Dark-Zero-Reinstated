#pragma once
// Pure first-person body policy: no guest memory access, so it is unit tested
// in tests/first_person_body_test.cpp.
//
// Rare skin matrices are row-vector 4x4 matrices (p' = p * M, translation in
// m[12..14]); campaign_gore's HeadPalette and sub_8214CCB0 use the same layout.
// Joint records (skeleton+52, 36 bytes) hold the mesh-space bind position at
// +12 and the parent index at +24. Model space is +Y up, +Z forward, +X left.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace fp_body_policy {
using Vec3 = std::array<float, 3>;
using Mat4 = std::array<float, 16>;

constexpr unsigned kMaxJoints = 256;
// lf_arm / rt_arm: the upper-arm joints below each clavicle (lf/rt_shoulder).
// Their subtrees are the elbows, wrists, scaphoids and fingers (25 joints each).
constexpr unsigned kLeftArm = 18, kRightArm = 21;

// Joint/parent pairs of the 109-joint Rare humanoid skeleton, checked offline
// in every Joanna body (blackleather, adventure, bounty hunter, Carrington,
// short dress, Nightclub short dress) and the MP humans (Jack Dark, Killian,
// urban trooper, Mai Hem, Chandra); gore_policy::Root uses the same arm roots.
// A skeleton that does not match is left completely unedited.
struct JointRule { unsigned joint, parent; };
constexpr std::array<JointRule, 13> kHumanoid{{
    {1, 0}, {4, 1}, {9, 4}, {10, 9}, {11, 9}, {13, 9}, {14, 9}, {15, 9},
    {17, 13}, {18, 11}, {19, 10}, {21, 15}, {22, 14}}};

// Torso and neck volume (centimetres) that the first-person eye must stay
// outside. The head model itself stays hidden in first person. `neck` spheres
// are the neck and its open top (the neck hole): a body offset may put the
// camera inside them, never behind them, since the back of the neck would then
// fill the view. With no offset every sphere keeps the eye in front of it.
struct Sphere { unsigned joint; float radius; bool neck = false; };
constexpr std::array<Sphere, 10> kTorso{{
    {4, 12.f},        // back_mid
    {9, 13.f},        // thorax
    {10, 9.f},        // lf_breast
    {14, 9.f},        // rt_breast
    {19, 5.f},        // lf_breast_end
    {22, 5.f},        // rt_breast_end
    {11, 7.f},        // lf_shoulder (clavicle)
    {15, 7.f},        // rt_shoulder (clavicle)
    {13, 8.f, true},  // neck
    {17, 6.f, true},  // head joint: top of the body's neck geometry
}};
constexpr float kMaxShift = 40.f;            // cm
constexpr float kReleasePerSecond = 80.f;    // cm/s when less clearance is needed

// Body offset: the camera-distance slider plus the slider of the current weapon
// stance. It moves the UPPER body forward (+Z, camera further back) through
// ShiftWeight like the clearance, never the base, pelvis or legs: builds that
// moved the whole body made the game place the body 37-47 cm from the camera
// instead of ~6-9 cm (logs 050/051), while upper-body moves of up to 30 cm left
// the camera in place (logs 049/052).
constexpr float kOffsetMin = -20.f, kOffsetMax = 30.f;  // cm, total
constexpr float kOffsetPerSecond = 60.f;                // cm/s on a stance change

// Weapon stance, picks which offset slider applies. Retail weapon definitions
// carry handedness at +201 (sub_82584350; visible_holsters.cpp): 1 is
// two-handed, 0 one-handed; anything else (no weapon, gadgets) is one-handed.
enum Stance : uint32_t { kOneHanded = 0, kTwoHanded = 1 };
inline Stance StanceOf(int left, int right) {
  return left == 1 || right == 1 ? kTwoHanded : kOneHanded;
}

struct Skeleton {
  unsigned count = 0;
  std::array<int16_t, kMaxJoints> parent{};
  std::array<Vec3, kMaxJoints> bind{};
};

// Update-thread record: native visibility hid `model` from its own camera in
// one simulation buffer and the option revealed it (a true first-person view).
struct Reveal {
  uint32_t serial = 0;  // 0: nothing revealed in this buffer
  uint32_t model = 0, definition = 0, camera = 0, tick = 0;
};
// Render-thread facts about one native model draw.
struct DrawState {
  bool option = false;      // pdz_first_person_body
  bool scope = false;       // inside a native per-camera model loop
  bool colour = false;      // colour pass of that loop, not a shadow pass
  uint32_t camera = 0;      // camera index of the loop
  uint32_t model = 0, definition = 0;
  unsigned frame = 2;       // buffer matched from the pinned instance data
  uint32_t visibility = 0;  // model's visibility word
  uint32_t tick = 0;        // current entity tick
};
constexpr uint32_t kStaleTicks = 30;

// Edit only the revealed model, in the buffer and camera the reveal was made
// for, in a colour pass. Native cover, the third-person camera, rolls and
// cinematics never create a reveal, so they always draw the native pose.
inline bool ShouldEdit(const Reveal& r, const DrawState& d) {
  return d.option && d.scope && d.colour && d.frame <= 1 && r.serial != 0 &&
         r.model != 0 && r.model == d.model && r.definition == d.definition &&
         r.camera < 4 && r.camera == d.camera && d.tick - r.tick <= kStaleTicks &&
         (d.visibility & (1u << (d.frame * 8 + r.camera))) != 0;
}

inline bool Finite(const Vec3& v) {
  return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]);
}

// True when the joint layout is the Rare humanoid one used above.
inline bool Humanoid(const Skeleton& s) {
  if (s.count <= 22 || s.count > kMaxJoints) return false;
  for (const auto& rule : kHumanoid)
    if (s.parent[rule.joint] != int(rule.parent)) return false;
  for (unsigned j = 0; j < s.count; ++j)
    if (!Finite(s.bind[j]) || s.parent[j] >= int(s.count) || s.parent[j] == int(j)) return false;
  // Left arm on +X, right arm on -X, neck above the thorax.
  return s.bind[kLeftArm][0] > 5.f && s.bind[kRightArm][0] < -5.f &&
         s.bind[13][1] > s.bind[9][1];
}

// Which arm subtree each joint belongs to: 0 none, 1 left, 2 right.
inline std::array<uint8_t, kMaxJoints> ArmMembership(const Skeleton& s) {
  std::array<uint8_t, kMaxJoints> side{};
  for (unsigned j = 0; j < s.count; ++j) {
    int ancestor = int(j);
    for (unsigned depth = 0; ancestor >= 0 && depth <= s.count; ++depth) {
      if (ancestor == int(kLeftArm)) { side[j] = 1; break; }
      if (ancestor == int(kRightArm)) { side[j] = 2; break; }
      ancestor = s.parent[unsigned(ancestor)];
    }
  }
  return side;
}

inline Vec3 Apply(const Mat4& m, const Vec3& p) {
  return {p[0] * m[0] + p[1] * m[4] + p[2] * m[8] + m[12],
          p[0] * m[1] + p[1] * m[5] + p[2] * m[9] + m[13],
          p[0] * m[2] + p[1] * m[6] + p[2] * m[10] + m[14]};
}

// Point p with p * M == q for an affine row-vector matrix.
inline bool Unapply(const Mat4& m, const Vec3& q, Vec3& p) {
  const float a = m[0], b = m[1], c = m[2], d = m[4], e = m[5], f = m[6],
              g = m[8], h = m[9], i = m[10];
  const float det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
  if (!std::isfinite(det) || std::abs(det) < 1e-9f) return false;
  const float r0 = q[0] - m[12], r1 = q[1] - m[13], r2 = q[2] - m[14];
  const float k = 1.f / det;
  p = {(r0 * (e * i - f * h) + r1 * (f * g - d * i) + r2 * (d * h - e * g)) * k,
       (r0 * (c * h - b * i) + r1 * (a * i - c * g) + r2 * (b * g - a * h)) * k,
       (r0 * (b * f - c * e) + r1 * (c * d - a * f) + r2 * (a * e - b * d)) * k};
  return Finite(p);
}

// Camera position in model space from the world (model->world) and view
// (world->view) matrices of the same draw.
inline bool EyeInModel(const Mat4& world, const Vec3* eyeWorld, const Mat4& view, Vec3& eye) {
  Vec3 w{};
  if (eyeWorld) w = *eyeWorld;
  else if (!Unapply(view, Vec3{0.f, 0.f, 0.f}, w)) return false;
  return Unapply(world, w, eye);
}

// A first-person eye belongs near the head of the model it views from.
inline bool PlausibleEye(const Vec3& eye) {
  return Finite(eye) && std::abs(eye[0]) < 60.f && eye[1] > 30.f && eye[1] < 230.f &&
         eye[2] > -60.f && eye[2] < 80.f;
}

// Backward (-Z) model shift that leaves the eye outside every torso sphere.
// Moving the body back keeps it behind the camera instead of in front of it.
// `inside[k]` (optional) lets the eye sit that far behind sphere k's front
// surface, at most as far as its back surface.
inline float RequiredShift(const Vec3& eye, const Vec3* centres, const float* radii,
                           size_t count, float clearance = 0.f, float limit = kMaxShift,
                           const float* inside = nullptr) {
  float shift = 0.f;
  for (size_t k = 0; k < count; ++k) {
    if (!Finite(centres[k])) continue;
    const float r = std::max(0.f, radii[k] + clearance);
    const float dx = eye[0] - centres[k][0], dy = eye[1] - centres[k][1],
                dz = eye[2] - centres[k][2];
    const float planar = dx * dx + dy * dy, r2 = r * r;
    if (!(planar < r2)) continue;
    const float half = std::sqrt(r2 - planar);
    const float allow = inside && std::isfinite(inside[k]) ? std::clamp(inside[k], 0.f, 2.f * half) : 0.f;
    shift = std::max(shift, half - allow - dz);
  }
  if (!std::isfinite(shift)) return 0.f;
  return std::clamp(shift, 0.f, limit);
}

// Apply more clearance immediately; release it at a bounded rate so standing up
// does not snap the body forward.
inline float Smooth(float previous, float required, float seconds,
                    float release = kReleasePerSecond) {
  if (!std::isfinite(previous)) previous = 0.f;
  if (!std::isfinite(required)) required = 0.f;
  if (!std::isfinite(seconds)) seconds = 0.f;
  seconds = std::clamp(seconds, 0.f, 0.25f);
  return std::max(required, previous - release * seconds);
}

// Shift the torso spheres of one frame's skin matrices require, with the upper
// body already moved `offset` cm forward (every sphere is in the fully moved
// part). A positive offset may sink the camera that far into the neck spheres;
// the chest, back and shoulders always stay in front of it, so crouching with
// an offset still keeps the camera out of the torso.
inline float TorsoShift(const Skeleton& s, const Mat4* skin, const Vec3& eye,
                        float clearance = 0.f, float offset = 0.f) {
  if (!std::isfinite(offset)) offset = 0.f;
  std::array<Vec3, kTorso.size()> centres{};
  std::array<float, kTorso.size()> radii{}, inside{};
  for (size_t k = 0; k < kTorso.size(); ++k) {
    const auto joint = kTorso[k].joint;
    centres[k] = joint < s.count ? Apply(skin[joint], s.bind[joint])
                                 : Vec3{NAN, NAN, NAN};
    centres[k][2] += offset;
    radii[k] = kTorso[k].radius;
    inside[k] = kTorso[k].neck ? std::max(offset, 0.f) : 0.f;
  }
  return RequiredShift(eye, centres.data(), radii.data(), centres.size(), clearance,
                       kMaxShift + std::max(offset, 0.f), inside.data());
}

// Net upper-body move for EditForFirstPerson (positive back, negative forward):
// the offset moves it forward, the clearance computed with that offset moves it
// back as far as the torso needs.
inline float NetShift(float clearance, float offset) {
  if (!std::isfinite(clearance)) clearance = 0.f;
  if (!std::isfinite(offset)) offset = 0.f;
  return clearance - offset;
}

// Offset in use: follows the sliders of the current stance at a bounded rate,
// so switching between a pistol and a rifle does not snap the body.
struct OffsetBlend {
  float value = 0.f;
  float Update(float target, float seconds) {
    if (!std::isfinite(target)) target = 0.f;
    if (!std::isfinite(value)) value = target;
    if (!std::isfinite(seconds)) seconds = 0.f;
    const float step = kOffsetPerSecond * std::clamp(seconds, 0.f, 0.25f);
    value += std::clamp(target - value, -step, step);
    return value;
  }
  void Reset(float target) { value = std::isfinite(target) ? target : 0.f; }
};

constexpr unsigned kBackLow = 1, kBackMid = 4;
// Fraction of the clearance shift each joint takes: the upper body (back_mid
// and everything above it, arms included) moves fully, back_low half, and the
// pelvis and legs stay put so the feet keep matching the floor and the native
// shadow. The torso spheres all sit in the fully shifted part.
inline float ShiftWeight(const Skeleton& s, unsigned joint) {
  if (joint == kBackLow) return 0.5f;
  int ancestor = int(joint);
  for (unsigned depth = 0; ancestor >= 0 && depth <= s.count; ++depth) {
    if (ancestor == int(kBackMid)) return 1.f;
    ancestor = s.parent[unsigned(ancestor)];
  }
  return 0.f;
}

// First-person edit of one frame's skin matrices: both arm subtrees collapse
// onto their own upper-arm pivots, then the upper body moves back by `shift`
// (forward when negative: NetShift with a body offset). The base, pelvis and
// legs never move. Only the copy used for this draw is changed; callers
// restore native data.
inline void EditForFirstPerson(const Skeleton& s, const std::array<uint8_t, kMaxJoints>& side,
                               Mat4* skin, float shift) {
  if (!std::isfinite(shift)) shift = 0.f;
  std::array<Vec3, 3> pivot{};
  pivot[1] = Apply(skin[kLeftArm], s.bind[kLeftArm]);
  pivot[2] = Apply(skin[kRightArm], s.bind[kRightArm]);
  for (unsigned j = 0; j < s.count; ++j) {
    auto& m = skin[j];
    if (side[j] && Finite(pivot[side[j]])) {
      for (unsigned k = 0; k < 12; ++k) m[k] = 0.f;
      m[12] = pivot[side[j]][0];
      m[13] = pivot[side[j]][1];
      m[14] = pivot[side[j]][2];
    }
    if (shift != 0.f) m[14] -= shift * ShiftWeight(s, j);
  }
}
}  // namespace fp_body_policy
