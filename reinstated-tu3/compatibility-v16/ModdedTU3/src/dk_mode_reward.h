#pragma once
// Receipt for the mission-end "New Cheat Available: DK Mode" notice (dk_mode.h).
// Separate from dk_mode.h because dance_reward_progress.h includes <windows.h>,
// whose min/max macros break other headers.
#include "dance_reward_progress.h"
#include "dk_mode.h"

namespace pdz_dk_mode {
inline pdz_dance::Progress reward_progress{"dk-mode-reward-announced-v1.txt",
                                           "PDZ_DK_MODE_REWARD_ANNOUNCED_V1", "DK Mode reward"};
}  // namespace pdz_dk_mode
