#include "render/engine/render_hooks.h"
#include "render/engine/scene_probe.h"
#include "cutscene_timing.h"
#include "generated/default/pdzstocktu3_init.h"

#include <array>
#include <bit>
#include <cmath>
#include <mutex>
#include <cstdint>
#include <cstring>
#include <unordered_map>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/runtime.h>
#include <rex/system/flags.h>
#include <rex/system/xmemory.h>

#include "game_cvars.h"
#include "game_constants.h"
#include "view_model.h"
#include "game_patches.h"
#include "mousehook.h"
#include "weapon_menu.h"
#include "shader_loading.h"
#include "campaign_menu.h"

// A door's doorway is drawn through only where its portal (+1084) is open in the
// frame buffer being built, and its lock light (+1088) is set per buffer too. The
// native update writes both every frame, for that frame's buffer alone.
namespace {
uint32_t DoorPortal(uint8_t* base, uint32_t door) {
  const uint32_t portal = REX_LOAD_U32(door + 1084);
  const uint32_t level = REX_LOAD_U32(0x82D6BFD8 + 12), buffer = REX_LOAD_U32(0x82FBE3C0);
  if (!portal || !level || buffer > 1) return 0;
  const uint32_t table = REX_LOAD_U32(level + (buffer + 7) * 4);
  return table ? table + REX_LOAD_U32(portal + 64) : 0;
}
// As the update's last steps: open unless every door of the doorway (double doors
// share one) is closed (+1180 1) and no player's view keeps it open.
bool DoorwayOpen(const PPCContext& ctx, uint8_t* base, uint32_t door) {
  PPCContext call = ctx;
  call.r3.u64 = door;
  sub_82562AF0(call, base);
  const uint32_t first = call.r3.u32;
  for (uint32_t at = first, n = 0; at && n < 16; ++n) {
    if (REX_LOAD_U32(at + 1180) != 1) return true;
    const uint32_t setup = REX_LOAD_U32(at + 84);
    uint32_t next = first;
    if (REX_LOAD_U8(setup + 180)) {
      const uint32_t level = REX_LOAD_U32(0x82D6BFD8 + 28);
      const uint32_t list = level ? REX_LOAD_U32(level + 728) : 0, index = REX_LOAD_U16(setup + 182);
      next = list && index && index <= REX_LOAD_U32(list + 16) ? REX_LOAD_U32(REX_LOAD_U32(list + 20) + index * 8 - 4) : 0;
    }
    if (next == first) break;
    at = next;
  }
  const int32_t views = int32_t(REX_LOAD_U32(0x82E42040));
  for (int32_t i = 0; i < views && i < 4; ++i) {
    call = ctx;
    call.r3.s64 = i;
    sub_82656CA8(call, base);
    const uint32_t view = call.r3.u32 ? REX_LOAD_U32(call.r3.u32 + 496) : 0;
    if (view && REX_LOAD_U32(view + 8) == 1) return true;
  }
  return false;
}
void RefreshDoor(const PPCContext& ctx, uint8_t* base, uint32_t door) {
  if (const uint32_t at = DoorPortal(base, door)) REX_STORE_U8(at, uint8_t(DoorwayOpen(ctx, base, door)));
  const int32_t light = int32_t(REX_LOAD_U32(door + 1088));
  const uint32_t model = REX_LOAD_U32(door + 72), buffer = REX_LOAD_U32(0x82FBE3C0);
  const bool locked = REX_LOAD_U8(door + 1184) != 0;
  if (light < 0 || !model || buffer > 1 || locked != (REX_LOAD_U8(door + 1185) != 0)) return;
  const uint32_t state = model + 216 + buffer * 80;
  if (!REX_LOAD_U32(state + 4)) return;
  PPCContext call = ctx;
  call.r3.u64 = state; call.r4.s64 = light; call.f1.f64 = locked ? 0.0 : 1.0;
  sub_825DB4E8(call, base);
}
}  // namespace

REX_EXTERN(__imp__sub_82561240);
REX_HOOK_RAW(sub_82561240)
{
  // Door root-motion and the completion state machine must advance together.
  // Run their native update at the original 30 Hz cadence, accumulating real
  // simulation time instead of dropping fractional high-FPS animation steps.
  struct Clock { uint32_t model=0, setup=0; double pending=0; };
  static thread_local std::unordered_map<uint32_t, Clock> clocks;
  const uint32_t door=ctx.r3.u32;
  const double dt=ctx.f1.f64;
  if (!door || !std::isfinite(dt) || dt<=0 || dt>.1) {
    clocks.erase(door);
    __imp__sub_82561240(ctx,base);
    return;
  }
  if(clocks.size()>4096)clocks.clear();
  auto& clock=clocks[door];
  const uint32_t model=REX_LOAD_U32(door+72),setup=REX_LOAD_U32(door+84);
  if(clock.model!=model||clock.setup!=setup)clock={model,setup,0};
  clock.pending+=dt;
  if(clock.pending+1e-9<1.0/30.0){
    RefreshDoor(ctx,base,door);
    return;
  }
  const double elapsed=clock.pending;
  clock.pending=0;
  ctx.f1.f64=elapsed;
  __imp__sub_82561240(ctx,base);
}

