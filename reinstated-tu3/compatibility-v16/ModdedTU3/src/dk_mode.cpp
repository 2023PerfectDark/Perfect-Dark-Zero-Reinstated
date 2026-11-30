// DK Mode cheat (see dk_mode.h): big heads, long arms and large guns, drawn
// per model draw and restored; and its unlock, three missed headshots while
// aiming at maximum zoom.
//
// TU3 facts used here (StockTU3 generated code; DK Mode research, 29 Nov 2026):
// - A model's skeleton is [definition+12]: joint count +48 (109 for the
//   humanoid, equal to [definition+8]), 36-byte records at +52 (bind position
//   +12, parent s16 +24).
// - [model+60+F*4]: count current skin matrices, then count previous-frame
//   copies (64 bytes, row-major, row vectors, model space relative to the bind
//   pose: a joint sits at bind * K). The head model [character+4104] shares
//   its body's block and world (sub_82411048 copies +40/+44/+60/+64), so a
//   draw of either applies the same edit. [model+40+F*4]: world matrix.
// - Render buffer F: the one whose state [model+32+F*4] is the draw's r6.
// - Held guns: weapon objects at character+4076/+4080 (vtable 0x820C8478,
//   type 4, owner +92); third-person model +72, extra models +1236/+1240.
//   The hands are IK'd onto the gun (sub_82544248), so the gun gets the
//   hands' transform and every grip stays on it. sub_825B74B8 is the weapon's
//   per-frame visibility update (r3 the weapon).
// - Shots: sub_8223FC00 (r3 shooter, r4 weapon, r5 &origin, r6 &aim point,
//   r7 flags, r8 mode, r9 record); her own gun traces return to kGunCallers
//   (as self_shot.cpp). sub_8223E398 (r3 weapon, r4 origin, r5 impact point)
//   runs inside the trace where the bullet stopped.
// - Zoom (player P): P+6816 target fraction (1 = the last step), P+6812 the
//   current zoom amount, P+6804 the step transition timer; the weapon's
//   maximum is [[w+860]+32].
// - Head hits: regions 1 and 2 at [record+52]. Joint world matrix:
//   sub_82413B18(model, joint, scratch, out), position at out+48.
// - Enemy: type 33 and sub_8251EBD0(actor, player) false; health: vtable +332
//   with r4 = 0.
// - Bullet hit areas: sub_8223FC00 queries the entity tree (sub_82261E90). A
//   node (an entity's own at entity+16) passes sub_82261890 when the ray comes
//   within its sphere (+32, radius +44) and the filter ([query+24], bullets
//   0x8223EA98) accepts its entity (+12); [query+28] (0x8223EC50) then makes a
//   hit collector (vtable 0x820973B0: entity +4, record +16, "has a hit" byte
//   +20) and calls the entity's vfunc 156, sub_82544D88 for characters. That
//   runs sub_82522AD0(r3 model, r4 &origin, r5 &direction, r6 collector) for the
//   body (+72) and for the head model (+4104). [model+48] is the inverse world.
//   With Havok shapes ([definition+40], the list shape at +4 of it, children of
//   8 bytes at [list+16], count [list+20]; a child's joint is [child+8]) each
//   child is placed by its joint's skin matrix of simulation frame [0x82FBE3C0],
//   but as a rotation (through a quaternion) and a position: no scale. The
//   child gets it through sub_82996AC0(r3 child, r4 &transform: position +48,
//   in metres); only this test calls that after loading. Every hit it meets
//   goes to sub_824E4A50(r3 collector, r4 body, r5 output): the ray at
//   [collector+8] (from +0, to +16, metres), the fraction at output +20.
// - The shapes (snapshot of a running Nightclub, 92 characters): one triangle
//   mesh per bone of the body model, and for the head model one mesh of the whole
//   head and neck on the neck joint 13 (plus small pieces on 9 or 0, hair too).
//   Otherwise boxes and spheres follow the matrices themselves.
// - The 116-byte hit record: +0 entity, +4/+16 world ray, +28/+40 model-space
//   ray, +52 region, +56 part, +68 point (model space), +80 point (world, by
//   sub_82518E60(entity, &model-space, &world)), +92 normal, +104 squared
//   distance from the ray's start, +108 material, +112 hit.
#include "dk_mode.h"
#include "dk_mode_policy.h"
#include "campaign_gore.h"
#include "death_voice.h"
#include "game_cvars.h"
#include "mousehook.h"
#include "surface_runtime.h"
#include "mod/third_person.h"
#include "generated/default/pdzstocktu3_init.h"
#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/achievements.h>
#include <rex/system/xmemory.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstring>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace dk_policy;
using Clock = std::chrono::steady_clock;

