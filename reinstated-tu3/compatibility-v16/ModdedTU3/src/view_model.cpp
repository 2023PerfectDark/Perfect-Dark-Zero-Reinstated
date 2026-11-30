// First-person view model field of view and position (see view_model.h).
//
// TU3 facts used here:
// - First-person models (gun [weapon+1080], hands [player+7796..7816]) carry
//   per-camera flag 0x100 at [model+472+camera*8+frame*4]. Each camera's list
//   of them is drawn at the end of its opaque pass through sub_82711538 with
//   return address 0x82412338; other passes draw them through the normal path.
// - Every draw re-reads the pass view (0x82E22450) and projection (0x82E21660)
//   globals (sub_82714D38), so a projection edited around one draw and then
//   restored affects that draw only.
// - The first-person gun's world matrix is built in sub_825B31D0 (player r31)
//   and stored by sub_823994F0([weapon+1080], matrix) returning to 0x825B3A58;
//   the hands copy it next, and the muzzle flash, tracers, lights and shells
//   follow it. Bullets start from the camera eye ([player+6564]+948) instead,
//   so the position offset does not change where shots go.
// - player+7696: the camera's world matrix the gun is built from.
// - The game's motion-vector pass (its own motion blur; pass type [0x82E22554]
//   == 1) draws each model with the current matrices and with its PREVIOUS
//   frame's: sub_8261DB40(model+52+frame*4) copies the model's previous world
//   matrix to 0x82E1C0E0 and uploads (previous world * previous view-
//   projection) to vertex constants c26-c29; sub_82625980 multiplies the
//   previous bones by the same two. The previous view-projection is the
//   matrix that [0x82E1C0DC] points to; it has the camera's own projection.
// - A gadget's minigame screen (Locktopus rings and lights, Data Thief, demo
//   kit) is not a model: sub_8257B760 calls the minigame ([tool+1316]) +20 with
//   the gadget model's world * view matrix in r5, and that draws triangles
//   placed with it through the camera's own projection.
#include "view_model.h"
#include "view_model_policy.h"
#include "game_cvars.h"
#include "mod/third_person.h"
#include "surface_runtime.h"
#include "generated/default/pdzstocktu3_init.h"
#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/xmemory.h>
#include <atomic>
#include <bit>
#include <cmath>
#include <mutex>
#include <utility>
#include <vector>