REX_EXTERN(__imp__sub_8239FA38);
REX_HOOK_RAW(sub_8239FA38)
{
  // Only front-end intro/attract requests. Keep native initialization,
  // null-movie completion and title transitions; mission movies are untouched.
  const bool startup = (ctx.lr == 0x82626D40 && ctx.r3.u32 == 0x820CC344) ||
                       (ctx.lr == 0x8222D57C &&
                        (ctx.r3.u32 == 0x82096A00 || ctx.r3.u32 == 0x82096A1C));
  if (REXCVAR_GET(pdz_skip_intro) && startup &&
      REX_LOAD_U32(0x82E2F564) == 0)
  {
    REXLOG_INFO("Skip intro: bypassing startup movie {:08X}", ctx.r3.u32);
    ctx.r3.u64 = 0;
    return;
  }
  __imp__sub_8239FA38(ctx, base);
}

REX_EXTERN(__imp__sub_823CFBA0);
REX_HOOK_RAW(sub_823CFBA0)
{
  // DarkXuiStartAttract's timer starts the demonstration after the title
  // screen is idle. Keep PRESS START waiting for real input when intro
  // skipping is enabled; preserve all other scene/input messages.
  const uint32_t message = ctx.r4.u32;
  if (REXCVAR_GET(pdz_skip_intro) && message &&
      REX_LOAD_U32(message + 4) == 39) {
    const uint32_t timer = REX_LOAD_U32(message + 16);
    if (timer && REX_LOAD_U32(timer) == 1235) {
      ctx.r3.u64 = 0;
      return;
    }
  }
  __imp__sub_823CFBA0(ctx, base);
}

namespace game_patches
{
  bool IsEnabled(PatchId patch)
  {
    switch (patch)
    {
    case PatchId::Fps60Unlock:
      return REXCVAR_GET(pdz_fps60_unlock);
    case PatchId::AspectRatio16_9:
      return REXCVAR_GET(pdz_aspect_ratio_16_9);
    }
    return false;
  }
} // namespace game_patches

namespace
{
  bool WriteGuestBytes(uint32_t address, const uint8_t *bytes, uint32_t size)
  {
    if (!bytes || !size)
    {
      REXLOG_WARN("Cannot apply game patch at guest address {:08X}: empty patch data", address);
      return false;
    }

    auto *rt = rex::Runtime::instance();
    auto *memory = rt ? rt->memory() : nullptr;
    auto *heap = memory ? memory->LookupHeap(address) : nullptr;
    if (!heap)
    {
      REXLOG_WARN("Cannot apply game patch at guest address {:08X}: no guest heap", address);
      return false;
    }

    const uint64_t last_address = static_cast<uint64_t>(address) + size - 1;
    if (last_address > UINT32_MAX ||
        address / heap->page_size() != last_address / heap->page_size())
    {
      REXLOG_WARN("Cannot apply game patch at guest address {:08X}: range crosses a guest page",
                  address);
      return false;
    }

    constexpr uint32_t writable = rex::memory::kMemoryProtectRead |
                                  rex::memory::kMemoryProtectWrite;
    uint32_t old_protect{};
    if (!heap->Protect(address, size, writable, &old_protect))
    {
      REXLOG_WARN("Cannot make guest range {:08X}+{:X} writable for game patch", address, size);
      return false;
    }

    std::memcpy(memory->TranslateVirtual(address), bytes, size);
    if (!heap->Protect(address, size, old_protect, nullptr))
    {
      REXLOG_WARN("Cannot restore guest protection for game patch at {:08X}", address);
      return false;
    }
    return true;
  }

  void ApplyAspectRatioPatch()
  {
    if (!game_patches::IsEnabled(game_patches::PatchId::AspectRatio16_9))
    {
      return;
    }

    const auto patch = GameConstants::PatchConstants::AspectRatio();
    const std::array<uint8_t, 4> bytes{
        static_cast<uint8_t>(patch.value >> 24),
        static_cast<uint8_t>(patch.value >> 16),
        static_cast<uint8_t>(patch.value >> 8),
        static_cast<uint8_t>(patch.value)};
    WriteGuestBytes(static_cast<uint32_t>(patch.address), bytes.data(),
                    static_cast<uint32_t>(bytes.size()));
  }
} // namespace

