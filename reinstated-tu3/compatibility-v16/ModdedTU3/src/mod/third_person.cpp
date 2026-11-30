// Third-person camera mod. See README.md next to this file.
//
// Mode id 0 (TU3 vtable 82095EF0, update sub_82214C48) is the gameplay camera. It
// carries a camera-local offset vector at +160/+164/+168: when it is nonzero
// the camera is moved by it (with a collision ray pulling it back in). Rolls
// animate this offset (~cm, z < 0 = behind) and reset it to zero after.
// pdz_tp_enable forces the offset every frame; bind_third_person toggles it.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>

#include <rex/hook.h>
#include <rex/ui/keybinds.h>

#include "../game_constants.h"
#include "../game_cvars.h"
#include "../game_patches.h"
#include "../climb_camera.h"
#include "third_person.h"
#include "../surface_runtime.h"
#include "../mousehook.h"
#include "breathing_motion.h"
#include "../nightclub_dance.h"
#include "landing_motion.h"
#include "../weapon_rules.h"

REX_EXTERN(__imp__sub_82214C48);
REX_EXTERN(__imp__sub_82647A08);
REX_EXTERN(__imp__sub_825C1BC0);
REX_EXTERN(__imp__sub_82637FB0);
REX_EXTERN(sub_82259B80);