constexpr uint32_t kModelPool = 0x82E75160, kModelStride = 512, kModelCount = 2500;
constexpr uint32_t kWeaponVtable = 0x820C8478;
constexpr uint32_t kWeaponModels[] = {72, 1236, 1240};
constexpr uint32_t kLocalPlayer = 0x82E36228, kSession = 0x82D6BFD8;
constexpr uint32_t kGunCallers[] = {0x825AAEE4, 0x8224444C, 0x8224DA48, 0x8224E110, 0x822558AC};
constexpr uint32_t kTraceRange = 0x82087FA4;  // native bullet range (float)
constexpr uint32_t kMaxActors = 256;
constexpr uint32_t kFrameIndex = 0x82FBE3C0;  // simulation frame: 0 or 1
constexpr uint32_t kBulletCollector = 0x820973B0, kBulletFilter = 0x8223EA98, kBulletTest = 0x8223EC50;
constexpr uint32_t kRecordBytes = 116;
constexpr float kOwnModel = 25.f;     // cm: her own costume pieces share her position
constexpr float kFirstPerson = 30.f;  // cm camera to eye (as render/engine/scene_probe.cpp)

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
float LoadFloat(uint8_t* base, uint32_t address) { return std::bit_cast<float>(REX_LOAD_U32(address)); }
Vec3 LoadVec(uint8_t* base, uint32_t address) {
  return {LoadFloat(base, address), LoadFloat(base, address + 4), LoadFloat(base, address + 8)};
}
Mat4 LoadMatrix(uint8_t* base, uint32_t address) {
  Mat4 m{};
  for (unsigned k = 0; k < 16; ++k) m[k] = LoadFloat(base, address + k * 4);
  return m;
}
void StoreMatrix(uint8_t* base, uint32_t address, const Mat4& m) {
  for (unsigned k = 0; k < 16; ++k) REX_STORE_U32(address + k * 4, std::bit_cast<uint32_t>(m[k]));
}
bool FiniteMatrix(const Mat4& m) {
  return std::all_of(m.begin(), m.end(), [](float v) { return std::isfinite(v); });
}
bool PoolModel(uint32_t model) {
  return model >= kModelPool && (model - kModelPool) % kModelStride == 0 &&
         (model - kModelPool) / kModelStride < kModelCount;
}
// The render buffer of this draw: the model's frame state that matches r6.
int RenderFrame(uint8_t* base, uint32_t model, uint32_t frameState) {
  for (unsigned i = 0; i < 2; ++i)
    if (REX_LOAD_U32(model + 32 + i * 4) == frameState) return int(i);
  return -1;
}
uint32_t LocalPlayer(uint8_t* base) {
  const auto local = REX_LOAD_U32(kLocalPlayer);
  return Readable(local, 968) ? REX_LOAD_U32(local + 964) : 0;
}

// State the draws read (render thread), refreshed by Tick and the award.
std::atomic<bool> g_unlocked{false};
bool Enabled() { return g_unlocked.load(std::memory_order_relaxed) && REXCVAR_GET(pdz_dk_mode); }

// The weapon object whose model sits in each pool slot (written by the weapon
// visibility update, checked again at the draw).
std::array<std::atomic<uint32_t>, kModelCount> g_weapon_of{};

// Humanoid skeletons by address: one cache for the render thread's draws,
// one for the simulation thread's hit tests.
struct Rig {
  uint32_t skeleton = 0, count = 0;
  bool valid = false;
  Skeleton s;
  Layout layout;
};
struct RigCache {
  std::array<Rig, 24> rigs{};
  unsigned next = 0;
};
RigCache g_render_rigs, g_sim_rigs;
const Rig* RigOf(uint8_t* base, uint32_t definition, RigCache& cache) {
  auto& g_rigs = cache.rigs;
  auto& g_next_rig = cache.next;
  if (!Readable(definition, 16)) return nullptr;
  const auto skeleton = REX_LOAD_U32(definition + 12);
  if (!Readable(skeleton, 56)) return nullptr;
  const auto count = REX_LOAD_U32(skeleton + 48), bind = REX_LOAD_U32(skeleton + 52);
  // Props and guns: too few joints for the humanoid, before any caching.
  if (count <= kWrist[1] || count > kMaxJoints || count != REX_LOAD_U32(definition + 8)) return nullptr;
  if (!Readable(bind, count * 36)) return nullptr;
  // The same address may hold another character's skeleton in a later level.
  const auto same = [&](const Rig& r) {
    for (const unsigned j : {kNeck, kHead, kElbow[0], kWrist[0], kWrist[1]})
      if (r.s.bind[j] != LoadVec(base, bind + j * 36 + 12)) return false;
    return true;
  };
  Rig* slot = nullptr;
  for (auto& r : g_rigs)
    if (r.skeleton == skeleton && r.count == count) {
      if (same(r)) return r.valid ? &r : nullptr;
      slot = &r;
    }
  Rig& r = slot ? *slot : g_rigs[g_next_rig++ % g_rigs.size()];
  r = Rig{};
  r.skeleton = skeleton;
  r.count = count;
  r.s.count = count;
  for (unsigned j = 0; j < count; ++j) {
    r.s.parent[j] = int16_t(REX_LOAD_U16(bind + j * 36 + 24));
    r.s.bind[j] = LoadVec(base, bind + j * 36 + 12);
  }
  r.layout = Classify(r.s);
  r.valid = r.layout.head;
  REXLOG_INFO("DK Mode: skeleton {:08X} ({} joints) {}", skeleton, count,
              r.valid ? (r.layout.arms ? "humanoid: head and arms" : "humanoid: head only") : "not humanoid: unchanged");
  return r.valid ? &r : nullptr;
}

// Her own models in her own first-person view keep native proportions (the
// head is hidden there and the first-person body places her arms).
bool OwnFirstPerson(uint8_t* base, uint32_t model, int frame, uint32_t frameState) {
  const auto mode = third_person::PlayerCameraMode();
  if (!mode || !Readable(mode + third_person::kModeCameraPosition, 12) ||
      !Readable(mode + third_person::kModeEyePosition, 12)) return false;
  const Vec3 camera = LoadVec(base, mode + third_person::kModeCameraPosition);
  const Vec3 eye = LoadVec(base, mode + third_person::kModeEyePosition);
  if (!dk_policy::Finite(camera) || !dk_policy::Finite(eye) || Length(Sub(camera, eye)) >= kFirstPerson)
    return false;
  const auto player = LocalPlayer(base);
  if (!player || !Readable(player, 4108)) return false;
  const auto body = REX_LOAD_U32(player + 72);
  if (model == body || model == REX_LOAD_U32(player + 4104)) return true;
  // Her costume pieces draw at her position.
  if (!PoolModel(body) || !Readable(body, 68)) return false;
  const int body_frame = RenderFrame(base, body, frameState);
  if (body_frame < 0) return false;
  const auto own = REX_LOAD_U32(model + 40 + frame * 4), hers = REX_LOAD_U32(body + 40 + body_frame * 4);
  if (!Readable(own, 64) || !Readable(hers, 64)) return false;
  const Vec3 a = LoadVec(base, own + 48), b = LoadVec(base, hers + 48);
  return dk_policy::Finite(a) && dk_policy::Finite(b) && Length(Sub(a, b)) < kOwnModel;
}

