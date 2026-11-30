// DK Mode proportions and unlock geometry (src/dk_mode_policy.h), on the
// short-dress Joanna skeleton (109 joints).
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>
#include "../src/dk_mode_policy.h"
#include "fixtures/joanna_shortdress_skeleton.inc"

using namespace dk_policy;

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
  for (unsigned j = 0; j < kFixtureJoints; ++j)
    if (!std::strcmp(kFixture[j].name, name)) return j;
  std::printf("no joint %s\n", name);
  assert(false);
  return 0;
}
static bool NearVec(const Vec3& a, const Vec3& b, float tolerance = 1e-2f) {
  return Length(Sub(a, b)) <= tolerance;
}
static Mat4 Identity() {
  Mat4 m{};
  m[0] = m[5] = m[10] = m[15] = 1.f;
  return m;
}
// Rotation about +Y and a translation (row vectors: p' = p * M).
static Mat4 Rigid(float radians, const Vec3& move) {
  Mat4 m = Identity();
  const float c = std::cos(radians), s = std::sin(radians);
  m[0] = c; m[2] = -s; m[8] = s; m[10] = c;
  m[12] = move[0]; m[13] = move[1]; m[14] = move[2];
  return m;
}

// --- The game's bullet test of a character (sub_82522AD0 with Havok shapes),
// simplified to one sphere per bone: each is placed by its joint's skin matrix
// turned into a quaternion (sub_82216630) and a position, so scale is lost.
struct Bone { unsigned joint; int32_t region; Vec3 centre; float radius; };
static const Mat4 kNoScale(const Mat4& m) {
  // sub_82216630 (largest-diagonal branches included), then sub_8297DF70.
  float q[4];
  const float trace = m[0] + m[5] + m[10];
  if (trace > 0.f) {
    const float r = std::sqrt(trace + 1.f), k = .5f / r;
    q[3] = r * .5f;
    q[0] = (m[6] - m[9]) * k;
    q[1] = (m[8] - m[2]) * k;
    q[2] = (m[1] - m[4]) * k;
  } else {
    int i = m[5] > m[0] ? 1 : 0;
    if (m[10] > m[i * 5]) i = 2;
    const int j = (i + 1) % 3, n = (j + 1) % 3;
    const float r = std::sqrt(m[i * 5] - m[j * 5] - m[n * 5] + 1.f), k = .5f / r;
    q[i] = r * .5f;
    q[3] = (m[j * 4 + n] - m[n * 4 + j]) * k;
    q[j] = (m[i * 4 + j] + m[j * 4 + i]) * k;
    q[n] = (m[i * 4 + n] + m[n * 4 + i]) * k;
  }
  const float length = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
  for (float& v : q) v /= length;
  const float x = q[0], y = q[1], z = q[2], w = q[3];
  Mat4 o{};
  o[0] = 1 - 2 * (y * y + z * z); o[1] = 2 * (x * y + z * w); o[2] = 2 * (x * z - y * w);
  o[4] = 2 * (x * y - z * w); o[5] = 1 - 2 * (x * x + z * z); o[6] = 2 * (y * z + x * w);
  o[8] = 2 * (x * z + y * w); o[9] = 2 * (y * z - x * w); o[10] = 1 - 2 * (x * x + y * y);
  o[12] = m[12]; o[13] = m[13]; o[14] = m[14]; o[15] = 1.f;
  return o;
}
// Where a segment first enters a sphere.
static bool Enter(const Vec3& o, const Vec3& d, const Vec3& centre, float radius, float& t) {
  const Vec3 m = Sub(o, centre);
  const double a = Dot(d, d), b = Dot(m, d), c = double(Dot(m, m)) - double(radius) * radius;
  const double disc = b * b - a * c;
  if (disc < 0.) return false;
  const double at = (-b - std::sqrt(disc)) / a;
  if (at < 0. || at > 1.) return false;
  t = float(at);
  return true;
}
// As sub_8223F470: the first hit is the nearest and gives the point, the region
// is the first one no other may override.
static bool GameTest(const std::vector<Bone>& bones, const Mat4* skin, const Vec3& o, const Vec3& d, Hit& hit) {
  float nearest = 2.f;
  std::vector<std::pair<float, const Bone*>> hits;
  for (const Bone& b : bones) {
    const Mat4 at = kNoScale(skin[b.joint]);
    float t;
    if (!Enter(o, d, Position(b.centre, at), b.radius, t)) continue;
    hits.push_back({t, &b});
    if (t < nearest) {
      nearest = t;
      hit.point = Add(o, Times(d, t));
      hit.normal = Times(Sub(hit.point, Position(b.centre, at)), 1.f / b.radius);
      std::swap(hits.front(), hits.back());
    }
  }
  for (unsigned i = 0; i < hits.size(); ++i)
    if (!i || Overrides(hit.region, hits[i].second->region)) hit.region = hits[i].second->region;
  return !hits.empty();
}
// The truth: the bone's sphere under its joint's skin matrix and then the edit,
// hit by taking the ray back into the bone's own space.
static bool Truth(const std::vector<Bone>& bones, const Skeleton& s, const Layout& l, const Edits& edits,
                  const Mat4* skin, const Vec3& o, const Vec3& d, Pick& pick, std::vector<Vec3>& points) {
  (void)s;
  points.clear();
  for (unsigned i = 0; i < bones.size(); ++i) {
    const Bone& b = bones[i];
    const int e = edits.Of(l.part[b.joint], l.side[b.joint]);
    const Mat4 m = e >= 0 ? Multiply(skin[b.joint], edits.e[e].m) : skin[b.joint];
    Mat4 inverse;
    assert(Invert(m, inverse));
    float t;
    points.push_back({});
    if (!Enter(Position(o, inverse), Turn(d, inverse), b.centre, b.radius, t)) continue;
    points[i] = Add(o, Times(d, t));
    const Vec3 travelled = Sub(points[i], o);
    pick.Take(int(i), b.region, Dot(travelled, travelled));
  }
  return pick.Any();
}

