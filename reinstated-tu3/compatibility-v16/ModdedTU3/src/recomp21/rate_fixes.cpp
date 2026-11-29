// TU3 port: state/layout and RNG call sites audited against generated code.
// Door correction intentionally remains in Reinstated game_patches.cpp.
// rate_fixes.cpp - per-frame steps Rare tuned for 30 fps, kept at that rate above 30 fps.
//
// Ported via recomp 2.1 from PerfectDarkZeroRestored (MIT), src/mod/rate_fixes.cpp.
// Launch functions 825C1108 / 826F2B28 map to TU3 825D0B28 / 82702860.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>

#include "guest_memory.h"

REXCVAR_DEFINE_BOOL(pdz_fix_turret_rate, true, "Gameplay",
                    "Bridge's ship turret aims at Rare's 30 fps speed above 30 fps")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);
REXCVAR_DEFINE_BOOL(pdz_fix_idle_fidget_rate, true, "Gameplay",
                    "Gun idle fidgets come at Rare's 30 fps rate above 30 fps")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);
REXCVAR_DEFINE_BOOL(pdz_fix_screen_flicker_rate, true, "Gameplay",
                    "Framebuffer-effect screen flicker starts at Rare's 30 fps rate above 30 fps")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

REX_EXTERN(__imp__sub_825D0B28); // TU3 DP_Turret update
REX_EXTERN(__imp__sub_82702860); // TU3 rand01

namespace
{
  using namespace pdz_recomp21_guest;

  constexpr double kRareHz = 30.0;

  // Frames of Rare's 30 fps in this frame; 0 when not above 30 fps.
  double Steps30(uint8_t *base)
  {
    const float dt = LoadF(base, kFrameDt);
    if (!std::isfinite(dt) || dt <= 0.0f || dt >= 1.0f / 30.5f)
    {
      return 0.0;
    }
    return double(dt) * kRareHz;
  }

  void LogOnce(std::atomic<bool> &flag, const char *what, double steps)
  {
    if (!flag.exchange(true, std::memory_order_relaxed))
    {
      REXLOG_INFO("rate_fixes: {} at Rare's 30 fps rate ({:.0f} fps)", what, kRareHz / steps);
    }
  }

  // ---- turret (sub_825D0B28; offsets as TU3) ----
  constexpr uint32_t kTurretState = 944;
  constexpr uint32_t kTurretYaw = 956;
  constexpr uint32_t kTurretPitch = 960;
  constexpr uint32_t kTurretYawTarget = 964;
  constexpr uint32_t kTurretPitchTarget = 968;
  constexpr uint32_t kTurretWait = 972;
  constexpr float kYawShare = 0.1f;   // [820E0F78]
  constexpr float kPitchShare = 0.2f; // [82075FA4]
  constexpr float kYawDone = 1.0f;    // state 2 -> 3
  constexpr float kAimDone = 0.1f;    // state 3 -> 4
  std::atomic<bool> g_turret_logged{false};

  float RateShare(float k, double steps)
  {
    return float(1.0 - std::pow(1.0 - double(k), steps));
  }

  // ---- per-frame chances: rand01() < p ----
  struct Roll
  {
    const char *name;
    uint32_t lr;  // the rand01 call's return address
    float chance; // Rare's per-frame p
    std::atomic<bool> logged{false};
  };
  Roll g_fidget{"idle fidget", 0x824FAA84, 0.005f};   // sub_824FA578, [820EC528]
  Roll g_flicker{"screen flicker", 0x825F549C, 0.01f}; // sub_825F5290, [8208DCE4]

  void RateRoll(Roll &roll, PPCContext &ctx, uint8_t *base)
  {
    const double steps = Steps30(base);
    if (steps <= 0.0)
    {
      return;
    }
    // Under p with chance p' = 1 - (1 - p)^steps.
    const double p_now = 1.0 - std::pow(1.0 - double(roll.chance), steps);
    if (p_now > 0.0)
    {
      ctx.f1.f64 = double(float(ctx.f1.f64 * (double(roll.chance) / p_now)));
      LogOnce(roll.logged, roll.name, steps);
    }
  }
} // namespace

REX_HOOK_RAW(sub_825D0B28)
{
  const uint32_t turret = ctx.r3.u32;
  if (!IsPointer(turret) || !REXCVAR_GET(pdz_fix_turret_rate))
  {
    __imp__sub_825D0B28(ctx, base);
    return;
  }
  const double steps = double(ctx.f1.f64) * kRareHz;
  const uint32_t s0 = Load32(base, turret + kTurretState);
  const float y0 = LoadF(base, turret + kTurretYaw);
  const float p0 = LoadF(base, turret + kTurretPitch);
  const float w0 = LoadF(base, turret + kTurretWait);
  __imp__sub_825D0B28(ctx, base);
  if (!(steps > 0.0 && steps < 0.999))
  {
    return;
  }
  const uint32_t s1 = Load32(base, turret + kTurretState);
  const float y1 = LoadF(base, turret + kTurretYaw);
  const float p1 = LoadF(base, turret + kTurretPitch);
  const float ky = RateShare(kYawShare, steps), kp = RateShare(kPitchShare, steps);
  const float ty = LoadF(base, turret + kTurretYawTarget), tp = LoadF(base, turret + kTurretPitchTarget);
  float y = y1, p = p1;
  bool fixed = false;
  if (s0 == 0 && (y1 != y0 || p1 != p0))
  {
    y = (0.0f - y0) * ky + y0; // back to centre
    p = (0.0f - p0) * kp + p0;
    fixed = true;
  }
  else if (s0 == 2 && y1 != y0)
  {
    y = (ty - y0) * ky + y0; // yaw only
    fixed = true;
    if (s1 != 2 && !(std::fabs(ty - y) < kYawDone))
    {
      Store32(base, turret + kTurretState, 2);
      StoreF(base, turret + kTurretWait, w0);
    }
  }
  else if (s0 == 3 && (y1 != y0 || p1 != p0))
  {
    y = (ty - y0) * ky + y0; // both
    p = (tp - p0) * kp + p0;
    fixed = true;
    if (s1 != 3 && !(std::fabs(ty - y) < kAimDone && std::fabs(tp - p) < kAimDone))
    {
      Store32(base, turret + kTurretState, 3);
      StoreF(base, turret + kTurretWait, w0);
    }
  }
  if (fixed)
  {
    StoreF(base, turret + kTurretYaw, y);
    StoreF(base, turret + kTurretPitch, p);
    LogOnce(g_turret_logged, "turret aim", steps);
  }
}

REX_HOOK_RAW(sub_82702860)
{
  const uint32_t lr = uint32_t(ctx.lr);
  __imp__sub_82702860(ctx, base);
  if (lr == g_fidget.lr)
  {
    if (REXCVAR_GET(pdz_fix_idle_fidget_rate))
    {
      RateRoll(g_fidget, ctx, base);
    }
  }
  else if (lr == g_flicker.lr)
  {
    if (REXCVAR_GET(pdz_fix_screen_flicker_rate))
    {
      RateRoll(g_flicker, ctx, base);
    }
  }
}
