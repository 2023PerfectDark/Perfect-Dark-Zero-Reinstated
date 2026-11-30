// First-person body: per-view arm separation and crouch clearance.
//
// Retail keeps one third-person body model (player+72) for every view. In its
// own first-person camera the native visibility pass hides it, and the option
// reveals it (visible_holsters.cpp). Hiding arm geometry in the shared mesh, or
// leaving edited bones in the pose, would also remove the arms from native
// cover, the third-person camera and shadows. Instead the edit is scoped to one
// draw: the render loop (sub_824119A0 / sub_82412388) names the camera and
// pass, sub_82711538 pins the model and its render-frame instance data, and the
// skin matrices at model+60+frame*4 are edited for that draw only and restored
// byte-for-byte when it returns. This is the HeadPalette pattern in
// campaign_gore.cpp, restricted to the buffer the renderer is drawing; the
// other buffer belongs to the simulation thread and is never touched.
#include "first_person_body.h"
#include "first_person_body_policy.h"
#include "generated/default/pdzstocktu3_init.h"
#include "game_cvars.h"
#include "mod/third_person.h"
#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/xmemory.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstring>
#include <mutex>

REXCVAR_DEFINE_DOUBLE(pdz_fp_body_clearance, 0.0, "Gameplay",
                      "First-person body: extra clearance between the camera and torso, in centimetres")
    .range(-5.0, 30.0);
// Body offsets (camera distance for every weapon, plus one per stance). They
// move only the upper body; the camera, hips and legs stay where the game puts
// them (the reason is at fp_body_policy::kOffsetMin).
REXCVAR_DEFINE_DOUBLE(pdz_fp_body_forward, 0.0, "Gameplay",
                      "First-person body camera distance: moves the upper body this many centimetres forward (camera further back, more chest when looking down); hips and legs stay in place")
    .range(-10.0, 20.0);
REXCVAR_DEFINE_DOUBLE(pdz_fp_body_offset_1h, 0.0, "Gameplay",
                      "First-person body: extra upper-body offset with a one-handed weapon or none, in centimetres, added to the camera distance")
    .range(-15.0, 15.0);
REXCVAR_DEFINE_DOUBLE(pdz_fp_body_offset_2h, 0.0, "Gameplay",
                      "First-person body: extra upper-body offset with a two-handed weapon, in centimetres, added to the camera distance")
    .range(-15.0, 15.0);