static void HitAreas(const Skeleton& s, const Layout& l) {
  // Affine inverse, directions, normals.
  Mat4 bent{};
  bent[0] = 1.2f; bent[1] = .3f; bent[4] = -.2f; bent[5] = .9f; bent[6] = .4f; bent[10] = 1.6f;
  bent[12] = 30.f; bent[13] = -4.f; bent[14] = 11.f; bent[15] = 1.f;
  Mat4 back;
  assert(Invert(bent, back));
  assert(NearVec(Position(Position({3.f, 170.f, -8.f}, bent), back), {3.f, 170.f, -8.f}, 1e-3f));
  assert(NearVec(Turn(Turn({3.f, 1.f, -8.f}, bent), back), {3.f, 1.f, -8.f}, 1e-4f));
  {
    // A plane's normal stays perpendicular to the plane.
    const Vec3 u{1.f, 0.f, 0.f}, v{0.f, 1.f, 1.f}, n{0.f, .70710678f, -.70710678f};
    const Vec3 m = Normal(n, back);
    assert(std::abs(Dot(m, Turn(u, bent))) < 1e-4f && std::abs(Dot(m, Turn(v, bent))) < 1e-4f);
    assert(std::abs(Length(m) - 1.f) < 1e-4f);
  }
  Mat4 flat = Identity();
  flat[5] = 0.f;
  assert(!Invert(flat, back));
  flat[5] = NAN;
  assert(!Invert(flat, back));
  // Region choice: the game's table.
  for (int32_t current = -1; current < 20; ++current)
    for (int32_t next = -1; next < 20; ++next) {
      bool expected;
      if (current <= 0 || current > 4) expected = next >= 1 && next <= 4;
      else if (current <= 2) expected = false;
      else expected = next == 1 || next == 2;
      assert(Overrides(current, next) == expected);
    }
  {
    Pick p;
    assert(!p.Any());
    p.Take(1, 12, 900.f);               // forearm, 30 cm
    p.Take(2, 4, 1600.f);               // torso behind it
    assert(p.region == 4 && p.region_from == 2 && p.point_from == 1 && p.point_distance2 == 900.f);
    p.Take(3, 1, 2500.f);               // head behind both
    assert(p.region == 1 && p.region_from == 3 && p.point_from == 1);
    p.Take(4, 2, 400.f);                // neck in front: head region either way, nearer point
    assert(p.region == 2 && p.point_from == 4);
    Pick limbs;
    limbs.Take(0, 14, 2500.f);
    limbs.Take(1, 8, 900.f);            // the nearer limb
    assert(limbs.region == 8 && limbs.region_from == 1 && limbs.point_from == 1);
  }
  // The broad phase: the game's segment-sphere test.
  assert(SegmentNear({0, 0, 0}, {0, 0, 100}, {0, 9, 50}, 10) && !SegmentNear({0, 0, 0}, {0, 0, 100}, {0, 11, 50}, 10));
  assert(SegmentNear({0, 0, 0}, {0, 0, 100}, {0, 0, 109}, 10) && !SegmentNear({0, 0, 0}, {0, 0, 100}, {0, 0, 111}, 10));
  assert(SegmentNear({0, 0, 0}, {0, 0, 100}, {0, 0, -9}, 10) && !SegmentNear({0, 0, 0}, {0, 0, 100}, {0, 0, -11}, 10));

  // A character: one sphere per bone the game's region table knows.
  const struct { unsigned joint; int32_t region; float radius; Vec3 off; } shapes[] = {
      {0, 4, 14.f, {0, 0, 0}}, {4, 3, 15.f, {0, 0, 0}}, {9, 3, 15.f, {0, 0, 0}}, {13, 2, 6.f, {0, 0, 0}},
      {17, 1, 11.f, {0, 10, 2}}, {18, 7, 7.f, {8, 0, 0}}, {34, 8, 6.f, {8, 0, 0}}, {53, 9, 6.f, {4, 0, 0}},
      {21, 11, 7.f, {-8, 0, 0}}, {39, 12, 6.f, {-8, 0, 0}}, {58, 13, 6.f, {-4, 0, 0}}, {2, 14, 9.f, {0, -15, 0}},
      {5, 15, 7.f, {0, -15, 0}}, {7, 16, 6.f, {0, 0, 5}}, {3, 17, 9.f, {0, -15, 0}}, {6, 18, 7.f, {0, -15, 0}},
      {8, 19, 6.f, {0, 0, 5}}};
  std::vector<Bone> bones;
  for (const auto& b : shapes) bones.push_back({b.joint, b.region, Add(s.bind[b.joint], b.off), b.radius});

  std::mt19937 random(20261129);
  std::uniform_real_distribution<float> unit(-1.f, 1.f);
  unsigned shots = 0, hits = 0, head = 0, arms = 0, outside = 0, old_wrong = 0, tests = 0, grazes = 0;
  for (unsigned pose = 0; pose < 60; ++pose) {
    // A posed body: every joint turned a little about its own bind position
    // (parents first), the whole turned and moved.
    std::vector<Mat4> k(s.count);
    for (unsigned j = 0; j < s.count; ++j) {
      const bool arm = l.part[j] == kUpperArm || l.part[j] == kForearm;
      Mat4 turn = Rigid(unit(random) * (arm ? .7f : .12f), {0, 0, 0});
      const Vec3 at = s.bind[j], moved = Position(at, turn);
      for (unsigned c = 0; c < 3; ++c) turn[12 + c] = at[c] - moved[c];
      const bool bone = j == kUpper[0] || j == kUpper[1] || j == kElbow[0] || j == kElbow[1] || j == kHead || j == 4;
      k[j] = s.parent[j] >= 0 ? (bone ? Multiply(turn, k[s.parent[j]]) : k[s.parent[j]])
                              : Rigid(unit(random) * 3.1f, {unit(random) * 40.f, unit(random) * 10.f, unit(random) * 40.f});
    }
    Edits edits;
    assert(PartEdits(s, l, k.data(), edits) && edits.count == 7);
    const HitParts parts = PartsToTest(edits);
    assert(parts.count == 7);
    for (unsigned shot = 0; shot < 1500; ++shot) {
      // Aim near a bone as it is drawn.
      const Bone& target = bones[random() % bones.size()];
      const int e = edits.Of(l.part[target.joint], l.side[target.joint]);
      Vec3 aim = Position(target.centre, e >= 0 ? Multiply(k[target.joint], edits.e[e].m) : k[target.joint]);
      const float spread = 1.4f * target.radius * kHeadScale;
      aim = Add(aim, {unit(random) * spread, unit(random) * spread, unit(random) * spread});
      const Vec3 o = Add(aim, {unit(random) * 600.f, unit(random) * 150.f, 500.f + unit(random) * 300.f});
      const Vec3 d = Times(Sub(aim, o), 2.5f);
      Pick truth, found;
      std::vector<Vec3> points;
      const bool expected = Truth(bones, s, l, edits, k.data(), o, d, truth, points);
      std::array<Vec3, 8> at{};
      TraceParts(s, l, parts, k.data(), o, d,
                 [&](int pass, const Vec3& from, const Vec3& along, Hit& hit) {
                   ++tests;
                   std::vector<Bone> in_pass;
                   for (const Bone& b : bones)
                     if (PassOf(s, l, parts, b.joint) == pass) in_pass.push_back(b);
                   return GameTest(in_pass, k.data(), from, along, hit);
                 },
                 [&](int pass, const Hit& hit) {
                   at[pass + 1] = hit.point;
                   assert(std::abs(Length(hit.normal) - 1.f) < 1e-2f);
                   assert(Dot(hit.normal, d) < 0.f);  // the surface faces the shot
                   found.Take(pass + 1, hit.region, hit.distance2);
                 });
      ++shots;
      // Grazing shots may differ by rounding. Then the answer must lie between
      // the truth for spheres half a millimetre larger and smaller.
      std::vector<Bone> grown = bones, shrunk = bones;
      for (auto& b : grown) b.radius += .05f;
      for (auto& b : shrunk) b.radius -= .05f;
      Pick larger, smaller;
      std::vector<Vec3> ignored;
      const bool more = Truth(grown, s, l, edits, k.data(), o, d, larger, ignored);
      const bool less = Truth(shrunk, s, l, edits, k.data(), o, d, smaller, ignored);
      if (expected != found.Any()) {
        assert(more && !less);
        ++grazes;
        continue;
      }
      if (!expected) continue;
      ++hits;
      const Vec3 point = points[truth.point_from], got = at[found.point_from];
      const float reached = Length(Sub(got, o));
      if (!NearVec(point, got, .25f)) {
        assert(reached >= std::sqrt(larger.point_distance2) - .5f);
        assert(!less || reached <= std::sqrt(smaller.point_distance2) + .5f);
        ++grazes;
      }
      if (truth.region != found.region) {
        // Only a grazed region, or two equally near.
        assert(larger.region != smaller.region || !less ||
               std::abs(std::sqrt(truth.region_distance2) - std::sqrt(found.region_distance2)) < .1f);
        ++grazes;
      }
      head += found.region == 1;
      arms += found.region >= 7 && found.region <= 13;
      // What the first version did: the edited matrices in the game's test.
      std::vector<Mat4> edited = k;
      assert(Edit(s, l, edited.data()));
      Hit old, native;
      const bool old_hit = GameTest(bones, edited.data(), o, d, old);
      old_wrong += !old_hit || old.region != found.region;
      outside += !GameTest(bones, k.data(), o, d, native);
    }
  }
  std::printf("hit areas: %u shots, %u hits (%u head, %u arms), %u grazing; %u outside the native size, first version wrong on %u; %.2f native tests a shot\n",
              shots, hits, head, arms, grazes, outside, old_wrong, double(tests) / shots);
  assert(hits > 30000 && head > 3000 && arms > 5000 && outside > 3000 && old_wrong > 8000);
  assert(grazes < hits / 500);

  // A removed head or arm keeps its native area; a flat part is left out.
  std::vector<Mat4> k(s.count, Identity());
  Edits edits;
  assert(PartEdits(s, l, k.data(), edits));
  assert(PartsToTest(edits, 1).count == 6 && PartsToTest(edits, 1).Of(kHeadPart, 0) < 0);
  assert(PartsToTest(edits, 2).count == 4 && PartsToTest(edits, 2).Of(kHand, 0) < 0 && PartsToTest(edits, 2).Of(kHand, 1) >= 0);
  assert(PartsToTest(edits, 4).Of(kForearm, 1) < 0 && PartsToTest(edits, 7).count == 0);
  Edits squashed = edits;
  for (unsigned i = 4; i < 7; ++i) squashed.e[0].m[i] = 0.f;
  assert(PartsToTest(squashed).count == 6 && PartsToTest(squashed).Of(kHeadPart, 0) < 0);
  // With no part to test every bone is in the one native pass; otherwise each
  // part's bones are in its own, the rest (and unknown joints) in the native one.
  const HitParts none = PartsToTest(edits, 7), parts = PartsToTest(edits);
  for (unsigned j = 0; j < s.count + 5; ++j) {
    assert(PassOf(s, l, none, j) == -1);
    const int pass = PassOf(s, l, parts, j);
    assert((pass >= 0) == (j < s.count && l.part[j] != kNone));
    if (pass >= 0) assert(parts.p[pass].edit.part == l.part[j] && (l.part[j] == kHeadPart || parts.p[pass].edit.side == l.side[j]));
  }
  // The head model's mesh: only the head is tested, from the pivot up, placed by
  // the head joint. The chin (jaw_os) is in, the neck joint is not.
  assert(HeadOnly(parts).count == 1 && HeadOnly(parts).Of(kHeadPart, 0) == 0 && HeadOnly(none).count == 0);
  assert(NearVec(edits.head_pivot, Times(Add(s.bind[kNeck], s.bind[kHead]), .5f)));
  assert(std::abs(Length(edits.head_up) - 1.f) < 1e-4f && edits.head_up[1] > .9f);
  assert(AboveNeck(s.bind[Joint("head_end")], edits.head_pivot, edits.head_up));
  assert(AboveNeck(s.bind[Joint("jaw_os")], edits.head_pivot, edits.head_up));
  assert(!AboveNeck(s.bind[kNeck], edits.head_pivot, edits.head_up));
  assert(Rotation(Identity()) && Rotation(Rigid(1.f, {3.f, 4.f, 5.f})) && !Rotation(Mat4{}) && !Rotation(flat));
  // The margin reaches every enlarged part beyond a native sphere around the body.
  std::vector<Mat4> big = k;
  assert(Edit(s, l, big.data()));
  const Vec3 middle = s.bind[0];
  float native_reach = 0.f, big_reach = 0.f;
  for (const Bone& b : bones) {
    native_reach = std::max(native_reach, Length(Sub(Position(b.centre, k[b.joint]), middle)) + b.radius);
    big_reach = std::max(big_reach, Length(Sub(Position(b.centre, big[b.joint]), middle)) + b.radius * kHeadScale);
  }
  std::printf("bounds: native %.0f cm, enlarged %.0f cm from the pelvis (margin %.0f)\n", native_reach, big_reach, kBoundsMargin);
  assert(big_reach - native_reach < kBoundsMargin - 20.f);
}

