#include "generated/default/pdzstocktu3_init.h"
#include "game_cvars.h"
#include "mousehook.h"
#include <rex/runtime.h>
#include <rex/system/xmemory.h>

namespace {
bool CheckpointStateReadable(uint32_t address, uint32_t bytes) {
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
}

// Called only at audited native checkpoint-event difficulty branches. The
// original mission trigger and native retry/reconstruction still do the work;
// this must never change session difficulty or bypass an objective/AI check.
bool PdzModernCheckpoints(uint8_t* base) {
  if (!pdz_input::Supported() || REXCVAR_GET(pdz_campaign_rules) != 1 ||
      !CheckpointStateReadable(0x82D6BFD8, 4)) return false;
  const auto session = REX_LOAD_U32(0x82D6BFD8);
  return CheckpointStateReadable(session, 44) &&
      REX_LOAD_U32(session + 40) == 0 &&
      REX_LOAD_U32(session + 4) <= 3 &&
      REX_LOAD_U8(session + 25) < 14;
}