// --- Bullet hit areas (simulation thread). ---
// The character whose hit test is open on this thread (0: none).
thread_local uint32_t g_hit_character = 0;
// The pass of its shape test that is running (EnlargedTest). `head` is set
// while head shapes on the neck (all of the head model's, or without a head
// model the body's neck mesh) are tested as the enlarged head: the head joint's
// matrix that places them, and where the neck ends.
struct ShapePass {
  const Rig* rig = nullptr;
  const HitParts* parts = nullptr;
  int pass = -1;
  bool head_model = false;
  const Mat4* head = nullptr;
  Vec3 pivot{}, up{};
};
thread_local ShapePass g_shape_pass;
// Who fired the bullet whose trace is open on this thread (0: none). The
// crosshair and other queries use the same hit test outside any bullet.
thread_local uint32_t g_shooter = 0;
std::atomic<unsigned> g_hit_logs{0}, g_miss_logs{0};

bool EnlargedCharacter(uint8_t* base, uint32_t entity) {
  const auto type = REX_LOAD_U32(entity + 12);
  return (type == 33 || type == 42) && entity != LocalPlayer(base);
}
void StoreVec(uint8_t* base, uint32_t address, const Vec3& v) {
  for (unsigned k = 0; k < 3; ++k) REX_STORE_U32(address + k * 4, std::bit_cast<uint32_t>(v[k]));
}
// Which joints carry bullet shapes, once per model definition.
void LogShapes(uint8_t* base, uint32_t character, uint32_t model, uint32_t definition, const Rig& rig) {
  static std::array<uint32_t, 16> seen{};
  static unsigned count = 0;
  if (count >= seen.size() || std::find(seen.begin(), seen.begin() + count, definition) != seen.begin() + count) return;
  seen[count++] = definition;
  std::string joints;
  const auto holder = REX_LOAD_U32(definition + 40);
  const auto list = Readable(holder, 8) ? REX_LOAD_U32(holder + 4) : 0;
  const auto children = Readable(list, 24) ? REX_LOAD_U32(list + 16) : 0;
  const auto number = children ? std::min(REX_LOAD_U32(list + 20), 256u) : 0;
  if (number && Readable(children, number * 8))
    for (unsigned i = 0; i < number; ++i) {
      const auto shape = REX_LOAD_U32(children + i * 8);
      if (!Readable(shape, 12)) continue;
      const auto joint = REX_LOAD_U32(shape + 8);
      const unsigned part = joint < rig.count ? rig.layout.part[joint] : 0;
      constexpr char kinds[] = {' ', 'h', 'u', 'f', 'w'};  // head, upper arm, forearm, hand
      if (i) joints += ' ';
      joints += std::to_string(joint);
      if (part && part < sizeof(kinds)) joints += kinds[part];
    }
  REXLOG_INFO("DK Mode: hit shapes of character {:08X} model {:08X} (definition {:08X}): {} bone shapes [{}], mesh {:08X}, boxes {:08X}",
              character, model, definition, number, joints, REX_LOAD_U32(definition + 36), REX_LOAD_U32(definition + 32));
}

// --- Missed-headshot unlock (simulation thread). ---
struct ShotState {
  bool active = false;
  uint32_t player = 0, weapon = 0;
  Vec3 origin{}, direction{};
  bool head_hit = false, stopped = false;
  Vec3 stop{};
};
thread_local ShotState g_shot;
std::mutex g_actors_mutex;
std::array<uint32_t, kMaxActors> g_actors{};
unsigned g_actor_count = 0;
unsigned g_misses = 0;
Clock::time_point g_last_miss{};
std::atomic<unsigned> g_zoom_logs{0};

// A guest call needs stack below the hook's.
bool Stack(PPCContext& call, uint8_t* base) {
  if (call.r1.u32 < 4096 || !Readable(call.r1.u32 - 2048, 2048)) return false;
  call.r1.u32 -= 2048;
  return true;
}
float Health(PPCContext ctx, uint8_t* base, uint32_t actor) {
  const auto table = REX_LOAD_U32(actor);
  if (!Readable(table, 336)) return NAN;
  const auto fn = REX_LOAD_U32(table + 332);
  if (fn < 0x82100000 || fn >= 0x82D00000 || !Stack(ctx, base)) return NAN;
  ctx.r3.u64 = actor;
  ctx.r4.u64 = 0;
  REX_CALL_INDIRECT_FUNC(fn);
  return float(ctx.f1.f64);
}
bool Hostile(PPCContext call, uint8_t* base, uint32_t actor, uint32_t player) {
  if (!Stack(call, base)) return false;
  call.r3.u64 = actor;
  call.r4.u64 = player;
  sub_8251EBD0(call, base);
  return !call.r3.u8;
}
// A joint's world position through the native targeting transform.
bool JointWorld(PPCContext call, uint8_t* base, uint32_t model, uint32_t joint, Vec3& out) {
  if (!Stack(call, base)) return false;
  call.r3.u64 = model;
  call.r4.u64 = joint;
  call.r5.u64 = call.r1.u32 + 256;
  call.r6.u64 = call.r1.u32 + 320;
  sub_82413B18(call, base);
  out = LoadVec(base, call.r1.u32 + 368);
  return dk_policy::Finite(out);
}
bool HeadOf(PPCContext& ctx, uint8_t* base, uint32_t actor, Vec3& centre) {
  const auto model = REX_LOAD_U32(actor + 72);
  if (!PoolModel(model) || !Readable(model, 80)) return false;
  const auto definition = REX_LOAD_U32(model);
  if (!Readable(definition, 16)) return false;
  const auto skeleton = REX_LOAD_U32(definition + 12);
  if (!Readable(skeleton, 56)) return false;
  const auto count = REX_LOAD_U32(skeleton + 48), frame = REX_LOAD_U32(0x82FBE3C0);
  if (count <= kHead || count > kMaxJoints || frame > 3 || !REX_LOAD_U32(model + 60) ||
      !Readable(REX_LOAD_U32(skeleton + 52), count * 36) ||
      !Readable(REX_LOAD_U32(model + 60 + frame * 4), count * 64) ||
      !Readable(REX_LOAD_U32(model + 40 + frame * 4), 64)) return false;
  Vec3 neck{}, head{};
  if (!JointWorld(ctx, base, model, kHead, head) || !JointWorld(ctx, base, model, kNeck, neck)) return false;
  const Vec3 at = LoadVec(base, actor + 48);
  if (!dk_policy::Finite(at) || Length(Sub(head, at)) > 300.f) return false;
  centre = HeadCentre(neck, head);
  return true;
}
}  // namespace