int main() {
  const Skeleton s = Joanna();
  const Layout l = Classify(s);
  assert(l.head && l.arms);
  // Parts: the head subtree (face, jaw, eyes), each arm chain, nothing else.
  for (const char* name : {"head", "jaw", "eyeball_left", "eyeball_right", "head_end", "lower_lip_end"})
    assert(l.part[Joint(name)] == kHeadPart);
  for (const char* name : {"base", "back_mid", "thorax", "neck", "lf_shoulder", "rt_shoulder", "lf_knee"})
    assert(l.part[Joint(name)] == kNone);
  assert(l.part[Joint("lf_arm")] == kUpperArm && l.side[Joint("lf_arm")] == 0);
  assert(l.part[Joint("lf_elbow")] == kForearm && l.side[Joint("lf_elbow")] == 0);
  assert(l.part[Joint("lf_wrist")] == kHand && l.side[Joint("lf_wrist")] == 0);
  assert(l.part[Joint("rt_arm")] == kUpperArm && l.side[Joint("rt_arm")] == 1);
  assert(l.part[Joint("rt_elbow")] == kForearm && l.side[Joint("rt_elbow")] == 1);
  assert(l.part[Joint("rt_wrist")] == kHand && l.side[Joint("rt_wrist")] == 1);
  unsigned head = 0, arm[2] = {0, 0}, hands = 0;
  for (unsigned j = 0; j < s.count; ++j) {
    head += l.part[j] == kHeadPart;
    if (l.part[j] == kUpperArm || l.part[j] == kForearm || l.part[j] == kHand) ++arm[l.side[j]];
    hands += l.part[j] == kHand;
  }
  std::printf("head joints %u, arm joints %u + %u, hand joints %u\n", head, arm[0], arm[1], hands);
  assert(head == 38 && arm[0] == arm[1] && arm[0] >= 20 && hands >= 2 * 20);

  // Bind pose (identity skin matrices): joint positions are bind positions.
  std::vector<Mat4> k(s.count, Identity());
  assert(Edit(s, l, k.data()));
  const unsigned neck = Joint("neck"), top = Joint("head_end"), thorax = Joint("thorax");
  const Vec3 pivot = Add(s.bind[neck], Times(Sub(s.bind[kHead], s.bind[neck]), kHeadPivot));
  // The head grows about a point part way up the neck; neck and torso stay.
  assert(NearVec(Position(s.bind[top], k[top]), Add(pivot, Times(Sub(s.bind[top], pivot), kHeadScale))));
  assert(NearVec(Position(s.bind[neck], k[neck]), s.bind[neck]) && k[thorax] == Identity());
  assert(Position(s.bind[top], k[top])[1] > s.bind[top][1] + 10.f);  // visibly bigger
  // Hands kReach further from the chest; shoulders stay; the elbow takes its
  // share; upper arm, forearm and hand meet at the elbow and the wrist.
  const Vec3 chest = Times(Add(s.bind[18], s.bind[21]), .5f);
  for (unsigned side = 0; side < 2; ++side) {
    const unsigned S = kUpper[side], E = kElbow[side], W = kWrist[side];
    const Vec3 wrist = Add(chest, Times(Sub(s.bind[W], chest), kReach));
    assert(NearVec(Position(s.bind[W], k[W]), wrist));
    assert(NearVec(Position(s.bind[S], k[S]), s.bind[S]));
    const float a = Length(Sub(s.bind[E], s.bind[S])), b = Length(Sub(s.bind[W], s.bind[E]));
    const Vec3 elbow = Add(s.bind[E], Times(Sub(wrist, s.bind[W]), a / (a + b)));
    assert(NearVec(Position(s.bind[E], k[E]), elbow));
    assert(NearVec(Position(s.bind[E], k[S]), elbow));  // upper arm reaches the new elbow
    assert(NearVec(Position(s.bind[W], k[E]), wrist));  // forearm reaches the new wrist
    assert(Length(Sub(wrist, chest)) > Length(Sub(s.bind[W], chest)) * 1.5f);
  }
  // Fingers move with the hand.
  const unsigned finger = Joint("lf_hand_index_a");
  assert(NearVec(Position(s.bind[finger], k[finger]), Add(chest, Times(Sub(s.bind[finger], chest), kReach))));

  // A posed character (turned and moved as a whole): the same proportions
  // relative to its pose.
  const Mat4 pose = Rigid(.7f, {120.f, 4.f, -60.f});
  std::vector<Mat4> posed(s.count, pose), reference(s.count, Identity());
  assert(Edit(s, l, posed.data()) && Edit(s, l, reference.data()));
  for (unsigned j : {top, neck, unsigned(kWrist[0]), unsigned(kElbow[1]), finger})
    assert(NearVec(Position(s.bind[j], posed[j]), Position(Position(s.bind[j], reference[j]), pose), 5e-2f));

  // Collapsed arms (gore, first-person body) keep their matrices; the head is
  // still edited. Non-finite poses are left alone. Other rigs are not edited.
  std::vector<Mat4> collapsed(s.count, Identity());
  Mat4 point{};
  point[15] = 1.f;
  point[12] = s.bind[18][0]; point[13] = s.bind[18][1]; point[14] = s.bind[18][2];
  collapsed[kElbow[0]] = point;
  const Mat4 before = collapsed[kElbow[0]];
  assert(Edit(s, l, collapsed.data()));
  assert(collapsed[kElbow[0]] == before && collapsed[kWrist[1]] == Identity() && !(collapsed[top] == Identity()));
  std::vector<Mat4> broken(s.count, Identity());
  broken[5][0] = NAN;
  assert(!Edit(s, l, broken.data()) && broken[thorax] == Identity());
  Skeleton other = s;
  other.parent[kHead] = 9;
  assert(!Classify(other).head);
  std::vector<Mat4> untouched(s.count, Identity());
  assert(!Edit(other, Classify(other), untouched.data()) && untouched[top] == Identity());

  // Gun: the hands' transform in world space, so a grip on the hand stays on the gun.
  const Mat4 body = Rigid(-1.1f, {300.f, 0.f, 80.f});
  const Vec3 grip = s.bind[kWrist[1]];  // a point the right hand holds
  const Vec3 grip_world = ToWorld(grip, body);
  Mat4 gun = Identity();
  gun[12] = grip_world[0]; gun[13] = grip_world[1]; gun[14] = grip_world[2];  // gun origin at the grip
  const Mat4 large = GunWorld(gun, ToWorld(chest, body));
  const Vec3 hand_after = ToWorld(Position(grip, k[kWrist[1]]), body);
  assert(NearVec(Position({0.f, 0.f, 0.f}, large), hand_after, 5e-2f));
  const Vec3 muzzle = Position({0.f, 0.f, 40.f}, large), breech = Position({0.f, 0.f, 0.f}, large);
  assert(std::abs(Length(Sub(muzzle, breech)) - 40.f * kReach) < 1e-2f);  // the gun is bigger too

  // Unlock: head regions, maximum zoom, near misses.
  assert(HeadRegion(1) && HeadRegion(2) && !HeadRegion(0) && !HeadRegion(3) && !HeadRegion(14));
  assert(AtMaximumZoom(1.f, .8f, .8f, .5f));
  assert(!AtMaximumZoom(1.f, .7f, .8f, 0.f));   // still zooming in
  assert(!AtMaximumZoom(.5f, .8f, .8f, 0.f));   // not the last step
  assert(!AtMaximumZoom(1.f, 0.f, .8f, 0.f));   // not zoomed (a weapon that does not zoom)
  assert(AtMaximumZoom(1.f, .5f, NAN, 0.f) && !AtMaximumZoom(1.f, .5f, NAN, .1f));  // no maximum: timer
  assert(AtMaximumZoom(1.f, .5f, 7.f, 0.f) && !AtMaximumZoom(1.f, .5f, 7.f, .2f));  // garbage maximum: timer
  assert(NearVec(HeadCentre({0.f, 0.f, 0.f}, {0.f, 10.f, 0.f}), {0.f, 10.f + kHeadCentre, 0.f}));
  assert(NearVec(HeadCentre({0.f, 0.f, 0.f}, {0.f, .5f, 0.f}), {0.f, .5f, 0.f}));
  const Vec3 o{0.f, 0.f, 0.f}, d{0.f, 0.f, 1.f};
  assert(NearHead(o, d, 1000.f, {0.f, 20.f, 500.f}));
  assert(!NearHead(o, d, 1000.f, {0.f, 30.f, 500.f}));   // too far from the line
  assert(!NearHead(o, d, 1000.f, {0.f, 0.f, -100.f}));   // behind the shooter
  assert(!NearHead(o, d, 1000.f, {0.f, 0.f, 1100.f}));   // beyond where the shot stopped
  assert(NearHead(o, d, 1000.f, {0.f, 0.f, 1010.f}));    // within the stop margin
  assert(!NearHead(o, d, 1000.f, {NAN, 0.f, 500.f}));
  assert(kMissesNeeded == 3);
  HitAreas(s, l);
  std::puts("PASS: DK Mode proportions, gun transform, hit areas and missed-headshot geometry");
  return 0;
}