namespace
{
  uint32_t LoadBe32(const uint8_t *base, uint32_t address)
  {
    const uint8_t *p = base + address;
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3];
  }

  float LoadBeFloat(const uint8_t *base, uint32_t address)
  {
    const uint32_t bits = LoadBe32(base, address);
    float value;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
  }

  void StoreBeFloat(uint8_t *base, uint32_t address, float value)
  {
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    uint8_t *p = base + address;
    p[0] = uint8_t(bits >> 24);
    p[1] = uint8_t(bits >> 16);
    p[2] = uint8_t(bits >> 8);
    p[3] = uint8_t(bits);
  }

  // Gameplay camera mode fields. Before its update: the offset vector and the
  // vertical FOV (58 degrees * player zoom factor, from the previous frame).
  // After its update: final camera position, look point (eye + view rotation *
  // (0, 0, kLookDistance)) and this frame's eye position.
  constexpr uint32_t kCameraPosition = 4;
  constexpr uint32_t kLookPoint = 16;
  constexpr uint32_t kFov = 112;
  constexpr uint32_t kOffset = 160;
  constexpr uint32_t kEyePosition = 188;
  constexpr double kLookDistance = 1000.0;

  // Zoom is detected from the FOV: enter as soon as it drops below the FOV
  // scale the previous update multiplied by its zoom (pdz_fov, or pdz_tp_fov
  // in third person; originally 58), leave only once it is fully back; the gap
  // keeps the camera from flapping at a threshold.
  constexpr uint32_t kFovScaleAddress = 0x820EAF40;  // game_patches.cpp
  constexpr float kZoomEnter = 1.0f, kZoomExit = 0.3f;
  float g_fov_scale = 58.0f;
  bool g_zoomed = false;

  // pdz_tp_zoom_mode values.
  constexpr int32_t kZoomKeep = 0;
  constexpr int32_t kZoomFirstPerson = 1;
  constexpr int32_t kZoomForward = 2;

  // Gameplay camera mode we last wrote our offset into, so that turning the
  // mod off can put that camera back in the head once.
  uint32_t g_offset_mode = 0;
  std::atomic<uint32_t> g_player_mode{0};

  // Mode id 0 is also used by other camera controllers (the CamSpy has its own).
  // Only the player's camera gets the offset: the player class has
  // sub_825AAEF0 ("camera near the eyes", used by held items) at vtable +744.
  constexpr uint32_t kPlayerVtblCameraNear = 748;
  constexpr uint32_t kPlayerCameraNearFunc = 0x825AAEF0;

  bool IsPlayer(const uint8_t *base, uint32_t object)
  {
    if (!object)
    {
      return false;
    }
    const uint32_t vtbl = LoadBe32(base, object);
    if (vtbl < GameConstants::kImageBase || vtbl >= GameConstants::kImageBase + GameConstants::kImageSize)
    {
      return false;
    }
    return LoadBe32(base, vtbl + kPlayerVtblCameraNear) == kPlayerCameraNearFunc;
  }

  int64_t SteadyMs()
  {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
  }

  // Gadget updates are not called every frame; treat a gadget as in use for a
  // short while after its last update.
  constexpr std::chrono::milliseconds kGadgetHold{150};

  // The Data Thief's hacking screen lives on its first-person model, which is
  // only used while the camera is in the head. Stamped by its update.
  std::atomic<int64_t> g_data_thief_active_ms{INT64_MIN / 2};

  bool DataThiefNeedsFirstPerson()
  {
    return REXCVAR_GET(pdz_tp_auto_fp_gadgets) &&
           SteadyMs() - g_data_thief_active_ms.load(std::memory_order_relaxed) < kGadgetHold.count();
  }

  // Binoculars (AudioScope): object and time of their last update.
  std::atomic<int64_t> g_binoculars_active_ms{INT64_MIN / 2};
  std::atomic<uint32_t> g_binoculars_object{0};

  bool BinocularsActive()
  {
    return SteadyMs() - g_binoculars_active_ms.load(std::memory_order_relaxed) < kGadgetHold.count();
  }

  // The AudioScope keeps two {ref, target} pairs: +1380/+1384 is the lock,
  // +1388/+1392 the target under the reticle. +1384 is set for exactly as long
  // as a lock holds. The target's position is at +48.
  constexpr uint32_t kBinocularsLockTarget = 1384;
  constexpr uint32_t kTargetPosition = 48;

  uint32_t BinocularsLockTarget(const uint8_t *base)
  {
    const uint32_t binoculars = g_binoculars_object.load(std::memory_order_relaxed);
    return binoculars ? LoadBe32(base, binoculars + kBinocularsLockTarget) : 0;
  }

  // Wall collision. The game sweeps a sphere from the eye to the offset camera
  // position and moves a separate camera vector (+172) towards the result at a
  // limited speed (sub_82637FB0); the camera is eye + basis * that vector. It
  // could stay caught on walls and ceilings. Instead the mod casts its own ray
  // each frame and writes the camera vector itself.
  constexpr uint32_t kCameraVector = 172;
  // In sub_82214C48's frame: the camera-local x, y, z axes in world space.
  constexpr uint32_t kCallerBasis = 240;
  // Ray hit collector, built like sub_82214C48 does: vtable, +4 and +108
  // cleared, then vtbl+12 resets it. vtbl+8 = has hit, +80 = hit fraction.
  constexpr uint32_t kRayCollectorVtbl = 0x82090738;
  constexpr uint32_t kRayLayer = 16; // the game's camera collision layer
  constexpr float kWallMargin = 20.0f; // keep the near plane out of the wall
  constexpr double kEaseOutPerSecond = 8.0;

  // Gameplay camera mode inside its update while it carries our offset.
  uint32_t g_collision_mode = 0;
  // Fraction of the offset in use: snaps in when a wall gets close, eases back
  // out when it is gone.
  float g_fraction = 1.0f;
  bool g_fraction_valid = false;
  std::chrono::steady_clock::time_point g_fraction_time;

  // Returns r3; 0 if the method can't be resolved.
  uint32_t CallVirtual(PPCContext &ctx, uint8_t *base, uint32_t object, uint32_t slot)
  {
    PPCFunc *fn = rex::runtime::ResolveIndirectFunction(LoadBe32(base, LoadBe32(base, object) + slot));
    if (!fn)
    {
      return 0;
    }
    ctx.r3.u64 = object;
    fn(ctx, base);
    return ctx.r3.u32;
  }

  // How far along eye -> end the camera can go before it hits something (0..1).
  float FreeFraction(PPCContext &ctx, uint8_t *base, const float eye[3], const float end[3])
  {
    float length2 = 0.0f;
    for (int i = 0; i < 3; ++i)
    {
      length2 += (end[i] - eye[i]) * (end[i] - eye[i]);
    }
    const float length = std::sqrt(length2);
    if (length < 1.0f)
    {
      return 1.0f;
    }

    // Scratch below the caller's frame; the callees build their frames under sp.
    rex::CallFrame frame(ctx);
    const uint32_t sp = (ctx.r1.u32 - 0x400) & ~0xFu;
    const uint32_t from = sp + 0x200;
    const uint32_t to = sp + 0x210;
    const uint32_t collector = sp + 0x280;
    frame.ctx.r1.u64 = sp;
    for (uint32_t i = 0; i < 3; ++i)
    {
      StoreBeFloat(base, from + i * 4, eye[i]);
      StoreBeFloat(base, to + i * 4, end[i]);
    }
    std::memset(base + collector, 0, 0x100);
    const uint32_t vtbl = kRayCollectorVtbl;
    for (int i = 0; i < 4; ++i)
    {
      base[collector + i] = uint8_t(vtbl >> (24 - 8 * i));
    }
    CallVirtual(frame.ctx, base, collector, 12);

    frame.ctx.r3.u64 = kRayLayer;
    frame.ctx.r4.u64 = from;
    frame.ctx.r5.u64 = to;
    frame.ctx.r6.u64 = collector;
    frame.ctx.r7.u64 = 1;
    sub_82259B80(frame.ctx, base);

    if ((CallVirtual(frame.ctx, base, collector, 8) & 0xFF) == 0)
    {
      return 1.0f;
    }
    const float hit = LoadBeFloat(base, collector + 80);
    if (!(hit >= 0.0f && hit <= 1.0f))
    {
      return 1.0f;
    }
    return std::max(0.0f, hit - kWallMargin / length);
  }
} // namespace

