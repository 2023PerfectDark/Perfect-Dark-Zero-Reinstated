#pragma once
// Pure DK Mode decisions and math (dk_mode.cpp; tests/dk_mode_test.cpp).
// Rare skin matrices are row-vector 4x4 matrices in model space relative to
// the bind pose: a joint sits at bind * K, translation in m[12..14]. The
// 109-joint humanoid layout and its check come from first_person_body_policy.h.
#include "first_person_body_policy.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace dk_policy {
using fp_body_policy::kMaxJoints;
using fp_body_policy::Mat4;
using fp_body_policy::Skeleton;
using fp_body_policy::Vec3;

// Proportions. A head bigger by kHeadScale, grown from part way up the neck so
// the chin stays off the chest; hands (and the guns they hold) kReach further
// out from the chest and kReach bigger, the arms stretched to reach them.
constexpr float kHeadScale = 1.9f;
constexpr float kHeadPivot = 0.5f;  // from the neck (13) towards the head joint (17)
constexpr float kReach = 1.6f;

// Joints: neck 13, head 17 (the face, jaw and eyes are its subtree); arms
// lf_arm 18 -> lf_elbow 34 -> lf_wrist 53 and rt_arm 21 -> rt_elbow 39 -> rt_wrist 58.
constexpr unsigned kNeck = 13, kHead = 17;
constexpr unsigned kUpper[2] = {18, 21}, kElbow[2] = {34, 39}, kWrist[2] = {53, 58};

enum Part : uint8_t { kNone = 0, kHeadPart, kUpperArm, kForearm, kHand };
struct Layout {
  bool head = false, arms = false;
  std::array<uint8_t, kMaxJoints> part{};  // Part
  std::array<uint8_t, kMaxJoints> side{};  // 0 left, 1 right (arm parts)
};

// Each joint's part, by the nearest listed joint at or above it. Only the
// humanoid layout is edited; arms only with the expected arm chains.
inline Layout Classify(const Skeleton& s) {
  Layout l;
  if (!fp_body_policy::Humanoid(s)) return l;
  l.head = true;
  l.arms = s.count > kWrist[1] && s.parent[kElbow[0]] == int(kUpper[0]) &&
           s.parent[kWrist[0]] == int(kElbow[0]) && s.parent[kElbow[1]] == int(kUpper[1]) &&
           s.parent[kWrist[1]] == int(kElbow[1]);
  for (unsigned j = 0; j < s.count; ++j) {
    int a = int(j);
    for (unsigned depth = 0; a >= 0 && a < int(s.count) && depth <= s.count; ++depth, a = s.parent[a]) {
      if (a == int(kHead)) { l.part[j] = kHeadPart; break; }
      if (!l.arms) continue;
      bool found = false;
      for (uint8_t side = 0; side < 2 && !found; ++side) {
        const Part p = a == int(kWrist[side]) ? kHand : a == int(kElbow[side]) ? kForearm
                     : a == int(kUpper[side]) ? kUpperArm : kNone;
        if (p != kNone) { l.part[j] = p; l.side[j] = side; found = true; }
      }
      if (found) break;
    }
  }
  return l;
}

