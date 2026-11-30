#pragma once
// DK Mode cheat: every character is drawn with a big head, long arms and a
// large held gun (dk_mode.cpp; proportions in dk_mode_policy.h), and other
// characters' bullet hit areas follow the same proportions. Aim, AI and the
// player's own first-person view and hit areas stay native.
// Unlocked by the "DK Mode" achievement: miss three headshots while aiming at
// maximum zoom.
#include <cstdint>
#include <vector>
struct PPCContext;

namespace pdz_dk_mode {
inline constexpr uint32_t Achievement = 0x10052;
// Startup, next to pdz_self_shot::Register.
void Register();
void Award();
bool Unlocked();
// The cheat is switched on and unlocked.
bool Active();
// Main entity tick (sub_8251B718): refreshes the state the draws read.
void Tick();
// Level end and mission load: forget the level's characters.
void Reset();
// AI character constructor / destructor (sub_8257F7E0 / sub_8257FF28).
void ActorCreated(uint32_t actor);
void ActorDestroyed(uint32_t actor);

// Render thread scope around one native model draw (pdz_gore::RenderModel,
// constructed before every other scope so it restores last). A humanoid
// character's skin matrices, or a held gun's world matrix, are edited for the
// draw and restored exactly afterwards.
class Draw {
 public:
  Draw(uint8_t* base, uint32_t model, uint32_t graph, uint32_t frameState);
  ~Draw();
  Draw(const Draw&) = delete;
  Draw& operator=(const Draw&) = delete;

 private:
  uint8_t* base_ = nullptr;
  uint32_t address_ = 0;
  std::vector<uint8_t> saved_;
};

// Simulation thread scope around a character's bullet hit test (sub_82544D88,
// r3 the character): while it is open, the shape tests of the character's
// models (sub_82522AD0) use the big head and long arms. The local player keeps
// hers.
class HitTest {
 public:
  HitTest(uint8_t* base, uint32_t character);
  ~HitTest();
  HitTest(const HitTest&) = delete;
  HitTest& operator=(const HitTest&) = delete;

 private:
  uint32_t previous_ = 0;
};

// Bullet trace scope (sub_8223FC00, before the self-shot Arm): the local
// player's own gun shot at maximum zoom; on exit, a shot that hit no head but
// passed close to a living enemy's head counts as a missed headshot.
class Shot {
 public:
  Shot(PPCContext& ctx, uint8_t* base);
  ~Shot();
  Shot(const Shot&) = delete;
  Shot& operator=(const Shot&) = delete;

 private:
  PPCContext& ctx_;
  uint8_t* base_;
  uint32_t previous_ = 0;
  bool opened_ = false;
};
// Bullet hit (sub_82549040: victim, shooter, hit record): a head hit during
// the open shot.
void NoteHit(uint8_t* base, uint32_t victim, uint32_t shooter, uint32_t record);
}  // namespace pdz_dk_mode