namespace pdz_dk_mode {
void Register() {
  rex::system::AchievementInfo info;
  info.id = Achievement;
  info.label = "DK Mode";
  info.description = "Miss three headshots while aiming at maximum zoom. DK Mode unlocked.";
  info.unachieved_description = "Miss three headshots while aiming at maximum zoom.";
  rex::system::RegisterAchievement(std::move(info));
}
void Award() {
  rex::system::UnlockAchievement(Achievement);
  g_unlocked.store(true, std::memory_order_relaxed);
}
bool Unlocked() { return rex::system::IsAchievementUnlocked(Achievement); }
bool Active() { return REXCVAR_GET(pdz_dk_mode) && Unlocked(); }

void Tick() {
  static Clock::time_point next{};
  const auto now = Clock::now();
  if (now < next) return;
  next = now + std::chrono::milliseconds(250);
  g_unlocked.store(Unlocked(), std::memory_order_relaxed);
}

void Reset() {
  std::lock_guard lock(g_actors_mutex);
  g_actor_count = 0;
}
void ActorCreated(uint32_t actor) {
  if (!actor) return;
  std::lock_guard lock(g_actors_mutex);
  for (unsigned i = 0; i < g_actor_count; ++i)
    if (g_actors[i] == actor) return;
  if (g_actor_count < kMaxActors) g_actors[g_actor_count++] = actor;
}
void ActorDestroyed(uint32_t actor) {
  std::lock_guard lock(g_actors_mutex);
  for (unsigned i = 0; i < g_actor_count; ++i)
    if (g_actors[i] == actor) {
      g_actors[i] = g_actors[--g_actor_count];
      return;
    }
}

Draw::Draw(uint8_t* base, uint32_t model, uint32_t graph, uint32_t frameState) : base_(base) {
  // Nearly every draw is a prop: the cheap checks first.
  if (!Enabled() || !PoolModel(model)) return;
  const int frame = RenderFrame(base, model, frameState);
  if (frame < 0) return;
  const auto definition = REX_LOAD_U32(model);
  if (!Readable(definition, 16) || REX_LOAD_U32(definition + 4) != graph) return;
  if (const Rig* rig = RigOf(base, definition, g_render_rigs)) {
    // A character: body, head or costume piece with the humanoid skeleton.
    if (OwnFirstPerson(base, model, frame, frameState)) return;
    const auto block = REX_LOAD_U32(model + 60 + frame * 4);
    const uint32_t count = rig->count, bytes = count * 2 * 64;
    if (!Readable(block, bytes)) return;
    std::vector<Mat4> skin(count * 2);
    for (unsigned m = 0; m < count * 2; ++m) skin[m] = LoadMatrix(base, block + m * 64);
    const bool current = Edit(rig->s, rig->layout, skin.data());
    const bool previous = Edit(rig->s, rig->layout, skin.data() + count);
    if (!current && !previous) return;
    saved_.assign(base + block, base + block + bytes);
    for (unsigned m = 0; m < count * 2; ++m) StoreMatrix(base, block + m * 64, skin[m]);
    address_ = block;
    static std::atomic<bool> announced{false};
    if (!announced.exchange(true, std::memory_order_relaxed))
      REXLOG_INFO("DK Mode: character model {:08X} drawn with a {:.1f}x head{}", model, kHeadScale,
                  rig->layout.arms ? " and long arms" : "");
    return;
  }
  // A held gun: its weapon object, checked again here.
  const auto weapon = g_weapon_of[(model - kModelPool) / kModelStride].load(std::memory_order_relaxed);
  if (!weapon || !Readable(weapon, 1244) || REX_LOAD_U32(weapon) != kWeaponVtable) return;
  bool ours = false;
  for (const uint32_t field : kWeaponModels) ours |= REX_LOAD_U32(weapon + field) == model;
  if (!ours) return;
  const auto owner = REX_LOAD_U32(weapon + 92);
  if (!Readable(owner, 76)) return;
  const auto body = REX_LOAD_U32(owner + 72);
  if (!PoolModel(body) || !Readable(body, 68)) return;
  const int body_frame = RenderFrame(base, body, frameState);
  if (body_frame < 0) return;
  const Rig* rig = RigOf(base, REX_LOAD_U32(body), g_render_rigs);
  if (!rig || !rig->layout.arms || OwnFirstPerson(base, body, body_frame, frameState)) return;
  const auto block = REX_LOAD_U32(body + 60 + body_frame * 4);
  const auto body_world = REX_LOAD_U32(body + 40 + body_frame * 4);
  const auto gun_world = REX_LOAD_U32(model + 40 + frame * 4);
  if (!Readable(block, rig->count * 64) || !Readable(body_world, 64) || !Readable(gun_world, 64)) return;
  std::array<Mat4, 2> arms{LoadMatrix(base, block + kUpper[0] * 64), LoadMatrix(base, block + kUpper[1] * 64)};
  const Vec3 chest = Times(Add(Position(rig->s.bind[kUpper[0]], arms[0]),
                               Position(rig->s.bind[kUpper[1]], arms[1])), .5f);
  const Mat4 world = LoadMatrix(base, body_world), gun = LoadMatrix(base, gun_world);
  if (!dk_policy::Finite(chest) || !FiniteMatrix(world) || !FiniteMatrix(gun)) return;
  const Mat4 large = GunWorld(gun, ToWorld(chest, world));
  if (!FiniteMatrix(large)) return;
  saved_.assign(base + gun_world, base + gun_world + 64);
  StoreMatrix(base, gun_world, large);
  address_ = gun_world;
  static std::atomic<bool> announced{false};
  if (!announced.exchange(true, std::memory_order_relaxed))
    REXLOG_INFO("DK Mode: gun model {:08X} of weapon {:08X} (holder {:08X}) drawn {:.1f}x from the holder's chest",
                model, weapon, owner, kReach);
}

Draw::~Draw() {
  if (!address_) return;
  std::memcpy(base_ + address_, saved_.data(), saved_.size());
}

HitTest::HitTest(uint8_t* base, uint32_t character) : previous_(g_hit_character) {
  g_hit_character = 0;
  if (Enabled() && Readable(character, 4108) && EnlargedCharacter(base, character)) g_hit_character = character;
}

HitTest::~HitTest() { g_hit_character = previous_; }

Shot::Shot(PPCContext& ctx, uint8_t* base) : ctx_(ctx), base_(base), previous_(g_shooter) {
  g_shooter = ctx.r3.u32;
  if (g_shot.active || !pdz_input::Supported() || g_unlocked.load(std::memory_order_relaxed)) return;
  if ((ctx.r7.u32 & ~8u) != 0 || ctx.r8.u32 == 1 || ctx.r9.u32 != 0) return;
  const auto player = LocalPlayer(base);
  if (!player || ctx.r3.u32 != player || !Readable(player, 6828)) return;
  const auto weapon = ctx.r4.u32;
  if (weapon != REX_LOAD_U32(player + 4076) && weapon != REX_LOAD_U32(player + 4080)) return;
  if (!Readable(weapon, 864) || REX_LOAD_U32(weapon + 92) != player || REX_LOAD_U32(weapon + 12) != 4) return;
  const float target = LoadFloat(base, player + 6816), current = LoadFloat(base, player + 6812);
  if (!(current > .01f)) return;  // not zoomed
  const float timer = LoadFloat(base, player + 6804);
  const auto definition = REX_LOAD_U32(weapon + 860);
  const float maximum = Readable(definition, 36) ? LoadFloat(base, definition + 32) : NAN;
  bool gun = false;
  for (const uint32_t caller : kGunCallers) gun |= uint32_t(ctx.lr) == caller;
  const bool at_max = AtMaximumZoom(target, current, maximum, timer);
  if (g_zoom_logs.fetch_add(1, std::memory_order_relaxed) < 8)
    REXLOG_INFO("DK Mode: zoomed shot (caller {:08X}{}): zoom target {:.3f} current {:.3f} weapon maximum {:.3f} timer {:.3f}: {}",
                uint32_t(ctx.lr), gun ? "" : ", not a counted gun path", target, current, maximum, timer,
                at_max ? "at maximum zoom" : "not at maximum zoom");
  if (!gun || !at_max || pdz_surface::IntroCameraActive() || pdz_surface::EndingCameraActive()) return;
  const auto session = REX_LOAD_U32(kSession);
  if (!Readable(session, 44) || REX_LOAD_U32(session + 40) != 0) return;
  if (!Readable(ctx.r5.u32, 12) || !Readable(ctx.r6.u32, 12)) return;
  const Vec3 origin = LoadVec(base, ctx.r5.u32), aim = LoadVec(base, ctx.r6.u32);
  const Vec3 along = Sub(aim, origin);
  const float length = Length(along);
  if (!dk_policy::Finite(origin) || !(length > 1.f)) return;
  g_shot = {};
  g_shot.active = true;
  g_shot.player = player;
  g_shot.weapon = weapon;
  g_shot.origin = origin;
  g_shot.direction = Times(along, 1.f / length);
  opened_ = true;
}

Shot::~Shot() {
  g_shooter = previous_;
  if (!opened_) return;
  const ShotState shot = g_shot;
  g_shot = {};
  if (shot.head_hit) return;
  uint8_t* base = base_;
  float travelled = shot.stopped ? Dot(Sub(shot.stop, shot.origin), shot.direction) : LoadFloat(base, kTraceRange);
  if (!std::isfinite(travelled) || travelled <= 0.f || travelled > 1.e6f) travelled = 20000.f;
  std::vector<uint32_t> actors;
  {
    std::lock_guard lock(g_actors_mutex);
    actors.assign(g_actors.begin(), g_actors.begin() + g_actor_count);
  }
  uint32_t missed = 0;
  float closest = 0.f;
  for (const auto actor : actors) {
    if (!Readable(actor, 13040) || REX_LOAD_U32(actor + 12) != 33) continue;
    // Cheap pre-filter on the character's position before any native call.
    const Vec3 at = LoadVec(base, actor + 48);
    if (!dk_policy::Finite(at)) continue;
    const float t = Dot(Sub(at, shot.origin), shot.direction);
    if (!(t > 0.f) || t > travelled + 300.f ||
        Length(Sub(at, Add(shot.origin, Times(shot.direction, t)))) > 300.f) continue;
    if (!Hostile(ctx_, base, actor, shot.player) || !(Health(ctx_, base, actor) > 0.f) ||
        pdz_death_voice::KnockoutAnimationActive(base, actor) ||
        (pdz_gore::RemovedParts(base, REX_LOAD_U32(actor + 72)) & 1)) continue;
    Vec3 head{};
    if (!HeadOf(ctx_, base, actor, head) || !NearHead(shot.origin, shot.direction, travelled, head)) continue;
    missed = actor;
    closest = Dot(Sub(head, shot.origin), shot.direction);
    break;
  }
  if (!missed) return;
  const auto now = Clock::now();
  if (now - g_last_miss < std::chrono::duration<float>(kMissSpacingSeconds)) return;
  g_last_miss = now;
  ++g_misses;
  REXLOG_INFO("DK Mode: missed headshot {}/{} at maximum zoom (enemy {:08X}, {:.1f} m away)", g_misses,
              kMissesNeeded, missed, closest / 100.f);
  if (g_misses >= kMissesNeeded && !Unlocked()) {
    REXLOG_INFO("DK Mode: awarding the DK Mode achievement");
    Award();
  }
}

void NoteHit(uint8_t* base, uint32_t victim, uint32_t shooter, uint32_t record) {
  if (!g_shot.active || shooter != g_shot.player || !victim || !Readable(record, 56)) return;
  if (HeadRegion(int32_t(REX_LOAD_U32(record + 52)))) g_shot.head_hit = true;
}
}  // namespace pdz_dk_mode

