// "Intrusive Thoughts Wins Again" (see self_shot.h).
//
// Native bullet path (TU3):
// - sub_8223FC00(r3 shooter, r4 weapon, r5 &origin, r6 &end, r7 flags, r8 mode,
//   r9 out-record) traces one bullet or pellet. Its entity filter
//   (sub_8223EA98) rejects the shooter and anything she owns unless flag 0x20
//   is set (the MagSec ricochet sets it natively).
// - Each character is hit-tested by vfunc 156 = sub_82544D88(r3 entity, r4
//   context, r6 collector), filling one 116-byte record ([collector+16]) whose
//   +52 is the hit region; when several volumes are pierced,
//   sub_82241090(current, new) picks the region (head beats body beats limbs).
// - Accepted hits go to the native bullet hit sub_82549040(victim, weapon,
//   shooter, record): damage (difficulty, shields, Modern rules), pain, blood,
//   death and the invincibility clamp all stay native, and the bullet stops.
// Regions: 14/15/16 left hip/knee/foot, 17/18/19 right.
#include "self_shot.h"
#include "dk_mode.h"
#include "first_person_body.h"
#include "game_cvars.h"
#include "surface_runtime.h"
#include "generated/default/pdzstocktu3_init.h"
#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/achievements.h>
#include <rex/system/xmemory.h>
#include <atomic>
#include <bit>
#include <cmath>
#include <utility>

REXCVAR_DEFINE_BOOL(pdz_self_shot, true, "Gameplay",
                    "With the first-person body showing, your own shots aimed down at your legs can hit them");

namespace {
constexpr uint32_t kLocalPlayer = 0x82E36228;  // +964: local player
constexpr uint32_t kSession = 0x82D6BFD8;      // +40: 0 in solo campaign
constexpr uint32_t kHitShooter = 0x20;         // sub_8223FC00 flag: may hit the shooter
constexpr float kSteepestAim = -0.6f;          // shot direction y must be below this
constexpr float kEyeDistance = 60.f;           // cm: shot origin near her eye
// Return addresses of her own gun traces: default guns, KSI-74, DY357,
// MagSec, DEF-12 pellets (melee, the Shockwave, launchers never qualify).
constexpr uint32_t kGunCallers[] = {0x825AAEE4, 0x8224444C, 0x8224DA48, 0x8224E110, 0x822558AC};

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
float LoadFloat(uint8_t* base, uint32_t address) {
  return std::bit_cast<float>(REX_LOAD_U32(address));
}
bool LoadVec(uint8_t* base, uint32_t address, float out[3]) {
  if (!Readable(address, 12)) return false;
  for (unsigned k = 0; k < 3; ++k) {
    out[k] = LoadFloat(base, address + k * 4);
    if (!std::isfinite(out[k])) return false;
  }
  return true;
}
bool LegRegion(int32_t region) { return region >= 14 && region <= 19; }

// The local player whose shot is armed on this thread (0: none).
thread_local uint32_t g_armed = 0;
// Her hit test is running for the armed shot: legs outrank other regions.
thread_local bool g_legs_first = false;
std::atomic<bool> g_logged_arm{false};

// Her own gun shot, aimed steeply down from her eye, while the first-person
// body shows her in solo campaign.
uint32_t ArmedPlayer(const PPCContext& ctx, uint8_t* base) {
  if (!REXCVAR_GET(pdz_self_shot) || !REXCVAR_GET(pdz_first_person_body)) return 0;
  const uint32_t flags = ctx.r7.u32;
  if ((flags & ~8u) != 0 || ctx.r8.u32 == 1 || ctx.r9.u32 != 0) return 0;
  bool gun = false;
  for (const uint32_t caller : kGunCallers) gun |= uint32_t(ctx.lr) == caller;
  if (!gun || pdz_surface::IntroCameraActive() || pdz_surface::EndingCameraActive()) return 0;
  const auto session = REX_LOAD_U32(kSession);
  if (!Readable(session, 44) || REX_LOAD_U32(session + 40) != 0) return 0;
  const auto local = REX_LOAD_U32(kLocalPlayer);
  if (!Readable(local, 968)) return 0;
  const auto player = REX_LOAD_U32(local + 964);
  if (!player || ctx.r3.u32 != player || !Readable(player, 6568)) return 0;
  const auto weapon = ctx.r4.u32;
  if (weapon != REX_LOAD_U32(player + 4076) && weapon != REX_LOAD_U32(player + 4080)) return 0;
  if (!Readable(weapon, 96) || REX_LOAD_U32(weapon + 92) != player || REX_LOAD_U32(weapon + 12) != 4) return 0;
  const auto health = REX_LOAD_U32(player + 6560);
  if (!Readable(health, 984) || !(LoadFloat(base, health + 980) > 0.f)) return 0;
  if (!pdz_fp_body::BodyVisible()) return 0;
  float origin[3], end[3], eye[3];
  if (!LoadVec(base, ctx.r5.u32, origin) || !LoadVec(base, ctx.r6.u32, end)) return 0;
  const auto camera = REX_LOAD_U32(player + 6564);
  if (!Readable(camera, 960) || !LoadVec(base, camera + 948, eye)) return 0;
  const float dx = end[0] - origin[0], dy = end[1] - origin[1], dz = end[2] - origin[2];
  const float length = std::sqrt(dx * dx + dy * dy + dz * dz);
  if (!(length > 1.f) || !(dy / length < kSteepestAim)) return 0;
  const float ex = origin[0] - eye[0], ey = origin[1] - eye[1], ez = origin[2] - eye[2];
  if (!(ex * ex + ey * ey + ez * ez < kEyeDistance * kEyeDistance)) return 0;
  return player;
}
}  // namespace

