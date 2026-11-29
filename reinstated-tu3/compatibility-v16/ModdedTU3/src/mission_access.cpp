#include "generated/default/pdzstocktu3_init.h"
#include "mousehook.h"
#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/runtime.h>
#include <rex/system/xmemory.h>

REXCVAR_DEFINE_BOOL(pdz_unlock_perfect_agent, false, "Debug",
    "Expose Perfect Agent for the selected local profile without changing campaign completion records")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

namespace pdz_mission_access {
bool Readable(uint32_t address, uint32_t bytes) {
  auto* runtime = rex::Runtime::instance();
  if (!runtime || !address || uint64_t(address) + bytes > 0x100000000ull) return false;
  for (uint64_t at = address; at < uint64_t(address) + bytes;) {
    auto* heap = runtime->memory()->LookupHeap(uint32_t(at));
    uint32_t protection = 0;
    if (!heap || !heap->QueryProtect(uint32_t(at), &protection) ||
        !(protection & rex::memory::kMemoryProtectRead)) return false;
    at = (at / heap->page_size() + 1) * heap->page_size();
  }
  return true;
}

bool PerfectAgentTestAvailable(uint8_t* base, uint32_t profile,
                               uint32_t mission, uint32_t difficulty) {
  if (!REXCVAR_GET(pdz_unlock_perfect_agent) || !pdz_input::Supported() ||
      difficulty != 2 || mission > 14 || !Readable(profile, 9964) ||
      !Readable(0x82E74070, 21) || !Readable(0x82D6BFD8, 4) ||
      !Readable(0x82D6C2C8, 4)) return false;
  const auto session = REX_LOAD_U32(0x82D6BFD8);
  if (!Readable(session, 44) || REX_LOAD_U32(session + 40) > 1 ||
      mission >= REX_LOAD_U32(0x82D6C2C8)) return false;
  // Native menu callers resolve the unselected (255) slot to local profile 0.
  const uint32_t selected = REX_LOAD_U8(0x82E74070 + 20);
  return REX_LOAD_U32(profile + 9960) == (selected == 255 ? 0u : selected);
}
}

REX_EXTERN(__imp__sub_82508148);
REX_HOOK_RAW(sub_82508148) {
  const auto profile = ctx.r3.u32, mission = ctx.r4.u32, difficulty = ctx.r5.u32;
  __imp__sub_82508148(ctx, base);
  // This is the availability query used by the native difficulty buttons.
  // Keep completion getters/writers and Dark Agent's native unlock untouched.
  if (pdz_mission_access::PerfectAgentTestAvailable(base, profile, mission, difficulty))
    ctx.r3.u64 = 1;
}