REX_EXTERN(__imp__sub_826DE408);

REX_HOOK_RAW(sub_826DE408)
{
  const auto patch = GameConstants::PatchConstants::Fps60();
  if (ctx.lr == patch.call_site &&
      game_patches::IsEnabled(game_patches::PatchId::Fps60Unlock))
  {
    ctx.r7.u32 = (ctx.r7.u32 & patch.preserve_mask) | patch.set_bits;
  }

  __imp__sub_826DE408(ctx, base);
}

REX_EXTERN(__imp__sub_8239CBD8);

// The SDK's XGetLanguage ignores user_language; a missing loc folder falls back to English.
REX_HOOK_RAW(sub_8239CBD8)
{
  const auto patch = GameConstants::PatchConstants::Language();
  if (ctx.lr == patch.call_site && base)
  {
    uint32_t language = REXCVAR_GET(user_language);
    if (language < 1 || language > patch.max_language)
    {
      language = 1;
    }
    rex::memory::store_and_swap<uint32_t>(base + patch.address, language);
  }

  __imp__sub_8239CBD8(ctx, base);
}

REX_EXTERN(__imp__sub_82AD4A18);

REX_EXTERN(__imp__sub_824F5830);
REX_HOOK_RAW(sub_824F5830)
{
  // The original add routine dereferences a null free-list entry if the
  // 13-object pool is exhausted. The size cheat must never bypass this bound.
  if (pdz_input::InventoryStorageFull(ctx.r3.u32)) {
    ctx.r3.u64 = 0;
    return;
  }
  __imp__sub_824F5830(ctx, base);
}

REX_HOOK_RAW(sub_82AD4A18)
{
  const uint32_t user_index = ctx.r3.u32;
  const uint32_t state_address = ctx.r4.u32;
  __imp__sub_82AD4A18(ctx, base);
  if ((user_index == 0 || (user_index & 0xFF) == 0xFF) && base && state_address && ctx.r3.u32 == 0)
    pdz_input::Poll(base + state_address);
}
namespace
{
  // Guest FOV scale (float, originally 58). Cameras multiply it by their zoom;
  // the gameplay camera does so in every update (sub_82214C48 -> mode+112).
  constexpr uint32_t kFovScale = 0x820EAF40;
  std::mutex g_fov_mutex;
  float g_fov_first_person = -1.f;  // pdz_fov last applied; -1 before the first
  bool g_fov_overridden = false;    // a third-person value is in the scale now

  bool ValidFov(float fov) { return std::isfinite(fov) && fov >= 40.f && fov <= 120.f; }

  bool WriteFovScale(float fov)
  {
    const auto bits = std::bit_cast<uint32_t>(fov);
    const std::array<uint8_t, 4> bytes{uint8_t(bits >> 24), uint8_t(bits >> 16),
                                      uint8_t(bits >> 8), uint8_t(bits)};
    return WriteGuestBytes(kFovScale, bytes.data(), 4);
  }
} // namespace

namespace game_patches
{
  void ApplyEnabledPatches()
  {
    pdz_input::ValidateImage();
    ApplyAspectRatioPatch();
    UpdateFov();
  }

  void UpdateFov()
  {
    if (!pdz_input::Supported()) return;
    const float fov = static_cast<float>(REXCVAR_GET(pdz_fov));
    if (!ValidFov(fov)) return;
    std::lock_guard lock(g_fov_mutex);
    if (g_fov_first_person == fov) return;
    // During a third-person override only remember the value; RestoreFov
    // writes it back when that camera update ends.
    if (!g_fov_overridden && !WriteFovScale(fov)) return;
    g_fov_first_person = fov;
    REXLOG_INFO("PDZ FOV scale applied: {}", fov);
  }

  bool OverrideFov(float fov)
  {
    if (!pdz_input::Supported() || !ValidFov(fov)) return false;
    std::lock_guard lock(g_fov_mutex);
    if (!ValidFov(g_fov_first_person) || fov == g_fov_first_person) return false;
    if (!WriteFovScale(fov)) return false;
    g_fov_overridden = true;
    return true;
  }

  void RestoreFov()
  {
    std::lock_guard lock(g_fov_mutex);
    if (!g_fov_overridden) return;
    g_fov_overridden = false;
    WriteFovScale(g_fov_first_person);
  }
} // namespace game_patches

