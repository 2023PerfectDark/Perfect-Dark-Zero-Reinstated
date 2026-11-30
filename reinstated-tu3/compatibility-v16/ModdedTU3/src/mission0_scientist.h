#pragma once
// Mission 0 (DataCore): a scientist yells when Joanna rides lift A away and
// leaves every living scientist behind (mission0_scientist_policy.h).
#include <cstdint>
struct PPCContext;

namespace pdz_mission0 {
// Main entity tick (sub_8251B718), after the native update.
void Tick(PPCContext& ctx, uint8_t* base);
// Level end and mission (re)load: stop the line and re-arm the opportunity.
void Reset();
}  // namespace pdz_mission0