inline Vec3 Add(const Vec3& a, const Vec3& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
inline Vec3 Sub(const Vec3& a, const Vec3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
inline Vec3 Times(const Vec3& a, float k) { return {a[0] * k, a[1] * k, a[2] * k}; }
inline float Dot(const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
inline float Length(const Vec3& a) { return std::sqrt(Dot(a, a)); }
inline bool Finite(const Vec3& a) { return std::isfinite(a[0]) && std::isfinite(a[1]) && std::isfinite(a[2]); }

// A joint's model-space position: its bind position through its skin matrix.
inline Vec3 Position(const Vec3& bind, const Mat4& k) {
  Vec3 p{};
  for (unsigned c = 0; c < 3; ++c) p[c] = bind[0] * k[c] + bind[1] * k[4 + c] + bind[2] * k[8 + c] + k[12 + c];
  return p;
}
// A model-space point into world space (row vector through the world matrix).
inline Vec3 ToWorld(const Vec3& p, const Mat4& world) { return Position(p, world); }
inline Mat4 Multiply(const Mat4& a, const Mat4& b) {
  Mat4 m{};
  for (unsigned r = 0; r < 4; ++r)
    for (unsigned c = 0; c < 4; ++c) {
      float v = 0.f;
      for (unsigned k = 0; k < 4; ++k) v += a[r * 4 + k] * b[k * 4 + c];
      m[r * 4 + c] = v;
    }
  return m;
}
// p -> pivot + scale (p - pivot)
inline Mat4 ScaleAbout(const Vec3& pivot, float scale) {
  Mat4 m{};
  m[0] = m[5] = m[10] = scale;
  m[15] = 1.f;
  for (unsigned c = 0; c < 3; ++c) m[12 + c] = (1.f - scale) * pivot[c];
  return m;
}
// p -> p + offset + ((p - from) . axis) move: a bone stretched along `axis`
// (its direction over its length squared), so `from` moves by `offset` and
// the far end by offset + move.
inline Mat4 Stretch(const Vec3& from, const Vec3& axis, const Vec3& move, const Vec3& offset) {
  Mat4 m{};
  m[0] = m[5] = m[10] = m[15] = 1.f;
  for (unsigned r = 0; r < 3; ++r)
    for (unsigned c = 0; c < 3; ++c) m[r * 4 + c] += axis[r] * move[c];
  const float along = Dot(from, axis);
  for (unsigned c = 0; c < 3; ++c) m[12 + c] = offset[c] - along * move[c];
  return m;
}
// The point between the shoulders (the arm joints) the hands move out from.
inline Vec3 Chest(const Skeleton& s, const Mat4* k) {
  return Times(Add(Position(s.bind[kUpper[0]], k[kUpper[0]]), Position(s.bind[kUpper[1]], k[kUpper[1]])), .5f);
}

// The edits of one pose: each enlarged part and the affine model-space
// transform (row vectors) its joints' skin matrices are followed by.
struct PartEdit {
  uint8_t part = kNone, side = 0;
  Mat4 m{};
};
struct Edits {
  unsigned count = 0;
  std::array<PartEdit, 7> e{};
  Vec3 head_pivot{}, head_up{};  // where the head grows from, and neck to head
  // The edit of a joint's part, or -1.
  int Of(uint8_t part, uint8_t side) const {
    if (part != kNone)
      for (unsigned i = 0; i < count; ++i)
        if (e[i].part == part && (part == kHeadPart || e[i].side == side)) return int(i);
    return -1;
  }
  void Add(uint8_t part, uint8_t side, const Mat4& m) { e[count++] = {part, side, m}; }
};
// False (no edits) for another skeleton or a pose that is not finite. Collapsed
// arms (gore, the first-person body) get none; the head is edited regardless.
inline bool PartEdits(const Skeleton& s, const Layout& l, const Mat4* k, Edits& out,
                      float head_scale = kHeadScale, float reach = kReach) {
  out.count = 0;
  if (!l.head) return false;
  for (unsigned j = 0; j < s.count; ++j)
    for (float v : k[j])
      if (!std::isfinite(v)) return false;
  const Vec3 neck = Position(s.bind[kNeck], k[kNeck]), head = Position(s.bind[kHead], k[kHead]);
  const Vec3 up = Sub(head, neck);
  out.head_pivot = Add(neck, Times(up, kHeadPivot));
  out.head_up = Length(up) > 1.f ? Times(up, 1.f / Length(up)) : Vec3{0.f, 1.f, 0.f};
  out.Add(kHeadPart, 0, ScaleAbout(out.head_pivot, head_scale));
  if (!l.arms || reach == 1.f) return true;
  const Vec3 chest = Chest(s, k);
  std::array<Mat4, 2> upper{}, fore{};
  for (unsigned side = 0; side < 2; ++side) {
    const Vec3 S = Position(s.bind[kUpper[side]], k[kUpper[side]]);
    const Vec3 E = Position(s.bind[kElbow[side]], k[kElbow[side]]);
    const Vec3 W = Position(s.bind[kWrist[side]], k[kWrist[side]]);
    const Vec3 se = Sub(E, S), ew = Sub(W, E);
    const float a2 = Dot(se, se), b2 = Dot(ew, ew);
    if (!(a2 > 1.f) || !(b2 > 1.f)) return true;
    const float a = std::sqrt(a2), b = std::sqrt(b2);
    // The wrist goes where the hand transform puts it; the elbow takes the
    // share of that move its upper arm has of the whole arm.
    const Vec3 dW = Times(Sub(W, chest), reach - 1.f), dE = Times(dW, a / (a + b));
    upper[side] = Stretch(S, Times(se, 1.f / a2), dE, {0.f, 0.f, 0.f});
    fore[side] = Stretch(E, Times(ew, 1.f / b2), Sub(dW, dE), dE);
  }
  for (uint8_t side = 0; side < 2; ++side) {
    out.Add(kUpperArm, side, upper[side]);
    out.Add(kForearm, side, fore[side]);
    out.Add(kHand, side, ScaleAbout(chest, reach));
  }
  return true;
}

// One set of s.count skin matrices, edited in place (the draws). False: nothing
// changed.
inline bool Edit(const Skeleton& s, const Layout& l, Mat4* k, float head_scale = kHeadScale,
                 float reach = kReach) {
  Edits edits;
  if (!PartEdits(s, l, k, edits, head_scale, reach)) return false;
  for (unsigned j = 0; j < s.count; ++j)
    if (const int i = edits.Of(l.part[j], l.side[j]); i >= 0) k[j] = Multiply(k[j], edits.e[i].m);
  return true;
}

// A held gun's world matrix gets the hands' transform (scaled `reach` about the
// holder's chest, in world space), so both grips stay on it and it grows too.
inline Mat4 GunWorld(const Mat4& world, const Vec3& chest_world, float reach = kReach) {
  return Multiply(world, ScaleAbout(chest_world, reach));
}

// --- Bullet hit areas. ---
// A character's bullet shapes are Havok shapes, one per bone, placed by the
// bone's skin matrix (sub_82522AD0). Havok transforms hold a rotation and a
// position only, so a scaled skin matrix moves a shape without enlarging it.
// The enlarged part is hit exactly where its native shape is hit by the ray
// taken back through the part's edit (an affine map keeps straight lines and
// the fraction along them). So the native test runs once per part, with that
// ray and every other bone's shape out of reach, and once more with the parts'
// own shapes out of reach and the native ray.

// The affine inverse (row vectors): takes q * m back to q.
inline bool Invert(const Mat4& m, Mat4& out, double smallest = 1e-6) {
  const double a = m[0], b = m[1], c = m[2], d = m[4], e = m[5], f = m[6], g = m[8], h = m[9], i = m[10];
  const double A = e * i - f * h, B = f * g - d * i, C = d * h - e * g, det = a * A + b * B + c * C;
  if (!std::isfinite(det) || !(std::abs(det) >= smallest)) return false;
  const double r[3][3] = {{A / det, (c * h - b * i) / det, (b * f - c * e) / det},
                          {B / det, (a * i - c * g) / det, (c * d - a * f) / det},
                          {C / det, (b * g - a * h) / det, (a * e - b * d) / det}};
  out = {};
  for (unsigned row = 0; row < 3; ++row)
    for (unsigned k = 0; k < 3; ++k) {
      out[row * 4 + k] = float(r[row][k]);
      out[12 + k] -= float(double(m[12 + row]) * r[row][k]);
    }
  out[15] = 1.f;
  return std::all_of(out.begin(), out.end(), [](float v) { return std::isfinite(v); });
}
// A direction (no translation) and a surface normal through an affine map. The
// normal takes the map's inverse.
inline Vec3 Turn(const Vec3& v, const Mat4& m) {
  Vec3 o{};
  for (unsigned c = 0; c < 3; ++c) o[c] = v[0] * m[c] + v[1] * m[4 + c] + v[2] * m[8 + c];
  return o;
}
inline Vec3 Normal(const Vec3& n, const Mat4& inverse) {
  Vec3 o{};
  for (unsigned c = 0; c < 3; ++c) o[c] = n[0] * inverse[c * 4] + n[1] * inverse[c * 4 + 1] + n[2] * inverse[c * 4 + 2];
  const float length = Length(o);
  return length > 1e-6f ? Times(o, 1.f / length) : n;
}
// The game's segment-sphere test (sub_82156950).
inline bool SegmentNear(const Vec3& origin, const Vec3& direction, const Vec3& centre, float radius) {
  const Vec3 to = Sub(centre, origin);
  const float along = Dot(to, direction), length2 = Dot(direction, direction);
  Vec3 at = origin;
  if (along > 0.f) at = length2 > along ? Add(origin, Times(direction, along / length2)) : Add(origin, direction);
  const Vec3 off = Sub(at, centre);
  return Dot(off, off) <= radius * radius;
}
// Which region stays when one bullet pierces several of a character's shapes
// (sub_82241090): head over body over limbs.
inline bool Overrides(int32_t current, int32_t next) {
  if (current == 1 || current == 2) return false;
  if (current == 3 || current == 4) return next == 1 || next == 2;
  return next == 1 || next == 2 || next == 3 || next == 4;
}
// The hits of one bullet on one character, over several native tests: the
// region by the game's rule (the nearer one between equals), the impact point
// always the nearest (as sub_8223F470 does within one test).
struct Pick {
  int region_from = -1, point_from = -1;
  int32_t region = 0;
  float region_distance2 = 0.f, point_distance2 = 0.f;
  bool Any() const { return point_from >= 0; }
  void Take(int from, int32_t r, float distance2) {
    if (!Any()) {
      region_from = point_from = from;
      region = r;
      region_distance2 = point_distance2 = distance2;
      return;
    }
    if (Overrides(region, r) || (!Overrides(r, region) && distance2 < region_distance2)) {
      region_from = from;
      region = r;
      region_distance2 = distance2;
    }
    if (distance2 < point_distance2) {
      point_from = from;
      point_distance2 = distance2;
    }
  }
};
constexpr float kSmallestDeterminant = .05f;  // a part squashed flatter keeps its native hit area
constexpr float kPartReach = 60.f;            // cm from a part's joints to the surface of its shapes, generously
constexpr float kBoundsMargin = 90.f;         // cm an enlarged part may stick out of a character's native bounds
constexpr float kOutOfReach = 1e7f;           // cm, on every axis
// A character's head is one hit mesh in its head model, neck included, and all
// of it hangs on the neck joint. Drawn, the face and hair follow the head joint
// and grow from the pivot; the neck stays. So for the enlarged head that mesh is
// placed by the head joint, and only what lies above this height counts (cm
// from the pivot at native size: the chin is just below it).
constexpr float kHeadBelow = -2.f;
inline bool AboveNeck(const Vec3& point, const Vec3& pivot, const Vec3& up) {
  return Dot(Sub(point, pivot), up) >= kHeadBelow;
}
// A joint's skin matrix that can place a shape on its own: a rotation.
inline bool Rotation(const Mat4& m) {
  for (unsigned r = 0; r < 3; ++r) {
    const float length2 = m[r * 4] * m[r * 4] + m[r * 4 + 1] * m[r * 4 + 1] + m[r * 4 + 2] * m[r * 4 + 2];
    if (!(length2 > .9f && length2 < 1.1f)) return false;
  }
  return true;
}
// Only the parts a hit test can use: edits that can be undone.
struct HitPart {
  PartEdit edit;
  Mat4 inverse{};
};
struct HitParts {
  unsigned count = 0;
  std::array<HitPart, 7> p{};
  int Of(uint8_t part, uint8_t side) const {
    if (part != kNone)
      for (unsigned i = 0; i < count; ++i)
        if (p[i].edit.part == part && (part == kHeadPart || p[i].edit.side == side)) return int(i);
    return -1;
  }
};
// `gone` are the parts gore removed (gore_policy bits: 1 head, 2 left arm, 4
// right arm): not drawn, so they keep their native hit area.
inline HitParts PartsToTest(const Edits& edits, uint32_t gone = 0) {
  HitParts parts;
  for (unsigned i = 0; i < edits.count; ++i) {
    const PartEdit& e = edits.e[i];
    if (gone & (e.part == kHeadPart ? 1u : e.side ? 4u : 2u)) continue;
    HitPart& part = parts.p[parts.count];
    part.edit = e;
    if (Invert(e.m, part.inverse, kSmallestDeterminant)) ++parts.count;
  }
  return parts;
}
// Only the head, for the head model's own test.
inline HitParts HeadOnly(const HitParts& parts) {
  HitParts only;
  if (const int i = parts.Of(kHeadPart, 0); i >= 0) only.p[only.count++] = parts.p[i];
  return only;
}
// Which native test a joint's shape takes part in: -1 for the bones no part
// moves, otherwise the part's own.
inline int PassOf(const Skeleton& s, const Layout& l, const HitParts& parts, uint32_t joint) {
  return joint < s.count ? parts.Of(l.part[joint], l.side[joint]) : -1;
}
// The ray, already in a part's native space, comes near one of the part's
// joints. Saves the native test for a bullet that is nowhere near that part.
inline bool PartNear(const Skeleton& s, const Layout& l, const HitParts& parts, int pass, const Mat4* k,
                     const Vec3& origin, const Vec3& direction) {
  for (unsigned j = 0; j < s.count; ++j)
    if (PassOf(s, l, parts, j) == pass &&
        SegmentNear(origin, direction, Position(s.bind[j], k[j]), kPartReach)) return true;
  return false;
}
// The whole test. Native(pass, origin, direction, Hit&) runs the game's test of
// the shapes in this pass with this model-space ray and reports its region,
// point and normal in that ray's space; Found(pass, Hit&) gets each hit moved
// to the enlarged part, with the point's squared distance from the ray's start.
struct Hit {
  int32_t region = 0;
  Vec3 point{}, normal{};
  float distance2 = 0.f;
};
template <class Native, class Found>
inline void TraceParts(const Skeleton& s, const Layout& l, const HitParts& parts, const Mat4* k, const Vec3& origin,
                       const Vec3& direction, Native&& native, Found&& found) {
  for (int pass = -1; pass < int(parts.count); ++pass) {
    Vec3 from = origin, along = direction;
    if (pass >= 0) {
      from = Position(origin, parts.p[pass].inverse);
      along = Turn(direction, parts.p[pass].inverse);
      if (!PartNear(s, l, parts, pass, k, from, along)) continue;
    }
    Hit hit;
    if (!native(pass, from, along, hit)) continue;
    if (pass >= 0) {
      hit.point = Position(hit.point, parts.p[pass].edit.m);
      hit.normal = Normal(hit.normal, parts.p[pass].inverse);
    }
    const Vec3 travelled = Sub(hit.point, origin);
    hit.distance2 = Dot(travelled, travelled);
    found(pass, hit);
  }
}

// --- The unlock: three missed headshots while aiming at maximum zoom. ---
constexpr unsigned kMissesNeeded = 3;
constexpr float kMissSpacingSeconds = .3f;  // one per trigger pull (pellets, bursts)
constexpr float kNearMiss = 25.f;           // cm from the head centre
constexpr float kStopMargin = 15.f;         // cm past where the shot stopped
constexpr float kHeadCentre = 9.f;          // cm from the head joint along neck -> head

// Hit regions 1 and 2 are the head (headshots_only_policy.h, gore_policy.h).
inline bool HeadRegion(int32_t region) { return region == 1 || region == 2; }

// Player zoom: target fraction P+6816 at 1, and the current amount P+6812
// converged on the weapon's maximum (definition +32). With no usable maximum,
// converged means the step transition timer P+6804 has run out.
inline bool AtMaximumZoom(float target, float current, float maximum, float timer) {
  if (!(target >= .99f) || !(current > .01f)) return false;
  if (std::isfinite(maximum) && maximum > .01f && maximum <= 1.f) return current >= maximum - .002f;
  return timer <= 0.f;
}

// Head centre: a little above the head joint (the top of the neck).
inline Vec3 HeadCentre(const Vec3& neck, const Vec3& head) {
  const Vec3 up = Sub(head, neck);
  const float length = Length(up);
  if (!(length > 1.f)) return head;
  return Add(head, Times(up, kHeadCentre / length));
}
// The shot (origin, unit direction, distance before it stopped) passed close
// to this head centre, in front of where it stopped.
inline bool NearHead(const Vec3& origin, const Vec3& direction, float travelled, const Vec3& head) {
  const float t = Dot(Sub(head, origin), direction);
  if (!(t > 0.f) || !(t <= travelled + kStopMargin)) return false;
  return Length(Sub(head, Add(origin, Times(direction, t)))) <= kNearMiss;
}
}  // namespace dk_policy