REX_HOOK_RAW(sub_82214C48)
{
  const uint32_t mode = ctx.r3.u32;
  const uint32_t target = ctx.r4.u32;
  const float camera_dt = float(ctx.f1.f64);

  const bool is_player = IsPlayer(base, target);
  if(is_player)g_player_mode.store(mode,std::memory_order_relaxed);
  const float fov = LoadBeFloat(base, mode + kFov);
  if (is_player && fov > 0.0f)
  {
    g_zoomed = g_zoomed ? fov < g_fov_scale - kZoomExit : fov < g_fov_scale - kZoomEnter;
  }
  // A zoom that starts with the binoculars counts as a binocular zoom until it
  // ends.
  static bool binoculars_zoom = false;
  binoculars_zoom = g_zoomed && (binoculars_zoom || BinocularsActive());
  int32_t zoom_mode = kZoomKeep;
  if (g_zoomed)
  {
    zoom_mode = binoculars_zoom && REXCVAR_GET(pdz_tp_binoculars_fp) ? kZoomFirstPerson
                                                                      : REXCVAR_GET(pdz_tp_zoom_mode);
  }

  bool offset_written = false;
  if (REXCVAR_GET(pdz_tp_enable) && is_player && zoom_mode != kZoomFirstPerson &&
      !DataThiefNeedsFirstPerson() && !pdz_surface::IntroCameraActive() && !pdz_surface::EndingCameraActive())
  {
    offset_written = true;
    double x = REXCVAR_GET(pdz_tp_offset_x);
    double y = REXCVAR_GET(pdz_tp_offset_y);
    double z = REXCVAR_GET(pdz_tp_offset_z);
    // Older configurations saved a zero vector, which made the enabled
    // third-person camera indistinguishable from first person.
    if(x==0.0 && y==0.0 && z==0.0){
      x=-80.0;y=10.0;z=-320.0;
    }

    if (zoom_mode == kZoomForward && z < kLookDistance)
    {
      // The camera looks at eye + (0, 0, kLookDistance), not parallel to the
      // eyes. Slide it along that line (camera -> look point) up to eye depth:
      // the screen centre stays on the same ray, so the crosshair does not
      // jump, and the camera clears the character's head.
      const double k = kLookDistance / (kLookDistance - z);
      x *= k;
      y *= k;
      z = 0.0;
    }
    StoreBeFloat(base, mode + kOffset + 0, static_cast<float>(x));
    StoreBeFloat(base, mode + kOffset + 4, static_cast<float>(y));
    StoreBeFloat(base, mode + kOffset + 8, static_cast<float>(z));
    g_offset_mode = mode;
  }
  else if (mode == g_offset_mode)
  {
    // The game only clears the offset at the end of a roll; do it ourselves.
    StoreBeFloat(base, mode + kOffset + 0, 0.0f);
    StoreBeFloat(base, mode + kOffset + 4, 0.0f);
    StoreBeFloat(base, mode + kOffset + 8, 0.0f);
    g_offset_mode = 0;
  }

  if (is_player && !offset_written)
  {
    g_fraction_valid = false;
  }
  g_collision_mode = offset_written ? mode : 0;
  // Third-person FOV (pdz_tp_fov; under 40 = the first-person FOV). This update
  // stores the guest FOV scale times the zoom in mode+112, so the scale holds
  // the third-person value for this call only: every other camera, zoom in
  // first person included, keeps pdz_fov.
  const double tp_fov = REXCVAR_GET(pdz_tp_fov);
  const bool fov_override = offset_written && tp_fov >= 40.0 && tp_fov <= 120.0 &&
                            game_patches::OverrideFov(static_cast<float>(tp_fov));
  if (is_player)
  {
    const float scale = LoadBeFloat(base, kFovScaleAddress);
    if (std::isfinite(scale) && scale > 0.0f) g_fov_scale = scale;
  }
  __imp__sub_82214C48(ctx, base);
  if (fov_override) game_patches::RestoreFov();
  g_collision_mode = 0;

  // Native mode 0 rebuilds its look point and up vector (+52) every update.
  // Apply only to that fresh result: never feed our rotation back into input.
  static thread_local breathing_motion::State breath;
  static thread_local pdz_dance::State dance;
  static thread_local uint32_t breath_target=0;
  static thread_local uint64_t last_step=0;
  static thread_local float last_x=0,last_z=0;
  if(is_player){
    const float x=LoadBeFloat(base,target+48),z=LoadBeFloat(base,target+56);
    const float dx=x-last_x,dz=z-last_z;
    const float distance=std::hypot(x-last_x,z-last_z);
    const float speed=breath_target==target&&camera_dt>0&&distance<100.f?distance/camera_dt:0.f;
    if(breath_target!=target){breath={};dance={};last_step=pdz_weapons::FootstepSequence();}
    breath_target=target;last_x=x;last_z=z;
    const bool first_person=!offset_written&&pdz_input::CrosshairVisible()&&
      !pdz_surface::IntroCameraActive()&&!pdz_surface::EndingCameraActive()&&
      std::abs(LoadBeFloat(base,mode+kOffset))<.01f&&
      std::abs(LoadBeFloat(base,mode+kOffset+4))<.01f&&
      std::abs(LoadBeFloat(base,mode+kOffset+8))<.01f;
    static thread_local landing_motion::State landing;
    static thread_local uint32_t landing_target=0;
    const bool switched=landing_target!=target;
    landing_target=target;
    const float dip=landing.Step(camera_dt,LoadBeFloat(base,target+52),first_person,
                                switched||distance>100.f);
    // Translate eye and look point together: aim direction stays unchanged.
    // The native camera rebuilds both next frame, so this never accumulates.
    if(dip>0){
      StoreBeFloat(base,mode+kCameraPosition+4,LoadBeFloat(base,mode+kCameraPosition+4)-dip);
      StoreBeFloat(base,mode+kLookPoint+4,LoadBeFloat(base,mode+kLookPoint+4)-dip);
    }
    float d[3],u[3];float length2=0;
    for(unsigned i=0;i<3;++i){d[i]=LoadBeFloat(base,mode+kLookPoint+i*4)-LoadBeFloat(base,mode+kCameraPosition+i*4);length2+=d[i]*d[i];u[i]=LoadBeFloat(base,mode+52+i*4);}
    static thread_local float heading_x=0,heading_z=1;
    const float horizontal=std::hypot(d[0],d[2]);
    if(std::isfinite(horizontal)&&horizontal>1.f){heading_x=d[0]/horizontal;heading_z=d[2]/horizontal;}
    const auto rocking=dance.Step(camera_dt,speed,pdz_dance::Eligible(ctx,base,target)&&distance<100.f,first_person);
    if(rocking.reward)pdz_dance::Award();
    if(first_person){
      const float shift[3]={heading_z*rocking.side,rocking.height,-heading_x*rocking.side};
      for(unsigned i=0;i<3;++i){
        StoreBeFloat(base,mode+kCameraPosition+i*4,LoadBeFloat(base,mode+kCameraPosition+i*4)+shift[i]);
        StoreBeFloat(base,mode+kLookPoint+i*4,LoadBeFloat(base,mode+kLookPoint+i*4)+shift[i]);
      }
    }
    const float forward=speed>5.f?(dx*heading_x+dz*heading_z)/distance:0;
    float sideways=speed>5.f?(dx*heading_z-dz*heading_x)/distance:0;
    // Ignore tiny collision/steering jitter during straight-ahead walking.
    if(std::abs(sideways)<.08f)sideways=0;
    const bool sway_active=first_person&&REXCVAR_GET(head_roll)!=0&&REXCVAR_GET(pdz_campaign_rules)!=0;
    const auto step=pdz_weapons::FootstepSequence();
    const auto motion=breath.Step(camera_dt,speed,pdz_input::WeatherVisible(),g_zoomed,
      pdz_weapons::SlowBreathingRecovery(base,target),forward,sideways,step!=last_step);
    last_step=step;
    pdz_weapons::SetMovementSway(target,sway_active,speed>5.f,sideways);
    if(sway_active&&std::isfinite(length2)&&length2>1.f){
      const float length=std::sqrt(length2);for(auto& v:d)v/=length;
      const float cross[3]={d[1]*u[2]-d[2]*u[1],d[2]*u[0]-d[0]*u[2],d[0]*u[1]-d[1]*u[0]};
      const float dot=d[0]*u[0]+d[1]*u[1]+d[2]*u[2];
      for(unsigned i=0;i<3;++i){
        StoreBeFloat(base,mode+kLookPoint+i*4,LoadBeFloat(base,mode+kLookPoint+i*4)+u[i]*length*motion.pitch);
        StoreBeFloat(base,mode+52+i*4,u[i]*std::cos(motion.roll)+cross[i]*std::sin(motion.roll)+d[i]*dot*(1.f-std::cos(motion.roll)));
      }
    }
    if(first_person){
      float eye[3],look[3],up[3];
      for(unsigned i=0;i<3;++i){
        eye[i]=LoadBeFloat(base,mode+kCameraPosition+i*4);
        look[i]=LoadBeFloat(base,mode+kLookPoint+i*4);
        up[i]=LoadBeFloat(base,mode+52+i*4);
      }
      if(pdz_dance::RotateView(rocking,eye,look,up))
        for(unsigned i=0;i<3;++i){
          StoreBeFloat(base,mode+kLookPoint+i*4,look[i]);
          StoreBeFloat(base,mode+52+i*4,up[i]);
        }
    }
    // First-person body: during an obstacle climb the camera follows Joanna's
    // head, so it stays with her animated body (climb_camera.cpp). Unlike the
    // motions above it does not need the crosshair, which a climb may hide.
    const bool own_view=!offset_written&&!pdz_surface::IntroCameraActive()&&
      !pdz_surface::EndingCameraActive()&&
      std::abs(LoadBeFloat(base,mode+kOffset))<.01f&&
      std::abs(LoadBeFloat(base,mode+kOffset+4))<.01f&&
      std::abs(LoadBeFloat(base,mode+kOffset+8))<.01f;
    pdz_climb_camera::Apply(base,mode,target,camera_dt,own_view);
  }

  // While the binoculars hold a lock, they keep the target on the line through
  // the camera position along the eye direction, but the camera looks at the
  // eye-line point kLookDistance ahead, about 3.5 degrees off that line - a
  // third of the screen at binocular zoom. Look straight at the locked target
  // instead. Once a lock has happened during this zoom, keep looking along that
  // line after it ends, until the zoom ends, so releasing the lock does not
  // swing the view back.
  static bool lock_seen_this_zoom = false;
  if (!binoculars_zoom)
  {
    lock_seen_this_zoom = false;
  }
  if (!offset_written || !binoculars_zoom)
  {
    return;
  }

  if (const uint32_t locked = BinocularsLockTarget(base))
  {
    lock_seen_this_zoom = true;
    // Ignore a stale or garbage target: it must be ahead within binocular range.
    float distance2 = 0.0f;
    for (uint32_t axis = 0; axis < 12; axis += 4)
    {
      const float d =
          LoadBeFloat(base, locked + kTargetPosition + axis) - LoadBeFloat(base, mode + kCameraPosition + axis);
      distance2 += d * d;
    }
    if (distance2 > 100.0f * 100.0f && distance2 < 30000.0f * 30000.0f)
    {
      std::memcpy(base + mode + kLookPoint, base + locked + kTargetPosition, 12);
      return;
    }
  }

  if (lock_seen_this_zoom)
  {
    // Look point = camera + (look point - eye): parallel to the eye line.
    for (uint32_t axis = 0; axis < 12; axis += 4)
    {
      const float look = LoadBeFloat(base, mode + kCameraPosition + axis) +
                         LoadBeFloat(base, mode + kLookPoint + axis) -
                         LoadBeFloat(base, mode + kEyePosition + axis);
      StoreBeFloat(base, mode + kLookPoint + axis, look);
    }
  }
}