// --- Bullet hit areas ---
REX_EXTERN(__imp__sub_82522AD0);
namespace {
// One native shape test on a copy of the registers; the FP mode follows it.
bool NativeTest(PPCContext& ctx, uint8_t* base, uint32_t model, uint32_t origin, uint32_t direction,
                uint32_t collector) {
  PPCContext call = ctx;
  call.r1.u32 -= 2048;  // checked by the caller
  call.r3.u64 = model;
  call.r4.u64 = origin;
  call.r5.u64 = direction;
  call.r6.u64 = collector;
  __imp__sub_82522AD0(call, base);
  ctx.fpscr = call.fpscr;
  return call.r3.u8 != 0;
}

// A bullet's shape test of one of the open character's models, with the big
// head and long arms. False: not ours, the native test runs.
bool EnlargedTest(PPCContext& ctx, uint8_t* base) {
  const auto character = g_hit_character;
  if (!character) return false;
  const auto model = ctx.r3.u32, collector = ctx.r6.u32;
  if (!Readable(collector, 28) || REX_LOAD_U32(collector) != kBulletCollector ||
      REX_LOAD_U32(collector + 4) != character) return false;
  const auto body = REX_LOAD_U32(character + 72), head = REX_LOAD_U32(character + 4104);
  if ((model != body && model != head) || !PoolModel(model) || !PoolModel(body)) return false;
  const auto record = REX_LOAD_U32(collector + 16), frame = REX_LOAD_U32(kFrameIndex);
  if (frame > 1 || !Readable(record, kRecordBytes) || !Readable(ctx.r4.u32, 12) || !Readable(ctx.r5.u32, 12))
    return false;
  const auto definition = REX_LOAD_U32(model), block = REX_LOAD_U32(model + 60 + frame * 4);
  if (!Readable(definition, 44) || !REX_LOAD_U32(model + 60)) return false;
  // The head model shares the body's matrices; with no humanoid skeleton of its
  // own it is tested with the body's.
  const Rig* rig = RigOf(base, definition, g_sim_rigs);
  if (!rig && block == REX_LOAD_U32(body + 60 + frame * 4)) rig = RigOf(base, REX_LOAD_U32(body), g_sim_rigs);
  if (!rig || !Readable(block, rig->count * 64)) return false;
  std::vector<Mat4> skin(rig->count);
  for (unsigned m = 0; m < rig->count; ++m) skin[m] = LoadMatrix(base, block + m * 64);
  Edits edits;
  if (!PartEdits(rig->s, rig->layout, skin.data(), edits)) return false;
  LogShapes(base, character, model, definition, *rig);

  if (!REX_LOAD_U32(definition + 40)) {
    // Boxes and spheres follow the matrices: enlarge them for the one test.
    const std::vector<uint8_t> native_block(base + block, base + block + rig->count * 64);
    for (unsigned m = 0; m < rig->count; ++m)
      if (const int i = edits.Of(rig->layout.part[m], rig->layout.side[m]); i >= 0)
        StoreMatrix(base, block + m * 64, Multiply(skin[m], edits.e[i].m));
    __imp__sub_82522AD0(ctx, base);
    std::memcpy(base + block, native_block.data(), native_block.size());
    return true;
  }

  const auto inverse_at = REX_LOAD_U32(model + 48);
  if (!Readable(inverse_at, 64) || ctx.r1.u32 < 8192 || !Readable(ctx.r1.u32 - 4096, 4096)) return false;
  const Mat4 to_model = LoadMatrix(base, inverse_at);
  Mat4 to_world{};
  const Vec3 world_origin = LoadVec(base, ctx.r4.u32), world_direction = LoadVec(base, ctx.r5.u32);
  if (!FiniteMatrix(to_model) || !Invert(to_model, to_world) || !dk_policy::Finite(world_origin) ||
      !dk_policy::Finite(world_direction)) return false;
  const bool head_model = model == head && model != body;
  const HitParts every = PartsToTest(edits, pdz_gore::RemovedParts(base, body));
  const HitParts parts = head_model ? HeadOnly(every) : every;
  const int head_pass = Rotation(skin[kHead]) ? parts.Of(kHeadPart, 0) : -1;
  // Guest memory for the passes' rays: in NativeTest's frame gap, above the
  // callee's parameter area.
  const uint32_t ray = ctx.r1.u32 - 2048 + 512;
  using Record = std::array<uint8_t, kRecordBytes>;
  Record before{};
  std::memcpy(before.data(), base + record, kRecordBytes);
  const bool had_hit = REX_LOAD_U8(collector + 20) != 0;
  const auto reset = [&] {
    std::memcpy(base + record, before.data(), kRecordBytes);
    REX_STORE_U32(record + 104, std::bit_cast<uint32_t>(-1.f));
    REX_STORE_U8(collector + 20, 0);
  };
  Pick pick;
  // Index 0: the hit the collector already had (the body model's, when this is
  // the head model); 1: the bones no part moves; 2...: the parts.
  std::array<Record, 9> records{};
  if (had_hit) {
    records[0] = before;
    // Its point's distance: +104 belongs to the region, which may lie deeper.
    const Vec3 travelled = Sub(LoadVec(base, record + 68), LoadVec(base, record + 28));
    pick.Take(0, int32_t(REX_LOAD_U32(record + 52)), Dot(travelled, travelled));
  }
  bool any = false;
  int nearest_part = -1;
  TraceParts(
      rig->s, rig->layout, parts, skin.data(), Position(world_origin, to_model), Turn(world_direction, to_model),
      [&](int pass, const Vec3& origin, const Vec3& direction, Hit& hit) {
        reset();
        StoreVec(base, ray, Position(origin, to_world));
        StoreVec(base, ray + 16, Turn(direction, to_world));
        if (pass >= 0 && head_model && pass != head_pass) return false;
        g_shape_pass = {rig, &parts, pass, head_model,
                        pass >= 0 && pass == head_pass && (head_model || !head) ? &skin[kHead] : nullptr,
                        edits.head_pivot, edits.head_up};
        NativeTest(ctx, base, model, ray, ray + 16, collector);
        g_shape_pass = {};
        if (!REX_LOAD_U8(collector + 20) || !(LoadFloat(base, record + 104) >= 0.f)) return false;
        hit.region = int32_t(REX_LOAD_U32(record + 52));
        hit.point = LoadVec(base, record + 68);
        hit.normal = LoadVec(base, record + 92);
        return dk_policy::Finite(hit.point) && dk_policy::Finite(hit.normal);
      },
      [&](int pass, const Hit& hit) {
        any = true;
        if (pass >= 0) {
          StoreVec(base, record + 68, hit.point);
          StoreVec(base, record + 92, hit.normal);
          REX_STORE_U32(record + 104, std::bit_cast<uint32_t>(hit.distance2));
          if (const auto entity = REX_LOAD_U32(record)) {
            PPCContext call = ctx;
            call.r1.u32 -= 2048;
            call.r3.u64 = entity;
            call.r4.u64 = record + 68;
            call.r5.u64 = record + 80;
            sub_82518E60(call, base);
            ctx.fpscr = call.fpscr;
          }
        }
        const int index = pass + 2;
        std::memcpy(records[index].data(), base + record, kRecordBytes);
        pick.Take(index, hit.region, hit.distance2);
        nearest_part = pick.point_from - 2;
      });
  // One native test more: it leaves the shared bone shapes where the game would
  // and writes the bullet's own ray in the record.
  reset();
  const bool native_hit = NativeTest(ctx, base, model, ctx.r4.u32, ctx.r5.u32, collector);
  const int32_t native_region = native_hit ? int32_t(REX_LOAD_U32(record + 52)) : 0;
  Record result = pick.Any() ? records[pick.point_from] : before;
  std::memcpy(result.data() + 4, base + record + 4, 48);  // both rays
  if (pick.Any()) std::memcpy(result.data() + 52, records[pick.region_from].data() + 52, 4);
  std::memcpy(base + record, result.data(), kRecordBytes);
  REX_STORE_U8(collector + 20, pick.Any() ? 1 : 0);
  ctx.r3.u64 = any ? 1 : 0;
  // Her own bullets only.
  if (!g_shooter || g_shooter != LocalPlayer(base)) return true;
  const Vec3 from = Position(world_origin, to_model), along = Turn(world_direction, to_model);
  if (!any && g_miss_logs.fetch_add(1, std::memory_order_relaxed) < 40) {
    // How far it passed from the middle of the big head and from the hands.
    const auto passed = [&](const Vec3& at) {
      const float length2 = Dot(along, along);
      const float t = length2 > 0.f ? std::clamp(Dot(Sub(at, from), along) / length2, 0.f, 1.f) : 0.f;
      return Length(Sub(at, Add(from, Times(along, t))));
    };
    const auto wrist = [&](unsigned side) {
      const int i = edits.Of(kHand, uint8_t(side));
      const Vec3 at = Position(rig->s.bind[kWrist[side]], skin[kWrist[side]]);
      return passed(i >= 0 ? Position(at, edits.e[i].m) : at);
    };
    REXLOG_INFO("DK Mode: your bullet met nothing of character {:08X} ({} model): it passed {:.0f} cm from the middle of the big head, {:.0f} and {:.0f} cm from the hands; native size: {}",
                character, head_model ? "head" : "body",
                passed(Add(edits.head_pivot, Times(edits.head_up, kHeadScale * 12.f))), wrist(0), wrist(1),
                native_hit ? "region " + std::to_string(native_region) : std::string("no hit"));
  }
  if (any && g_hit_logs.fetch_add(1, std::memory_order_relaxed) < 120) {
    constexpr const char* names[] = {"", "head", "upper arm", "forearm", "hand"};
    const char* part = any && nearest_part >= 0 && nearest_part < int(parts.count)
                           ? names[parts.p[nearest_part].edit.part] : any ? "body" : "nothing";
    REXLOG_INFO("DK Mode: your bullet on character {:08X} ({} model): {} (region {}, {:.1f} m); native size: {}", character,
                head_model ? "head" : "body", part, any ? pick.region : 0,
                any ? std::sqrt(std::max(pick.point_distance2, 0.f)) / 100.f : 0.f,
                native_hit ? "region " + std::to_string(native_region) : std::string("no hit"));
  }
  return true;
}
}  // namespace

