#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <map>
#include <utility>
#include <vector>

namespace {
unsigned checks = 0, calls = 0;
bool enabled = false, supported = true;
uint64_t nativeResult = 0;
std::array<uint32_t, 3> received{};
constexpr uint32_t profile = 0x100000, session = 0x200000;
std::map<uint32_t, uint32_t> memory;
std::vector<std::pair<uint32_t, uint32_t>> blocks;
void Check(bool condition, const char* message) {
  ++checks;
  if (!condition) { std::cerr << "FAIL: " << message << '\n'; std::exit(1); }
}
uint32_t Load(uint32_t address) {
  const auto found = memory.find(address);
  Check(found != memory.end(), "production hook reads only expected guest fields");
  return found->second;
}
void Reset() {
  enabled = supported = true;
  nativeResult = 0;
  blocks = {{profile, 9964}, {session, 44}, {0x82E74070, 21},
            {0x82D6BFD8, 4}, {0x82D6C2C8, 4}};
  memory = {{profile + 9960, 0}, {0x82E74070 + 20, 0},
            {0x82D6BFD8, session}, {session + 40, 0}, {0x82D6C2C8, 15}};
}
}
union Register { uint64_t u64; uint32_t u32; Register() : u64(0) {} };
struct PPCContext { Register r3, r4, r5; uint64_t lr = 0; };
namespace pdz_input { bool Supported() { return supported; } }
namespace pdz_mission_access {
bool Readable(uint32_t address, uint32_t bytes) {
  for (const auto [begin, size] : blocks)
    if (address >= begin && uint64_t(address) + bytes <= uint64_t(begin) + size) return true;
  return false;
}
}
#define REXCVAR_GET(name) enabled
#define REX_LOAD_U32(address) Load(address)
#define REX_LOAD_U8(address) uint8_t(Load(address))
#define REX_EXTERN(name) void name(PPCContext& ctx, uint8_t* base)
#define REX_HOOK_RAW(name) void name(PPCContext& ctx, uint8_t* base)
void __imp__sub_82508148(PPCContext& ctx, uint8_t*) {
  ++calls;
  received = {ctx.r3.u32, ctx.r4.u32, ctx.r5.u32};
  ctx.r3.u64 = nativeResult;
  // Native code can change volatile argument registers. The override must
  // use the original query, without undoing native register side effects.
  ctx.r4.u64 = 0x88776655;
  ctx.r5.u64 = 0x44332211;
}
#include "mission_access_hook.inc"

void Query(uint32_t p, uint32_t mission, uint32_t difficulty, uint64_t expected) {
  PPCContext ctx;
  ctx.r3.u64 = p; ctx.r4.u64 = mission; ctx.r5.u64 = difficulty; ctx.lr = 0x824067AC;
  const auto before = memory;
  const auto beforeCalls = calls;
  sub_82508148(ctx, nullptr);
  Check(calls == beforeCalls + 1, "native query runs exactly once");
  Check(received == std::array<uint32_t, 3>{p, mission, difficulty}, "native receives unchanged inputs");
  Check(ctx.r3.u64 == expected, "availability result matches expected override");
  Check(ctx.r4.u64 == 0x88776655 && ctx.r5.u64 == 0x44332211 && ctx.lr == 0x824067AC,
        "native register effects and return address are preserved");
  Check(memory == before, "no completion or profile memory is written");
}

int main() {
  Reset();
  for (uint32_t mission = 0; mission <= 14; ++mission) Query(profile, mission, 2, 1);
  enabled = false; Query(profile, 1, 2, 0);
  nativeResult = 7; Query(profile, 1, 2, 7);
  Reset(); supported = false; Query(profile, 1, 2, 0);
  Reset();
  for (uint32_t difficulty : {0u, 1u, 3u, 4u, 0xFFFFFFFFu}) {
    nativeResult = 0; Query(profile, 1, difficulty, 0);
    nativeResult = 1; Query(profile, 1, difficulty, 1);
  }
  Reset();
  for (uint32_t mode : {0u, 1u}) { memory[session + 40] = mode; Query(profile, 1, 2, 1); }
  for (uint32_t mode : {2u, 3u, 0xFFFFFFFFu}) { memory[session + 40] = mode; Query(profile, 1, 2, 0); }
  Reset();
  for (uint32_t mission : {15u, 64u, 0xFFFFFFFFu}) Query(profile, mission, 2, 0);
  memory[0x82D6C2C8] = 14; Query(profile, 14, 2, 0); Query(profile, 13, 2, 1);
  memory[0x82D6C2C8] = 0; Query(profile, 0, 2, 0);
  Reset(); memory[profile + 9960] = 1; Query(profile, 1, 2, 0);
  memory[0x82E74070 + 20] = 1; Query(profile, 1, 2, 1);
  memory[0x82E74070 + 20] = 255; Query(profile, 1, 2, 0);
  memory[profile + 9960] = 0; Query(profile, 1, 2, 1);
  Reset(); Query(0, 1, 2, 0); Query(profile + 1, 1, 2, 0);
  for (size_t i = 0; i < 5; ++i) {
    Reset(); blocks.erase(blocks.begin() + i); Query(profile, 1, 2, 0);
  }
  Reset(); memory[0x82D6BFD8] = 0; Query(profile, 1, 2, 0);
  std::cout << "PASS: " << checks << " local Perfect Agent production-hook checks\n";
}
