// Runs the unchanged production policy against checked, read-only guest memory.
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <map>
#include <utility>
#include <vector>

namespace {
constexpr uint32_t session = 0x200000, sessionGlobal = 0x82D6BFD8;
unsigned checks = 0, reads = 0, rangeChecks = 0;
bool supported = true;
int campaignRules = 1;
std::map<uint32_t, uint8_t> memory;
std::vector<std::pair<uint32_t, uint32_t>> blocks;
std::vector<std::pair<uint32_t, uint32_t>> validated;
void Check(bool condition, const char* message) {
  ++checks;
  if (!condition) { std::cerr << "FAIL: " << message << '\n'; std::exit(1); }
}
bool Contains(uint32_t address, uint32_t bytes,
              const std::vector<std::pair<uint32_t, uint32_t>>& ranges) {
  if (!address || uint64_t(address) + bytes > 0x100000000ull) return false;
  for (const auto [begin, size] : ranges)
    if (address >= begin && uint64_t(address) + bytes <= uint64_t(begin) + size) return true;
  return false;
}
bool CheckpointStateReadable(uint32_t address, uint32_t bytes) {
  ++rangeChecks;
  const bool result = Contains(address, bytes, blocks);
  if (result) validated.emplace_back(address, bytes);
  return result;
}
uint32_t Load(uint32_t address, uint32_t bytes) {
  Check(Contains(address, bytes, validated), "each guest load follows a successful full-range preflight");
  uint32_t result = 0;
  for (uint32_t i = 0; i < bytes; ++i) {
    const auto found = memory.find(address + i);
    Check(found != memory.end(), "guest load remains inside the fixture");
    result = (result << 8) | found->second;
  }
  ++reads;
  return result;
}
void Put(uint32_t address, uint32_t value, uint32_t bytes = 4) {
  for (uint32_t i = 0; i < bytes; ++i) memory[address + bytes - i - 1] = uint8_t(value >> (8 * i));
}
void Reset() {
  supported = true; campaignRules = 1;
  blocks = {{sessionGlobal, 4}, {session, 44}};
  memory.clear();
  for (const auto [begin, bytes] : blocks)
    for (uint32_t i = 0; i < bytes; ++i) memory[begin + i] = 0;
  Put(sessionGlobal, session);
  // Unrelated profile/objective/AI state must remain untouched as well.
  memory[0x300000] = 0xA5; memory[session + 39] = 0x69;
}
}
namespace pdz_input { bool Supported() { return supported; } }
#define REXCVAR_GET(name) campaignRules
#define REX_LOAD_U32(address) Load(address, 4)
#define REX_LOAD_U8(address) uint8_t(Load(address, 1))
// No guest-store macros are supplied: a future production write fails to compile.
#include "modern_checkpoints.inc"

void Query(bool expected) {
  const auto before = memory;
  const auto originalRules = campaignRules;
  reads = rangeChecks = 0; validated.clear();
  Check(PdzModernCheckpoints(nullptr) == expected, "checkpoint policy matches campaign/session state");
  Check(memory == before, "policy never writes guest session, difficulty, profile, or objective state");
  Check(campaignRules == originalRules, "policy leaves campaign rules unchanged");
}

// These snippets are extracted from the stock and patched generated sources,
// preserving the original branch, native flag checks and event-word store.
union GateRegister { uint64_t u64{}; int64_t s64; uint32_t u32; int32_t s32; };
struct GateCompare {
  bool lt{}, eq{}, gt{};
  template<class T> void compare(T a, T b, int) { lt = a < b; eq = a == b; gt = a > b; }
};
struct GateContext { GateRegister r6, r9, r10, r11, r24, r30, r31; GateCompare cr0, cr6; int xer{}; };
using Gate = void (*)(GateContext&, uint8_t*);
struct GateCase { Gate stock, patched; uint32_t word, mask, nativeMaximum, deniedFlags; };
constexpr uint32_t actor = 0x400000, events = 0x500000, nativeFlags = 0x82E426F8;
unsigned eventWrites = 0;
uint32_t GateLoad(uint32_t address, uint32_t bytes) {
  Check(Contains(address, bytes, blocks), "native gate only reads its expected guest fields");
  uint32_t result = 0;
  for (unsigned i = 0; i < bytes; ++i) result = (result << 8) | memory.at(address + i);
  return result;
}
void GateStore(uint32_t address, uint32_t value) {
  Check(address >= events && address + 4 <= events + 32, "only native checkpoint event words are written");
  Put(address, value); ++eventWrites;
}
#undef REX_LOAD_U32
#undef REX_LOAD_U8
#define REX_LOAD_U32(address) GateLoad(address, 4)
#define REX_LOAD_U8(address) uint8_t(GateLoad(address, 1))
#define REX_STORE_U32(address, value) GateStore(address, value)
#include "native_checkpoint_gates.inc"

