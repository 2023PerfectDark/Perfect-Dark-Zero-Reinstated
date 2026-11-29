#pragma once
#include <cstdint>

namespace pdz_challenge {
// Native impact regions 1 and 2 are the head. This policy is used only
// for direct weapon impacts; radial explosion damage keeps its native path.
constexpr bool BlockBodyImpact(bool enabled, bool campaign, bool enemy,
                               bool directWeapon, uint32_t region) {
  return enabled && campaign && enemy && directWeapon &&
         region != 1 && region != 2;
}
}
