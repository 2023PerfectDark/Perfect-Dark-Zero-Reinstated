#pragma once
// "Intrusive Thoughts Wins Again": with the first-person body showing, the
// local player can shoot herself in the leg. The first such hit awards the
// achievement, which unlocks the Invisibility cheat - the same setup as the
// Nightclub dance floor achievement that unlocks Invincibility
// (nightclub_dance.h, dance_reward_progress.h). Its mission-end receipt is in
// self_shot_reward.h.
#include <cstdint>

struct PPCContext;

namespace pdz_self_shot {
inline constexpr uint32_t Achievement = 0x10051;
void Register();
void Award();
bool Unlocked();

// Scope around one native bullet trace (sub_8223FC00). For the local player's
// own gun shot aimed steeply down from her first-person eye while her body is
// showing, it adds the native "may hit the shooter" flag (0x20) for this call
// only; her hit test then accepts only her legs (self_shot.cpp hooks).
class Arm {
 public:
  Arm(PPCContext& ctx, uint8_t* base);
  ~Arm();
  Arm(const Arm&) = delete;
  Arm& operator=(const Arm&) = delete;

 private:
  uint32_t previous_ = 0;
};

// Bullet hit (sub_82549040), before native damage: for an armed self-hit, a
// leg awards the achievement and proceeds natively; anything else is refused
// (true: skip the native hit, which then reports 1 like other rejections).
bool RefuseHit(uint8_t* base, uint32_t victim, uint32_t shooter, uint32_t record);
}  // namespace pdz_self_shot