void GateQuery(const GateCase& test, bool patched, uint32_t mission,
               uint32_t difficulty, int rules, uint8_t flags) {
  Reset(); campaignRules = rules;
  Put(session + 25, mission, 1); Put(session + 4, difficulty);
  for (unsigned offset : {1004u, 1028u, 2580u}) {
    blocks.emplace_back(actor + offset, 4); Put(actor + offset, events);
  }
  blocks.emplace_back(events, 32);
  for (unsigned i = 0; i < 32; i += 4) Put(events + i, 0x401);
  blocks.emplace_back(nativeFlags, 1); Put(nativeFlags, flags, 1);
  auto expectedMemory = memory;
  const bool expected = !(flags & test.deniedFlags) &&
      (difficulty <= test.nativeMaximum || (patched && rules == 1 && mission < 14));
  if (expected) {
    const auto value = 0x401 | test.mask;
    for (unsigned i = 0; i < 4; ++i) expectedMemory[events + test.word + 3 - i] = uint8_t(value >> (i * 8));
  }
  GateContext ctx;
  ctx.r11.u32 = difficulty; ctx.r24.u32 = ctx.r30.u32 = ctx.r31.u32 = actor;
  ctx.r6.u32 = events; ctx.r9.u32 = nativeFlags - 9976;
  eventWrites = 0; validated.clear();
  (patched ? test.patched : test.stock)(ctx, nullptr);
  Check(eventWrites == unsigned(expected), "actual native gate emits exactly one permitted checkpoint event");
  Check(memory == expectedMemory, "only the selected event changes; difficulty and other events remain unchanged");
}

int main() {
  for (int rules : {0, 1, 2}) {
    for (uint32_t mission = 0; mission < 14; ++mission) {
      for (uint32_t difficulty = 0; difficulty < 4; ++difficulty) {
        Reset(); campaignRules = rules;
        Put(session + 25, mission, 1); Put(session + 4, difficulty);
        Query(rules == 1);
        if (rules != 1) Check(reads == 0 && rangeChecks == 0, "Original and Classic never touch guest state");
      }
    }
  }
  Reset(); supported = false; blocks.clear(); Query(false);
  Check(reads == 0 && rangeChecks == 0, "unsupported executable never touches guest state");
  for (int rules : {-1, 3, 0x7fffffff}) { Reset(); campaignRules = rules; Query(false); }
  for (uint32_t mode : {1u, 2u, 3u, 0xffffffffu}) {
    Reset(); Put(session + 40, mode); Query(false);
  }
  for (uint32_t mission : {14u, 15u, 254u, 255u}) {
    Reset(); Put(session + 25, mission, 1); Query(false);
  }
  for (uint32_t difficulty : {4u, 255u, 0xffffffffu}) {
    Reset(); Put(session + 4, difficulty); Query(false);
  }
  for (uint32_t pointer : {0u, session + 1, 0x300000u, 0xfffffff0u}) {
    Reset(); Put(sessionGlobal, pointer); Query(false);
  }
  // A short global/header is rejected before attempting any unchecked read.
  for (unsigned i = 0; i < 2; ++i) {
    Reset(); --blocks[i].second; Query(false);
    Check(reads == i, "truncated range rejects before reading its fields");
    Reset(); blocks.erase(blocks.begin() + i); Query(false);
  }
  Reset(); blocks.clear(); Query(false);
  Check(reads == 0, "missing guest memory never dereferences session global");
  for (const auto& test : gates) {
    for (bool patched : {false, true}) {
      for (int rules : {0, 1, 2})
        for (uint32_t mission = 0; mission < 14; ++mission)
          for (uint32_t difficulty = 0; difficulty < 4; ++difficulty)
            GateQuery(test, patched, mission, difficulty, rules, 0);
      for (uint8_t flags : {uint8_t(2), uint8_t(0x20), uint8_t(0x22)})
        GateQuery(test, patched, 6, 3, 1, flags);
      GateQuery(test, patched, 14, 3, 1, 0);
    }
  }
  std::cout << "PASS: " << checks << " production-policy and native-gate checks (14 missions x 4 difficulties, Original/Classic, solo, Surface, invalid state, read-only policy)\n";
  std::cout << "PASS: all " << sizeof(gates) / sizeof(gates[0]) << " actual native/patched gates preserve difficulty, unrelated event bits, native flag restrictions and Original/Classic behavior\n";
}