namespace {
using namespace vm_policy;

constexpr uint32_t kModelPool = 0x82E75160, kModelStride = 512, kModelCount = 2500;
constexpr uint32_t kProjection = 0x82E21660;      // pass projection (sub_8261D310)
constexpr uint32_t kFovScale = 0x820EAF40;        // FOV scale in use (game_patches.cpp)
constexpr uint32_t kFirstPersonList = 0x82412338; // first-person list draw return address
constexpr uint32_t kFirstPersonFlag = 0x100;
constexpr uint32_t kGunMatrixWrite = 0x825B3A58;  // sub_823994F0 call in sub_825B31D0
constexpr uint32_t kLocalPlayer = 0x82E36228;     // +964: local player
constexpr uint32_t kCameraMatrix = 7696;          // on the player
constexpr uint32_t kPassType = 0x82E22554;         // 1: the motion-vector pass
constexpr float kPreviewReach = 300.f;             // cm: the local player's own first-person models
constexpr uint32_t kPreviousView = 0x82E1C0DC;     // pointer to the previous view-projection
// Return addresses of sub_8261DB40 for one model's previous matrices: the
// deferred first-person list (sub_82412388, frame in r27) and the models
// drawn directly in an opaque pass (sub_824119A0, frame in r28); the model
// is in r30 at both.
constexpr uint32_t kPreviousInList = 0x82412514, kPreviousInPass = 0x82411C98;

bool Accessible(uint32_t address, uint32_t bytes, uint32_t access) {
  auto* rt = rex::Runtime::instance();
  if (!rt || !address || !bytes || uint64_t(address) + bytes > 0x100000000ull) return false;
  for (uint64_t p = address; p < uint64_t(address) + bytes;) {
    auto* heap = rt->memory()->LookupHeap(uint32_t(p));
    uint32_t protection = 0;
    if (!heap || !heap->QueryProtect(uint32_t(p), &protection) || (protection & access) != access) return false;
    p = (p / heap->page_size() + 1) * heap->page_size();
  }
  return true;
}
bool Readable(uint32_t address, uint32_t bytes) { return Accessible(address, bytes, rex::memory::kMemoryProtectRead); }
bool Writable(uint32_t address, uint32_t bytes) {
  return Accessible(address, bytes, rex::memory::kMemoryProtectRead | rex::memory::kMemoryProtectWrite);
}
float LoadFloat(uint8_t* base, uint32_t address) {
  return std::bit_cast<float>(REX_LOAD_U32(address));
}
void StoreFloat(uint8_t* base, uint32_t address, float value) {
  REX_STORE_U32(address, std::bit_cast<uint32_t>(value));
}
bool PoolModel(uint32_t model) {
  return model >= kModelPool && (model - kModelPool) % kModelStride == 0 &&
         (model - kModelPool) / kModelStride < kModelCount;
}
uint32_t LocalPlayer(uint8_t* base) {
  const auto local = REX_LOAD_U32(kLocalPlayer);
  return Readable(local, 968) ? REX_LOAD_U32(local + 964) : 0;
}
// The view model keeps its native look in cinematics and while a gadget
// screen is in use (Data Thief, binoculars).
bool NativeOnly() {
  return pdz_surface::IntroCameraActive() || pdz_surface::EndingCameraActive() ||
         third_person::GadgetActive();
}

// A first-person model's draw, in ANY pass: the camera's first-person list, or
// a model flagged first person (for any camera) in the buffer being drawn.
// Every pass must use the same projection: the game also draws these models
// outside the colour passes with normal depth, and when only the colour draw
// was scaled, the depth kept the native silhouette. The upscaler then gave the
// differing edge pixels background motion and smeared the hands and gun
// (reported 29 Nov 2026 with a screenshot showing a doubled glove).
bool FirstPersonDraw(uint8_t* base, uint32_t model, uint32_t frameState, uint32_t caller) {
  if (caller == kFirstPersonList) return true;
  // Nearly every draw is another model: only cheap checks here. The model
  // pool is static image memory, so a pool address needs no protection lookup.
  if (!PoolModel(model)) return false;
  for (uint32_t frame = 0; frame < 2; ++frame) {
    if (REX_LOAD_U32(model + 32 + frame * 4) != frameState) continue;
    uint32_t flags = 0;
    for (uint32_t camera = 0; camera < 4; ++camera) flags |= REX_LOAD_U32(model + 472 + camera * 8 + frame * 4);
    return (flags & kFirstPersonFlag) != 0;
  }
  return false;
}

// The previous view-projection, scaled like the projection for the draw of one
// first-person model in the motion-vector pass. Without it the current
// positions used the scaled projection and the previous ones the camera's
// own, and the difference read as a velocity pointing away from the screen
// centre, which the game's motion blur smeared over the hands and gun at any
// view model field of view but the main one (29 Nov 2026 screenshots: straight
// streaks from the centre, sharp at "Same"; also without an upscaler).
struct Previous {
  uint32_t model = 0;    // the model the scaled matrix is for (0: none)
  uint32_t address = 0;  // of the previous view-projection
  std::array<uint32_t, kClipColumns.size()> original{}, scaled{};
};
thread_local Previous g_previous;

void RestorePrevious(uint8_t* base) {
  if (!g_previous.model) return;
  const Previous previous = std::exchange(g_previous, Previous{});
  if (!Writable(previous.address, 64)) return;
  // An element another writer replaced meanwhile keeps its new value.
  for (size_t i = 0; i < kClipColumns.size(); ++i) {
    const uint32_t at = previous.address + uint32_t(kClipColumns[i]) * 4;
    if (REX_LOAD_U32(at) == previous.scaled[i]) REX_STORE_U32(at, previous.original[i]);
  }
}

void ScalePrevious(uint8_t* base, uint32_t model, float scale) {
  if (!Readable(kPreviousView, 4)) return;
  const uint32_t address = REX_LOAD_U32(kPreviousView);
  if (!address || !Writable(address, 64)) return;
  Mat4 matrix{};
  for (unsigned k = 0; k < 16; ++k) matrix[k] = LoadFloat(base, address + k * 4);
  const Mat4 native = matrix;
  ScaleClip(matrix, scale);
  Previous previous;
  previous.model = model;
  previous.address = address;
  for (size_t i = 0; i < kClipColumns.size(); ++i) {
    const int element = kClipColumns[i];
    if (!std::isfinite(matrix[element])) return;  // nothing stored yet
    previous.original[i] = std::bit_cast<uint32_t>(native[element]);
    previous.scaled[i] = std::bit_cast<uint32_t>(matrix[element]);
  }
  for (size_t i = 0; i < kClipColumns.size(); ++i)
    REX_STORE_U32(address + uint32_t(kClipColumns[i]) * 4, previous.scaled[i]);
  g_previous = previous;
  static std::atomic<bool> announced{false};
  if (!announced.exchange(true, std::memory_order_relaxed))
    REXLOG_INFO("View model: motion vectors of first-person model {:08X} use the scaled previous view-projection "
                "{:08X} (x/y scale {:.3f}): {:.4g} {:.4g} {:.4g} {:.4g} | {:.4g} {:.4g} {:.4g} {:.4g} | "
                "{:.4g} {:.4g} {:.4g} {:.4g} | {:.4g} {:.4g} {:.4g} {:.4g}",
                model, address, scale, native[0], native[1], native[2], native[3], native[4], native[5],
                native[6], native[7], native[8], native[9], native[10], native[11], native[12], native[13],
                native[14], native[15]);
}

// The scale for the previous view-projection at this sub_8261DB40 call: the
// view model scale for a first-person model in the motion-vector pass (the
// current draw of which Draw scales too), 1 otherwise.
float PreviousScale(PPCContext& ctx, uint8_t* base) {
  const uint32_t site = uint32_t(ctx.lr);
  if (site != kPreviousInList && site != kPreviousInPass) return 1.f;
  const double setting = REXCVAR_GET(pdz_vm_fov);
  if (!(setting >= 40.0 && setting <= 120.0)) return 1.f;
  if (!Readable(kPassType, 4) || REX_LOAD_U32(kPassType) != 1) return 1.f;
  const uint32_t model = ctx.r30.u32, frame = site == kPreviousInList ? ctx.r27.u32 : ctx.r28.u32;
  if (!PoolModel(model) || frame > 1) return 1.f;
  uint32_t flags = 0;
  for (uint32_t camera = 0; camera < 4; ++camera) flags |= REX_LOAD_U32(model + 472 + camera * 8 + frame * 4);
  if (!(flags & kFirstPersonFlag) || NativeOnly()) return 1.f;
  if (!Readable(kFovScale, 4)) return 1.f;
  return FovScale(LoadFloat(base, kFovScale), float(setting));
}

std::atomic<uint32_t> g_aim_player{0};
std::atomic<uint32_t> g_aim_weight{0};  // float bits

// The offset the update thread last wrote into the local player's gun matrix
// (the one its drawn frame has) and whose gun it was: what the pause menu's
// live preview starts from. Zero when the update wrote none.
struct AppliedOffset {
  uint32_t player = 0;
  Vec3 offset{};
};
std::mutex g_applied_mutex;
AppliedOffset g_applied;

Vec3 OffsetSetting() {
  return {float(REXCVAR_GET(pdz_vm_offset_x)), float(REXCVAR_GET(pdz_vm_offset_y)),
          float(REXCVAR_GET(pdz_vm_offset_z))};
}

// Gun matrix write for the local player's first-person weapon: add the
// camera-space offset, faded out by the aim-down-sights weight.
void OffsetGun(PPCContext& ctx, uint8_t* base) {
  const Vec3 offset = OffsetSetting();
  const auto player = ctx.r31.u32, matrix = ctx.r4.u32;
  if (!player || player != LocalPlayer(base)) return;
  Vec3 applied{};
  if ((offset[0] != 0.f || offset[1] != 0.f || offset[2] != 0.f) && !NativeOnly() &&
      Readable(player + kCameraMatrix, 48) && Readable(matrix, 64)) {
    Mat4 camera{};
    for (unsigned k = 0; k < 12; ++k) camera[k] = LoadFloat(base, player + kCameraMatrix + k * 4);
    const float aim = g_aim_player.load(std::memory_order_relaxed) == player
        ? std::bit_cast<float>(g_aim_weight.load(std::memory_order_relaxed)) : 0.f;
    const auto move = CameraOffset(camera, offset, aim);
    bool written = true;
    for (unsigned k = 0; k < 3; ++k) {
      const float value = LoadFloat(base, matrix + 48 + k * 4) + move[k];
      if (std::isfinite(value)) StoreFloat(base, matrix + 48 + k * 4, value);
      else written = false;
    }
    if (written) applied = offset;
  }
  std::lock_guard lock(g_applied_mutex);
  g_applied = {player, applied};
}

// Adds `move` (world cm) to the world matrices, current and previous, of the
// first-person models near `eye` in both frame buffers: their flag 0x100 says
// they are first person, and other players' hands and guns are too far away.
// Returns how many matrices moved. Each matrix once, shared or not.
unsigned MoveFirstPersonModels(uint8_t* base, const Vec3& eye, const Vec3& move) {
  std::vector<uint32_t> moved;
  for (uint32_t i = 0; i < kModelCount; ++i) {
    const uint32_t model = kModelPool + i * kModelStride;
    for (uint32_t frame = 0; frame < 2; ++frame) {
      uint32_t flags = 0;
      for (uint32_t camera = 0; camera < 4; ++camera) flags |= REX_LOAD_U32(model + 472 + camera * 8 + frame * 4);
      if (!(flags & kFirstPersonFlag)) continue;
      for (uint32_t slot : {model + 40 + frame * 4, model + 52 + frame * 4}) {  // world, previous world
        const uint32_t matrix = REX_LOAD_U32(slot);
        if (!matrix || std::find(moved.begin(), moved.end(), matrix) != moved.end() || !Writable(matrix, 64)) continue;
        const Vec3 at{LoadFloat(base, matrix + 48), LoadFloat(base, matrix + 52), LoadFloat(base, matrix + 56)};
        Vec3 after{};
        bool ok = Near(at, eye, kPreviewReach);
        for (int k = 0; k < 3 && ok; ++k) {
          after[k] = at[k] + move[k];
          ok = std::isfinite(after[k]);
        }
        if (!ok) continue;
        for (unsigned k = 0; k < 3; ++k) StoreFloat(base, matrix + 48 + k * 4, after[k]);
        moved.push_back(matrix);
      }
    }
  }
  return unsigned(moved.size());
}
}  // namespace

