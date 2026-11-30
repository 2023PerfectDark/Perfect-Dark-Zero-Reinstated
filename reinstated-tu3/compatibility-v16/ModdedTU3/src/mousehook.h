#pragma once

#include <cstdint>
#include <rex/ui/window.h>
struct PPCContext;

namespace pdz_input {
void Attach(rex::ui::Window* window);
void Detach();
void ValidateImage();
bool Supported();
struct Pointer {
  float x, y; uint64_t motion, click; bool active;
  bool held; uint64_t press; float press_x, press_y; bool press_pending;
};
Pointer MenuPointer();
void PointerAccept(uint64_t click, uint16_t key = 0x5800);
void PointerDialogAccept(uint64_t click, uint16_t key);
void InventoryMenuRendered();
bool CrosshairVisible();
bool WeatherVisible(bool cinematic=false);
bool ForceAimPose(uint32_t player);
void SetGameplayInputActive(bool active);
bool InventoryStorageFull(uint32_t inventory);
// Called only on the guest input polling thread, for guest user zero.
void Poll(uint8_t* state);
void UpdateLockpick(PPCContext& ctx, uint8_t* base);
}

namespace pdz_input { bool MenuKeystroke(uint32_t user, uint32_t address); void PaceFrame(); }

// Weapon menu pages while "Ignore weapon size" is on (weapon_menu_policy.h).
namespace pdz_input {
// The item at `index` of the page an inventory slot button shows. False: not
// paged, the game's own lookup runs.
bool InventoryPageItem(uint32_t ui, uint32_t index, uint32_t& item);
// The selected weapon's first slot over everything carried (-1: none), turned
// into the slot to highlight on its page. False: not paged.
bool InventoryHighlight(uint32_t player, int& slot);
struct MenuWeapons;
// What this player carries, if it is the local one with the option on.
bool LocalMenuWeapons(uint32_t player, MenuWeapons& out);
bool LocalMenuPlayer(uint32_t player);
// The wheel notch behind the weapon switch press the game is taking now (0: none,
// see wheel_bindings.h), and that it opened the weapon menu.
int TakeWheelScroll();
void WheelScrolled();
// The weapon id of this button's slot if it is the second of a pair; 0 otherwise.
uint32_t InventorySecondOfPair(uint32_t ui);
void ChangeInventoryPage(int direction);
int InventoryPage();
int InventoryPages();
}