REX_EXTERN(__imp__sub_8252FAB0);
REX_HOOK_RAW(sub_8252FAB0)
{
  // At this call site in sub_825B31D0, f17 is the smoothed ADS pose weight.
  // Later code uses it for the weapon's own +140/+144/+148 position offsets
  // and (1-f17) for hip yaw/sway. Override only this local-player render path;
  // do not change shared weapon definitions, gameplay aim flags, or FOV.
  const bool site = ctx.lr == 0x825B34C4;
  const bool force = site && pdz_input::ForceAimPose(ctx.r31.u32);
  const uint32_t player = ctx.r31.u32;
  __imp__sub_8252FAB0(ctx, base);
  if (force) ctx.f17.f64 = 1.0;
  // The weight in use: view model offsets fade out with it (view_model.cpp).
  if (site) pdz_view_model::SetAimWeight(player, static_cast<float>(ctx.f17.f64));
}

REX_EXTERN(__imp__sub_82AD4A78);
REX_HOOK_RAW(sub_82AD4A78) {
  const auto user = ctx.r3.u32;
  const auto flags = ctx.r4.u32;
  const auto out = ctx.r5.u32;
  __imp__sub_82AD4A78(ctx, base);
  if (ctx.r3.u32 == 4306 && (!(flags & 0xFF) || (flags & 1)) &&
      pdz_input::MenuKeystroke((flags & 0x40000000) ? 0 : user, out)) ctx.r3.u64 = 0;
  if (ctx.r3.u32 == 0 && out && pdz_campaign::BackKey(REX_LOAD_U16(out), REX_LOAD_U16(out + 4)))
    ctx.r3.u64 = 4306;
}
REX_EXTERN(__imp__sub_82AD4A58);
REX_HOOK_RAW(sub_82AD4A58) {
  const auto user_ptr = ctx.r3.u32;
  const auto flags = ctx.r4.u32;
  const auto out = ctx.r5.u32;
  const auto user = REX_LOAD_U32(user_ptr);
  __imp__sub_82AD4A58(ctx, base);
  if (ctx.r3.u32 == 4306 && (!(flags & 0xFF) || (flags & 1)) &&
      pdz_input::MenuKeystroke((flags & 0x40000000) ? 0 : user, out)) {
    REX_STORE_U32(user_ptr, 0); ctx.r3.u64 = 0;
  }
  if (ctx.r3.u32 == 0 && out && pdz_campaign::BackKey(REX_LOAD_U16(out), REX_LOAD_U16(out + 4)))
    ctx.r3.u64 = 4306;
}
REX_EXTERN(__imp__sub_826DF960);
REX_HOOK_RAW(sub_826DF960) {
  pdz_shaders::Wait();
  pdz_input::PaceFrame();
  pdz::engine::scene::NoteGameplayCamera(!pdz_cutscene::Active());
  pdz::engine::OnSwap(ctx,base);
}

REX_EXTERN(__imp__sub_823F58F8);
REX_HOOK_RAW(sub_823F58F8) {
  uint32_t item = 0;
  if (pdz_input::InventoryPageItem(ctx.r3.u32, ctx.r4.u32, item)) {
    ctx.r3.u64 = item;
    return;
  }
  __imp__sub_823F58F8(ctx, base);
}

// The weapon menu's highlight. Its update (sub_824F96A8, r27 the player's weapon
// handling) passes in r8 the selected weapon's first slot counted over every
// weapon carried; the menu's four slots show one page of them.
REX_EXTERN(__imp__sub_823A89E8);
REX_HOOK_RAW(sub_823A89E8) {
  if (uint32_t(ctx.lr) == 0x824F98E4) {
    const uint32_t player = REX_LOAD_U32(ctx.r27.u32 + 76);
    int slot = ctx.r8.s32;
    const bool list = pdz_weapon_menu::Update(ctx, base, player, slot);
    if (pdz_input::InventoryHighlight(player, slot)) ctx.r8.s64 = slot;
    if (list) ctx.r8.s64 = -1;  // the list lights its own (weapon_menu.cpp)
  }
  __imp__sub_823A89E8(ctx, base);
}

// A slot's icon: the second of a pair has its own (+12 of the weapon's entry),
// also when the first is on another page.
REX_EXTERN(__imp__sub_823F5BC0);
REX_HOOK_RAW(sub_823F5BC0) {
  const uint32_t ui = ctx.r3.u32;
  uint32_t item = 0;
  bool second = false;
  if (pdz_weapon_menu::ButtonItem(base, ui, item, second)) {
    const uint32_t icons = 0x82D27CC8 + item * 20, pair = REX_LOAD_U32(icons + 12);
    ctx.r3.u64 = second && pair ? pair : REX_LOAD_U32(icons + 8);
    return;
  }
  __imp__sub_823F5BC0(ctx, base);
  if (const uint32_t id = pdz_input::InventorySecondOfPair(ui))
    if (const uint32_t icon = REX_LOAD_U32(0x82D27CC8 + id * 20 + 12)) ctx.r3.u64 = icon;
}
