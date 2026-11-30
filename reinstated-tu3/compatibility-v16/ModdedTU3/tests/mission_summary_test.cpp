#include "../src/mission_summary_policy.h"
#include <cassert>
#include <limits>
int main() {
  using namespace pdz_results;
  Summary s{};
  s.completed = true; s.mission = 1; s.campaign_style = 1;
  s.target_seconds = 240; s.time_cs = 23999;
  assert(EarnedAlertedGuards(s));
  s.time_cs = 24000; assert(!EarnedAlertedGuards(s));
  s.time_cs = 24001; assert(!EarnedAlertedGuards(s));
  s.time_cs = 0; assert(!EarnedAlertedGuards(s));
  s.time_cs = 23999;
  s.completed = false; assert(!EarnedAlertedGuards(s)); s.completed = true;
  s.mode = 2; assert(!EarnedAlertedGuards(s)); s.mode = 0;
  s.mission = 2; assert(!EarnedAlertedGuards(s)); s.mission = 1;
  s.difficulty = 1; assert(!EarnedAlertedGuards(s)); s.difficulty = 0;
  s.campaign_style = 0; assert(!EarnedAlertedGuards(s)); s.campaign_style = 1;
  s.target_seconds = 0; assert(!EarnedAlertedGuards(s));
  s.target_seconds = 300; s.time_cs = 29999; assert(EarnedAlertedGuards(s));
  assert(Clock(23999) == "3:59.99"); assert(Clock(24000) == "4:00.00");
  assert(Accuracy(s) == 0);
  s.shots = 20; s.head_hits = 2; s.body_hits = 6; s.limb_hits = 2;
  assert(Accuracy(s) == 50);
  // Dance rewards have no speedrun, difficulty or play-style requirement.
  s.mission=1;s.mode=0;s.completed=true;s.time_cs=999999;s.target_seconds=0;
  for(unsigned style=0;style<2;++style)for(unsigned difficulty=0;difficulty<4;++difficulty){
    s.campaign_style=style;s.difficulty=difficulty;assert(CanAnnounceDanceReward(s));
  }
  s.completed=false;assert(!CanAnnounceDanceReward(s));s.completed=true;
  s.mission=2;assert(!CanAnnounceDanceReward(s));s.mission=1;
  s.mode=2;assert(!CanAnnounceDanceReward(s));s.mode=0;
  assert(!HasNewCheat(s));s.dance_reward_time=123;assert(HasNewCheat(s));
  s.newly_unlocked=true;assert(HasNewCheat(s));s.dance_reward_time=0;assert(HasNewCheat(s));
  // The self-shot (Invisibility) reward follows any completed solo campaign
  // mission, since the leg shot can happen anywhere.
  s.newly_unlocked=false;
  for(unsigned mission:{0u,1u,2u,7u,12u}){s.mission=mission;assert(CanAnnounceSelfShotReward(s));}
  s.completed=false;assert(!CanAnnounceSelfShotReward(s));s.completed=true;
  s.mode=2;assert(!CanAnnounceSelfShotReward(s));s.mode=0;
  assert(!HasNewCheat(s));s.self_shot_reward_time=456;assert(HasNewCheat(s));
  // DK Mode (three missed headshots at maximum zoom) also follows any
  // completed solo campaign mission.
  s.self_shot_reward_time=0;
  for(unsigned mission:{0u,1u,5u,11u}){s.mission=mission;assert(CanAnnounceDkModeReward(s));}
  s.completed=false;assert(!CanAnnounceDkModeReward(s));s.completed=true;
  s.mode=1;assert(!CanAnnounceDkModeReward(s));s.mode=0;
  assert(!HasNewCheat(s));s.dk_mode_reward_time=789;assert(HasNewCheat(s));
}