namespace pdz_view_model {
bool FovChanged() {
  const double setting = REXCVAR_GET(pdz_vm_fov), main = REXCVAR_GET(pdz_fov);
  return setting >= 40.0 && setting <= 120.0 && std::isfinite(main) && std::abs(setting - main) >= 0.5;
}

void PreviewPaused(uint8_t* base, bool active) {
  if (!active) return;
  const uint32_t player = LocalPlayer(base);
  if (!player || NativeOnly() || !Readable(player + kCameraMatrix, 60)) return;
  AppliedOffset baked;
  {
    std::lock_guard lock(g_applied_mutex);
    baked = g_applied;
  }
  if (baked.player != player) return;  // no first-person gun of ours in this frame yet
  const Vec3 wanted = OffsetSetting();
  Vec3 change{};
  for (int k = 0; k < 3; ++k) change[k] = wanted[k] - baked.offset[k];
  if (change[0] == 0.f && change[1] == 0.f && change[2] == 0.f) return;
  Mat4 camera{};
  for (unsigned k = 0; k < 12; ++k) camera[k] = LoadFloat(base, player + kCameraMatrix + k * 4);
  const Vec3 eye{LoadFloat(base, player + kCameraMatrix + 48), LoadFloat(base, player + kCameraMatrix + 52),
                 LoadFloat(base, player + kCameraMatrix + 56)};
  const float aim = g_aim_player.load(std::memory_order_relaxed) == player
      ? std::bit_cast<float>(g_aim_weight.load(std::memory_order_relaxed)) : 0.f;
  const Vec3 move = CameraOffset(camera, change, aim);
  const unsigned moved = MoveFirstPersonModels(base, eye, move);
  {
    std::lock_guard lock(g_applied_mutex);
    if (g_applied.player == player) g_applied.offset = wanted;
  }
  static std::atomic<bool> announced{false};
  if (moved && !announced.exchange(true, std::memory_order_relaxed))
    REXLOG_INFO("View model: paused offset preview moved {} first-person matrices by ({:.2f}, {:.2f}, {:.2f}) cm "
                "(setting {:.1f}, {:.1f}, {:.1f})", moved, move[0], move[1], move[2], wanted[0], wanted[1], wanted[2]);
}

void SetAimWeight(uint32_t player, float weight) {
  if (!std::isfinite(weight)) weight = 0.f;
  g_aim_weight.store(std::bit_cast<uint32_t>(weight), std::memory_order_relaxed);
  g_aim_player.store(player, std::memory_order_relaxed);
}

Draw::Draw(uint8_t* base, uint32_t model, uint32_t frameState, uint32_t caller) : base_(base), model_(model) {
  // 0 (the default) keeps the main field of view: nothing to do.
  const double setting = REXCVAR_GET(pdz_vm_fov);
  if (!(setting >= 40.0 && setting <= 120.0)) return;
  if (!FirstPersonDraw(base, model, frameState, caller) || NativeOnly()) return;
  if (!Readable(kFovScale, 4) || !Readable(kProjection, 64)) return;
  const float scale = FovScale(LoadFloat(base, kFovScale), float(setting));
  if (scale == 1.f) return;
  Mat4 projection{};
  for (unsigned k = 0; k < 16; ++k) {
    saved_[k] = REX_LOAD_U32(kProjection + k * 4);
    projection[k] = std::bit_cast<float>(saved_[k]);
  }
  ScaleProjection(projection, scale);
  for (unsigned k = 0; k < 16; ++k) StoreFloat(base, kProjection + k * 4, projection[k]);
  edited_ = true;
  static std::atomic<bool> announced{false};
  if (!announced.exchange(true, std::memory_order_relaxed))
    REXLOG_INFO("View model: first-person draw of model {:08X} at field of view {:.0f} (projection x/y scale {:.3f})",
                model, setting, scale);
}

Draw::~Draw() {
  // The previous view-projection sub_8261DB40 scaled for this model's draw.
  if (g_previous.model && g_previous.model == model_) RestorePrevious(base_);
  if (!edited_) return;
  uint8_t* base = base_;
  for (unsigned k = 0; k < 16; ++k) REX_STORE_U32(kProjection + k * 4, saved_[k]);
}
}  // namespace pdz_view_model