REX_HOOK_RAW(sub_82522AD0) {
  if (EnlargedTest(ctx, base)) return;
  __imp__sub_82522AD0(ctx, base);
}

// A bone's shape is placed for a bullet's shape test: in a pass it does not
// take part in, out of reach. The transform is the test's own stack copy.
REX_EXTERN(__imp__sub_82996AC0);
REX_HOOK_RAW(sub_82996AC0) {
  if (const auto& p = g_shape_pass; p.rig) {
    const auto joint = REX_LOAD_U32(ctx.r3.u32 + 8), to = ctx.r4.u32;
    if (p.head && (p.head_model || joint == kNeck)) {
      // The head's mesh: placed by the head joint instead of the neck.
      const Mat4& m = *p.head;
      for (unsigned r = 0; r < 3; ++r) StoreVec(base, to + r * 16, {m[r * 4], m[r * 4 + 1], m[r * 4 + 2]});
      StoreVec(base, to + 48, {m[12] * .01f, m[13] * .01f, m[14] * .01f});
    } else if (!p.head_model && PassOf(p.rig->s, p.rig->layout, *p.parts, joint) != p.pass) {
      StoreVec(base, to + 48, {kOutOfReach * .01f, -kOutOfReach * .01f, kOutOfReach * .01f});
    }
  }
  __imp__sub_82996AC0(ctx, base);
}