namespace {
using namespace fp_body_policy;

constexpr uint32_t kModelPool = 0x82E75160, kModelStride = 512, kModelCount = 2500;
constexpr uint32_t kVisibility = 0x82D73900;   // 8 bytes per pooled model
constexpr uint32_t kFrameIndex = 0x82FBE3C0;   // simulation double-buffer index
constexpr uint32_t kLocalPlayer = 0x82E36228;  // +964: local player
// sub_827139B0 builds each node's model-view as world * this matrix, and the
// skinning palette (c:skinning) is skin * model-view: the current view matrix.
constexpr uint32_t kViewMatrix = 0x82E22450;

bool Readable(uint32_t address, uint32_t bytes) {
  auto* rt = rex::Runtime::instance();
  if (!rt || !address || !bytes || uint64_t(address) + bytes > 0x100000000ull) return false;
  for (uint64_t p = address; p < uint64_t(address) + bytes;) {
    auto* heap = rt->memory()->LookupHeap(uint32_t(p));
    uint32_t protection = 0;
    if (!heap || !heap->QueryProtect(uint32_t(p), &protection) ||
        !(protection & rex::memory::kMemoryProtectRead)) return false;
    p = (p / heap->page_size() + 1) * heap->page_size();
  }
  return true;
}
bool PoolModel(uint32_t model) {
  return model >= kModelPool && (model - kModelPool) % kModelStride == 0 &&
         (model - kModelPool) / kModelStride < kModelCount;
}
float LoadFloat(uint8_t* base, uint32_t address) {
  return std::bit_cast<float>(REX_LOAD_U32(address));
}
Mat4 LoadMatrix(uint8_t* base, uint32_t address) {
  Mat4 m{};
  for (unsigned k = 0; k < 16; ++k) m[k] = LoadFloat(base, address + k * 4);
  return m;
}

std::atomic<uint32_t> g_tick{0};
std::atomic<uint32_t> g_serial{0};

// One reveal per simulation buffer. Written by the update thread for buffer F;
// read while the renderer draws that same buffer one frame later.
struct RevealSlot {
  std::atomic<uint32_t> serial{0};  // 0: no first-person reveal in this buffer
  std::atomic<uint32_t> model{0}, definition{0}, camera{0}, tick{0};
  std::atomic<uint32_t> eye[3]{};   // camera-mode position (fallback eye)
  std::atomic<bool> eye_valid{false};
  std::atomic<uint32_t> stance{kOneHanded};  // held weapons when recorded
};
std::array<RevealSlot, 2> g_reveal;

struct Snapshot {
  Reveal record;
  bool eye_valid = false;
  Vec3 eye{};
  Stance stance = kOneHanded;
};
bool Read(unsigned frame, Snapshot& out) {
  auto& r = g_reveal[frame];
  out.record.serial = r.serial.load(std::memory_order_acquire);
  if (!out.record.serial) return false;
  out.record.model = r.model.load(std::memory_order_relaxed);
  out.record.definition = r.definition.load(std::memory_order_relaxed);
  out.record.camera = r.camera.load(std::memory_order_relaxed);
  out.record.tick = r.tick.load(std::memory_order_relaxed);
  out.eye_valid = r.eye_valid.load(std::memory_order_relaxed);
  for (unsigned k = 0; k < 3; ++k)
    out.eye[k] = std::bit_cast<float>(r.eye[k].load(std::memory_order_relaxed));
  out.stance = r.stance.load(std::memory_order_relaxed) == kTwoHanded ? kTwoHanded : kOneHanded;
  // Discard a record that was being rewritten while it was read.
  return r.serial.load(std::memory_order_acquire) == out.record.serial;
}

// Camera and pass of the native model loop drawing on this thread.
struct Scope {
  bool active = false, colour = false;
  uint32_t camera = 0;
};
thread_local Scope g_scope;
// sub_824119A0 tests the per-camera colour nibble (bits 0-3) for these passes
// and the shadow nibble (bits 4-7) for all others. The revealed body is only
// drawn here because of the colour bit; shadow passes keep the native pose.
bool ColourPass(uint32_t pass) {
  return pass == 0 || pass == 1 || pass == 3 || pass == 7 || pass == 8;
}

// Clearance and body offset are computed once per simulation frame so every
// pass and mesh part of that frame draws the body at the same position.
struct Clearance {
  std::mutex mutex;
  uint32_t serial = 0;
  float shift = 0.f;   // smoothed clearance, cm back
  float net = 0.f;     // upper-body move for this frame (NetShift)
  OffsetBlend offset;
  std::chrono::steady_clock::time_point time{}, sampled{};
  float logged = -1000.f, logged_target = 0.f;
  Stance logged_stance = kOneHanded;
  unsigned reports = 0, samples = 0;
} g_clearance;

// Net upper-body shift (positive back, negative forward) for this frame.
float FrameShift(uint8_t* base, const Snapshot& reveal, const Skeleton& s, const Mat4* skin,
                 uint32_t model, unsigned frame) {
  std::lock_guard lock(g_clearance.mutex);
  if (g_clearance.serial == reveal.record.serial) return g_clearance.net;
  const auto now = std::chrono::steady_clock::now();
  const float seconds = std::chrono::duration<float>(now - g_clearance.time).count();
  // A gap means first person was not drawn (cover, third person, menus): start
  // from this frame's values instead of easing from old ones.
  const bool continuing = g_clearance.serial != 0 && seconds <= 0.25f;
  // Camera distance for every weapon plus the offset of the current stance.
  const double stance_offset = reveal.stance == kTwoHanded ? REXCVAR_GET(pdz_fp_body_offset_2h)
                                                           : REXCVAR_GET(pdz_fp_body_offset_1h);
  const double total = REXCVAR_GET(pdz_fp_body_forward) + stance_offset;
  const float target = std::isfinite(total) ? std::clamp(float(total), kOffsetMin, kOffsetMax) : 0.f;
  if (continuing) g_clearance.offset.Update(target, seconds);
  else g_clearance.offset.Reset(target);
  float offset = g_clearance.offset.value;

  float required = 0.f;
  Vec3 eye{};
  const char* source = "none";
  bool found = false;
  const auto world_at = REX_LOAD_U32(model + 40 + frame * 4);
  if (Readable(world_at, 64) && Readable(kViewMatrix, 64)) {
    const auto world = LoadMatrix(base, world_at), view = LoadMatrix(base, kViewMatrix);
    // Prefer the view this draw renders with; the camera-mode position recorded
    // by the update thread is a fallback if that matrix is not a plausible eye.
    found = EyeInModel(world, nullptr, view, eye) && PlausibleEye(eye);
    if (found) source = "view";
    if (!found && reveal.eye_valid) {
      found = EyeInModel(world, &reveal.eye, view, eye) && PlausibleEye(eye);
      if (found) source = "camera";
    }
  }
  // Without a known eye the clearance cannot be checked: keep the native place.
  if (!found) offset = 0.f;
  if (found) required = TorsoShift(s, skin, eye, float(REXCVAR_GET(pdz_fp_body_clearance)), offset);
  g_clearance.shift = continuing ? Smooth(g_clearance.shift, required, seconds) : required;
  g_clearance.net = NetShift(g_clearance.shift, offset);
  g_clearance.serial = reveal.record.serial;
  g_clearance.time = now;
  const bool changed = reveal.stance != g_clearance.logged_stance ||
                       std::abs(target - g_clearance.logged_target) >= 1.f;
  if (g_clearance.reports < 64 && (std::abs(g_clearance.net - g_clearance.logged) >= 4.f || changed)) {
    ++g_clearance.reports;
    g_clearance.logged = g_clearance.net;
    g_clearance.logged_target = target;
    g_clearance.logged_stance = reveal.stance;
    REXLOG_INFO("First-person body: eye ({:.1f},{:.1f},{:.1f}) from {}, {} stance, upper body offset {:.1f} cm (setting {:.1f}), torso clearance shift {:.1f} cm (required {:.1f})",
                eye[0], eye[1], eye[2], source, reveal.stance == kTwoHanded ? "two-handed" : "one-handed",
                offset, target, g_clearance.shift, required);
  }
  // Where the camera sits on the body over time: the check that it stays put.
  if (found && g_clearance.samples < 40 && now - g_clearance.sampled >= std::chrono::seconds(15)) {
    ++g_clearance.samples;
    g_clearance.sampled = now;
    REXLOG_INFO("First-person body sample: eye ({:.1f},{:.1f},{:.1f}), {} stance, upper body offset {:.1f} cm, net upper body move {:.1f} cm",
                eye[0], eye[1], eye[2], reveal.stance == kTwoHanded ? "two-handed" : "one-handed",
                offset, -g_clearance.net);
  }
  return g_clearance.net;
}
// The cleared colour bit means "native hid the body from its own camera".
// Reject the cases where that does not mean a first-person view:
// - player+4860 (MP Infection) hides the body from every camera;
// - sub_8251F4B0 clears the whole byte for player+204 states 1/3/5/6;
// - native first person is "camera vector +172 within 30 cm" (sub_822148C8),
//   which a wall-squeezed third-person camera or the end of a roll also meets.
//   Any nonzero camera offset (+160: the mod's third person, rolls) is external.
bool NativeFirstPerson(uint8_t* base, uint32_t player) {
  if (!Readable(player, 4864)) return false;
  if (REX_LOAD_U8(player + 4860) != 0) return false;
  switch (REX_LOAD_U32(player + 204)) {
    case 1: case 3: case 5: case 6: return false;
    default: break;
  }
  // With third person on, its genuine first-person moments (zoom, Data Thief,
  // binoculars) clear the offset, so they still get the first-person body.
  const auto mode = third_person::PlayerCameraMode();
  if (mode && Readable(mode + 160, 12)) {
    for (unsigned k = 0; k < 3; ++k)
      if (std::abs(LoadFloat(base, mode + 160 + k * 4)) > 0.01f) return false;
  }
  return true;
}

// Handedness of the weapon in one hand: definition+201 (sub_82584350), 1 is
// two-handed. -1 when the hand is empty or the data is not readable.
int Handedness(uint8_t* base, uint32_t weapon) {
  if (!weapon || !Readable(weapon, 864)) return -1;
  const auto definition = REX_LOAD_U32(weapon + 860);
  if (!Readable(definition, 202)) return -1;
  return REX_LOAD_U8(definition + 201);
}
// Stance of the player's held weapons: player+4076 left hand, +4080 right hand
// (the same fields visible_holsters.cpp uses for "equipped").
Stance PlayerStance(uint8_t* base, uint32_t player) {
  if (!Readable(player + 4076, 8)) return kOneHanded;
  return StanceOf(Handedness(base, REX_LOAD_U32(player + 4076)),
                  Handedness(base, REX_LOAD_U32(player + 4080)));
}
}  // namespace