// Motion-vector pass: each model's previous matrices (see the notes above).
// Every call first restores a matrix still scaled for an earlier model.
REX_EXTERN(__imp__sub_8261DB40);
REX_HOOK_RAW(sub_8261DB40) {
  RestorePrevious(base);
  const float scale = PreviousScale(ctx, base);
  if (scale != 1.f) ScalePrevious(base, ctx.r30.u32, scale);
  __imp__sub_8261DB40(ctx, base);
}

// A gadget's minigame screen: placed on the gadget like the gadget is drawn.
// Scaling view-space x/y equals scaling the projection, for this one draw.
// Without it only the gadget followed the view model field of view and the
// Locktopus' rings and lights came off it (30 Nov 2026 report).
namespace {
void DrawMinigame(PPCContext& ctx, uint8_t* base, PPCFunc* original) {
  const double setting = REXCVAR_GET(pdz_vm_fov);
  const uint32_t mini = ctx.r3.u32, matrix = ctx.r5.u32;
  if (!(setting >= 40.0 && setting <= 120.0) || !Readable(mini, 8) || !Writable(matrix, 64) ||
      !Readable(kFovScale, 4)) {
    original(ctx, base);
    return;
  }
  const uint32_t tool = REX_LOAD_U32(mini + 4);
  const uint32_t model = Readable(tool, 1084) ? REX_LOAD_U32(tool + 1080) : 0;
  uint32_t flags = 0;
  if (PoolModel(model))
    for (uint32_t k = 0; k < 8; ++k) flags |= REX_LOAD_U32(model + 472 + k * 4);
  const float scale = (flags & kFirstPersonFlag) && !NativeOnly()
      ? FovScale(LoadFloat(base, kFovScale), float(setting)) : 1.f;
  if (scale == 1.f) {
    original(ctx, base);
    return;
  }
  Mat4 scaled{};
  std::array<uint32_t, 16> saved{};
  for (unsigned k = 0; k < 16; ++k) {
    saved[k] = REX_LOAD_U32(matrix + k * 4);
    scaled[k] = std::bit_cast<float>(saved[k]);
  }
  ScaleClip(scaled, scale);
  for (unsigned k = 0; k < 16; ++k) StoreFloat(base, matrix + k * 4, scaled[k]);
  static std::atomic<bool> announced{false};
  if (!announced.exchange(true, std::memory_order_relaxed))
    REXLOG_INFO("View model: gadget screen {:08X} drawn at the gadget's scale {:.3f} (w column {:.3g} {:.3g} {:.3g} {:.3g})",
                REX_LOAD_U32(mini), scale, scaled[3], scaled[7], scaled[11], scaled[15]);
  original(ctx, base);
  for (unsigned k = 0; k < 16; ++k) REX_STORE_U32(matrix + k * 4, saved[k]);
}
}  // namespace
REX_EXTERN(__imp__sub_826482E8);  // Data Thief
REX_HOOK_RAW(sub_826482E8) { DrawMinigame(ctx, base, __imp__sub_826482E8); }
REX_EXTERN(__imp__sub_8264A6D8);  // Locktopus
REX_HOOK_RAW(sub_8264A6D8) { DrawMinigame(ctx, base, __imp__sub_8264A6D8); }
REX_EXTERN(__imp__sub_8264B548);  // the other two minigame classes
REX_HOOK_RAW(sub_8264B548) { DrawMinigame(ctx, base, __imp__sub_8264B548); }
REX_EXTERN(__imp__sub_8264C628);
REX_HOOK_RAW(sub_8264C628) { DrawMinigame(ctx, base, __imp__sub_8264C628); }

REX_EXTERN(__imp__sub_823994F0);
REX_HOOK_RAW(sub_823994F0) {
  if (uint32_t(ctx.lr) == kGunMatrixWrite) OffsetGun(ctx, base);
  __imp__sub_823994F0(ctx, base);
}