// A hit of the enlarged head below the neck line is the neck, which is not
// enlarged: dropped here, its native size has its own test.
REX_EXTERN(__imp__sub_824E4A50);
REX_HOOK_RAW(sub_824E4A50) {
  if (g_shape_pass.head) {
    const auto input = REX_LOAD_U32(ctx.r3.u32 + 8);
    const Vec3 from = LoadVec(base, input), to = LoadVec(base, input + 16);
    const Vec3 at = Times(Add(from, Times(Sub(to, from), LoadFloat(base, ctx.r5.u32 + 20))), 100.f);
    if (!AboveNeck(at, g_shape_pass.pivot, g_shape_pass.up)) return;
  }
  __imp__sub_824E4A50(ctx, base);
}

// A bullet's walk of the entity tree: branches and characters are kept when the
// ray passes within reach of the enlarged parts, outside the native sphere.
REX_EXTERN(__imp__sub_82261890);
REX_HOOK_RAW(sub_82261890) {
  const auto query = ctx.r3.u32, node = ctx.r4.u32;
  if (Enabled() && REX_LOAD_U32(query + 24) == kBulletFilter && REX_LOAD_U32(query + 28) == kBulletTest) {
    const auto entity = REX_LOAD_U32(node + 12);
    const Vec3 origin = LoadVec(base, query), direction = LoadVec(base, query + 12), centre = LoadVec(base, node + 32);
    const float radius = LoadFloat(base, node + 44);
    if ((!entity || EnlargedCharacter(base, entity)) && !SegmentNear(origin, direction, centre, radius) &&
        SegmentNear(origin, direction, centre, radius + kBoundsMargin)) {
      // What sub_82261890 does with a node its sphere test keeps.
      if (entity) {
        ctx.r3.u64 = entity;
        sub_82519DA0(ctx, base);
        if (ctx.r3.u8) {
          ctx.r3.u64 = entity;
          ctx.r4.u64 = REX_LOAD_U32(query + 32);
          sub_8223EA98(ctx, base);
        } else {
          ctx.r3.u64 = 0;
        }
      } else {
        ctx.r3.u64 = 1;
      }
      return;
    }
  }
  __imp__sub_82261890(ctx, base);
}

// The weapon's per-frame visibility update: which weapon each gun model is.
REX_EXTERN(__imp__sub_825B74B8);
REX_HOOK_RAW(sub_825B74B8) {
  const auto weapon = ctx.r3.u32;
  if (Enabled() && Readable(weapon, 1244) && REX_LOAD_U32(weapon) == kWeaponVtable)
    for (const uint32_t field : kWeaponModels) {
      const auto model = REX_LOAD_U32(weapon + field);
      if (PoolModel(model)) g_weapon_of[(model - kModelPool) / kModelStride].store(weapon, std::memory_order_relaxed);
    }
  __imp__sub_825B74B8(ctx, base);
}

// Where the open shot stopped (its impact point), before any ricochet traces.
REX_EXTERN(__imp__sub_8223E398);
REX_HOOK_RAW(sub_8223E398) {
  if (g_shot.active && !g_shot.stopped && ctx.r3.u32 == g_shot.weapon && Readable(ctx.r5.u32, 12)) {
    const Vec3 stop = LoadVec(base, ctx.r5.u32);
    if (dk_policy::Finite(stop)) {
      g_shot.stop = stop;
      g_shot.stopped = true;
    }
  }
  __imp__sub_8223E398(ctx, base);
}