namespace pdz_fp_body {
void Tick() { g_tick.fetch_add(1, std::memory_order_relaxed); }

bool BodyVisible() {
  if (!REXCVAR_GET(pdz_first_person_body)) return false;
  const uint32_t tick = g_tick.load(std::memory_order_relaxed);
  for (auto& slot : g_reveal)
    if (slot.serial.load(std::memory_order_acquire) &&
        tick - slot.tick.load(std::memory_order_relaxed) <= kStaleTicks) return true;
  return false;
}

void BeginVisibility(uint8_t* base, uint32_t player) {
  const auto frame = REX_LOAD_U32(kFrameIndex);
  if (frame > 1) return;
  const auto local = REX_LOAD_U32(kLocalPlayer);
  if (!Readable(local, 968) || REX_LOAD_U32(local + 964) != player) return;
  g_reveal[frame].serial.store(0, std::memory_order_release);
}

void RecordReveal(uint8_t* base, uint32_t player, uint32_t model, uint32_t camera, uint32_t frame) {
  if (frame > 1 || camera >= 4 || !PoolModel(model) || !Readable(model, 4)) return;
  if (!NativeFirstPerson(base, player)) {
    g_reveal[frame].serial.store(0, std::memory_order_release);
    return;
  }
  auto& r = g_reveal[frame];
  r.serial.store(0, std::memory_order_release);
  r.model.store(model, std::memory_order_relaxed);
  r.definition.store(REX_LOAD_U32(model), std::memory_order_relaxed);
  r.camera.store(camera, std::memory_order_relaxed);
  r.tick.store(g_tick.load(std::memory_order_relaxed), std::memory_order_relaxed);
  r.stance.store(PlayerStance(base, player), std::memory_order_relaxed);
  bool eye_valid = false;
  const auto mode = third_person::PlayerCameraMode();
  if (mode && Readable(mode + third_person::kModeCameraPosition, 12)) {
    eye_valid = true;
    for (unsigned k = 0; k < 3; ++k) {
      const auto bits = REX_LOAD_U32(mode + third_person::kModeCameraPosition + k * 4);
      eye_valid &= std::isfinite(std::bit_cast<float>(bits));
      r.eye[k].store(bits, std::memory_order_relaxed);
    }
  }
  r.eye_valid.store(eye_valid, std::memory_order_relaxed);
  uint32_t serial = g_serial.fetch_add(1, std::memory_order_relaxed) + 1;
  if (!serial) serial = g_serial.fetch_add(1, std::memory_order_relaxed) + 1;
  r.serial.store(serial, std::memory_order_release);
}

Draw::Draw(uint8_t* base, uint32_t model, uint32_t graph, uint32_t frameState) : base_(base) {
  // Nearly every draw is another model or another pass: leave those first,
  // before any guest-protection lookup.
  if (!g_scope.active || !g_scope.colour || !PoolModel(model)) return;
  if (!REXCVAR_GET(pdz_first_person_body)) return;
  if (g_reveal[0].model.load(std::memory_order_relaxed) != model &&
      g_reveal[1].model.load(std::memory_order_relaxed) != model) return;
  if (!Readable(model, 68)) return;
  DrawState d;
  d.option = REXCVAR_GET(pdz_first_person_body);
  d.scope = g_scope.active;
  d.colour = g_scope.colour;
  d.camera = g_scope.camera;
  d.model = model;
  d.definition = REX_LOAD_U32(model);
  for (unsigned i = 0; i < 2; ++i)
    if (REX_LOAD_U32(model + 32 + i * 4) == frameState) d.frame = i;
  if (d.frame > 1) return;
  const auto entry = kVisibility + (model - kModelPool) / kModelStride * 8;
  if (!Readable(entry, 4)) return;
  d.visibility = REX_LOAD_U32(entry);
  d.tick = g_tick.load(std::memory_order_relaxed);
  Snapshot reveal;
  if (!Read(d.frame, reveal) || !ShouldEdit(reveal.record, d)) return;
  const auto definition = d.definition;
  if (!Readable(definition, 16) || REX_LOAD_U32(definition + 4) != graph) return;

  const auto skeleton = REX_LOAD_U32(definition + 12);
  if (!Readable(skeleton, 56)) return;
  const auto count = REX_LOAD_U32(skeleton + 48), bind = REX_LOAD_U32(skeleton + 52);
  if (count <= 22 || count > kMaxJoints || count != REX_LOAD_U32(definition + 8) ||
      !Readable(bind, count * 36)) return;
  Skeleton s;
  s.count = count;
  for (unsigned j = 0; j < count; ++j) {
    s.parent[j] = int16_t(REX_LOAD_U16(bind + j * 36 + 24));
    for (unsigned axis = 0; axis < 3; ++axis)
      s.bind[j][axis] = LoadFloat(base, bind + j * 36 + 12 + axis * 4);
  }
  static std::atomic<uint32_t> rejected_skeleton{0};
  if (!Humanoid(s)) {
    if (rejected_skeleton.exchange(skeleton, std::memory_order_relaxed) != skeleton)
      REXLOG_WARN("First-person body: skeleton {:08X} ({} joints) is not the humanoid layout; arms left unchanged",
                  skeleton, count);
    return;
  }
  // Current skin matrices followed by the previous-frame copy used for motion
  // vectors (sub_82625980 reads bone + offset from the same block).
  const auto block = REX_LOAD_U32(model + 60 + d.frame * 4);
  const uint32_t matrices = count * 2, bytes = matrices * 64;
  if (!Readable(block, bytes)) return;
  std::vector<Mat4> skin(matrices);
  for (unsigned m = 0; m < matrices; ++m) skin[m] = LoadMatrix(base, block + m * 64);
  for (const auto& m : skin)
    for (float v : m)
      if (!std::isfinite(v)) return;

  const auto side = ArmMembership(s);
  const float shift = FrameShift(base, reveal, s, skin.data(), model, d.frame);
  saved_.assign(REX_RAW_ADDR(block), REX_RAW_ADDR(block) + bytes);
  EditForFirstPerson(s, side, skin.data(), shift);
  EditForFirstPerson(s, side, skin.data() + count, shift);
  for (unsigned m = 0; m < matrices; ++m)
    for (unsigned k = 0; k < 16; ++k)
      REX_STORE_U32(block + m * 64 + k * 4, std::bit_cast<uint32_t>(skin[m][k]));
  block_ = block;

  static std::atomic<bool> announced{false};
  if (!announced.exchange(true, std::memory_order_relaxed)) {
    unsigned arms = 0;
    for (unsigned j = 0; j < count; ++j) arms += side[j] != 0;
    REXLOG_INFO("First-person body: camera {} colour draw of model {:08X}; {} third-person arm joints collapsed for this view only",
                d.camera, model, arms);
  }
}

Draw::~Draw() {
  if (!block_) return;
  uint8_t* base = base_;
  std::memcpy(REX_RAW_ADDR(block_), saved_.data(), saved_.size());
}
}  // namespace pdz_fp_body

// Native per-camera model loops (driver sub_8261CA68): r4 pass, r7 camera.
REX_EXTERN(__imp__sub_824119A0);
REX_HOOK_RAW(sub_824119A0) {
  const Scope previous = g_scope;
  g_scope = {true, ColourPass(ctx.r4.u32), ctx.r7.u32 & 0xFFu};
  __imp__sub_824119A0(ctx, base);
  g_scope = previous;
}
// Deferred translucent list of the same camera; it is filled by colour passes.
REX_EXTERN(__imp__sub_82412388);
REX_HOOK_RAW(sub_82412388) {
  const Scope previous = g_scope;
  g_scope = {true, true, ctx.r7.u32 & 0xFFu};
  __imp__sub_82412388(ctx, base);
  g_scope = previous;
}