namespace pdz_self_shot {
void Register() {
  rex::system::AchievementInfo info;
  info.id = Achievement;
  info.label = "Intrusive Thoughts Wins Again";
  info.description =
      "Shoot yourself in the leg in first person with the first-person body showing. Invisibility unlocked.";
  info.unachieved_description = "Look down. Don't do it.";
  rex::system::RegisterAchievement(std::move(info));
}
void Award() { rex::system::UnlockAchievement(Achievement); }
bool Unlocked() { return rex::system::IsAchievementUnlocked(Achievement); }

Arm::Arm(PPCContext& ctx, uint8_t* base) : previous_(g_armed) {
  // Nested traces (e.g. a ricochet inside this one) start unarmed.
  g_armed = ArmedPlayer(ctx, base);
  if (!g_armed) return;
  ctx.r7.u64 = ctx.r7.u32 | kHitShooter;
  if (!g_logged_arm.exchange(true, std::memory_order_relaxed))
    REXLOG_INFO("Self-shot: first-person shot aimed at her own legs may hit them (caller {:08X})",
                uint32_t(ctx.lr));
}
Arm::~Arm() { g_armed = previous_; }

bool RefuseHit(uint8_t* base, uint32_t victim, uint32_t shooter, uint32_t record) {
  if (!g_armed || victim != g_armed || shooter != g_armed) return false;
  const int32_t region = Readable(record + 52, 4) ? int32_t(REX_LOAD_U32(record + 52)) : -1;
  if (!LegRegion(region)) {
    REXLOG_WARN("Self-shot: refused a hit on her own region {} (only legs may be hit)", region);
    return true;
  }
  REXLOG_INFO("Self-shot: she shot herself in the leg (region {})", region);
  if (!Unlocked()) {
    REXLOG_INFO("Self-shot: awarding Intrusive Thoughts Wins Again (Invisibility unlocked)");
    Award();
  }
  return false;
}
}  // namespace pdz_self_shot

// Character hit test (vfunc 156). During her armed shot, a test of her own
// body may only report a leg: legs win the region choice, and any other region
// (the eye sits inside her head volume) is dropped as a miss.
REX_EXTERN(__imp__sub_82544D88);
REX_HOOK_RAW(sub_82544D88) {
  // DK Mode: the character's hit areas follow its big head and long arms
  // for this test (dk_mode.cpp); restored when the test returns.
  const pdz_dk_mode::HitTest dkHit(base, ctx.r3.u32);
  if (!g_armed || ctx.r3.u32 != g_armed) {
    __imp__sub_82544D88(ctx, base);
    return;
  }
  const uint32_t collector = ctx.r6.u32;
  g_legs_first = true;
  __imp__sub_82544D88(ctx, base);
  g_legs_first = false;
  if (!ctx.r3.u32) return;
  const uint32_t record = Readable(collector + 16, 4) ? REX_LOAD_U32(collector + 16) : 0;
  const int32_t region = record && Readable(record + 52, 4) ? int32_t(REX_LOAD_U32(record + 52)) : -1;
  if (!LegRegion(region)) ctx.r3.u64 = 0;
}

// Region choice when one bullet pierces several of a character's volumes
// (leaf: r3 current, r4 new -> replace?). Natively head > body > limbs.
REX_EXTERN(__imp__sub_82241090);
REX_HOOK_RAW(sub_82241090) {
  if (!g_legs_first) {
    __imp__sub_82241090(ctx, base);
    return;
  }
  const int32_t current = int32_t(ctx.r3.u32), next = int32_t(ctx.r4.u32);
  ctx.r3.u64 = LegRegion(next) && !LegRegion(current) ? 1 : 0;
}