// sub_82637FB0(from, to, out, f1 = max step): moves a vector towards another.
// The gameplay camera uses it on its camera vector (+172) towards the game's
// collision result, right before camera = eye (still at +4) + basis * vector.
REX_HOOK_RAW(sub_82637FB0)
{
  const uint32_t mode = g_collision_mode;
  if (!mode || ctx.r3.u32 != mode + kCameraVector || ctx.r5.u32 != mode + kCameraVector)
  {
    __imp__sub_82637FB0(ctx, base);
    return;
  }

  // The camera update's frame is still ctx.r1: this function is a leaf.
  float eye[3], offset[3], end[3];
  for (uint32_t i = 0; i < 3; ++i)
  {
    eye[i] = LoadBeFloat(base, mode + kCameraPosition + i * 4);
    offset[i] = LoadBeFloat(base, mode + kOffset + i * 4);
  }
  for (uint32_t i = 0; i < 3; ++i)
  {
    end[i] = eye[i];
    for (uint32_t axis = 0; axis < 3; ++axis)
    {
      end[i] += LoadBeFloat(base, ctx.r1.u32 + kCallerBasis + axis * 16 + i * 4) * offset[axis];
    }
  }

  const float free = FreeFraction(ctx, base, eye, end);
  const auto now = std::chrono::steady_clock::now();
  if (!g_fraction_valid || free < g_fraction)
  {
    g_fraction = free;
  }
  else
  {
    const double dt = std::min(0.1, std::chrono::duration<double>(now - g_fraction_time).count());
    g_fraction += (free - g_fraction) * static_cast<float>(1.0 - std::exp(-kEaseOutPerSecond * dt));
  }
  g_fraction_valid = true;
  g_fraction_time = now;

  for (uint32_t i = 0; i < 3; ++i)
  {
    StoreBeFloat(base, mode + kCameraVector + i * 4, offset[i] * g_fraction);
  }
}

