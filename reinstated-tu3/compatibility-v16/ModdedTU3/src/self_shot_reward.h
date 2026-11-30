#pragma once
// Receipt for the mission-end "New Cheat Available: Invisibility" notice of
// "Intrusive Thoughts Wins Again" (self_shot.h). Separate from self_shot.h
// because dance_reward_progress.h includes <windows.h>, whose min/max macros
// break other headers.
#include "dance_reward_progress.h"
#include "self_shot.h"

namespace pdz_self_shot {
inline pdz_dance::Progress reward_progress{"self-shot-reward-announced-v1.txt",
                                           "PDZ_SELF_SHOT_REWARD_ANNOUNCED_V1", "self-shot reward"};
}  // namespace pdz_self_shot