// Data Thief (vtable 820CEB48) +4: hacking minigame update.
#include "../coop_ally.h"
REX_HOOK_RAW(sub_82647A08)
{
  g_data_thief_active_ms.store(SteadyMs(), std::memory_order_relaxed);
  if (!pdz_coop::AssistDataThief(ctx,base,ctx.r3.u32,float(ctx.f1.f64)))
    __imp__sub_82647A08(ctx, base);
}

// Binoculars (AudioScope, vtable 820CA998) +4: update.
REX_HOOK_RAW(sub_825C1BC0)
{
  g_binoculars_active_ms.store(SteadyMs(), std::memory_order_relaxed);
  g_binoculars_object.store(ctx.r3.u32, std::memory_order_relaxed);
  __imp__sub_825C1BC0(ctx, base);
}

namespace third_person
{
  void RegisterBinds()
  {
    rex::ui::RegisterBind("bind_third_person", "V", "Toggle third-person camera", []
                          {
      // Held keys auto-repeat; only a press after a quiet gap counts.
      static auto last_event = std::chrono::steady_clock::time_point{};
      const auto now = std::chrono::steady_clock::now();
      const bool fresh_press = now - last_event > std::chrono::milliseconds(300);
      last_event = now;
      if (fresh_press)
      {
        REXCVAR_SET(pdz_tp_enable, !REXCVAR_GET(pdz_tp_enable));
      } });
  }
} // namespace third_person

uint32_t third_person::PlayerCameraMode(){return g_player_mode.load(std::memory_order_relaxed);}
bool third_person::GadgetActive(){
  return SteadyMs()-g_data_thief_active_ms.load(std::memory_order_relaxed)<kGadgetHold.count()||
         BinocularsActive();
}
