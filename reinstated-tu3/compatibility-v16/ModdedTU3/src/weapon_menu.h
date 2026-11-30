#pragma once
#include <cstdint>
struct PPCContext;

// The whole weapon list in the HUD's weapon menu (weapon_menu.cpp).
namespace pdz_weapon_menu {
// The menu's update (sub_823A89E8 from sub_824F96A8): r3 the HUD, slot the
// selected weapon's first slot over everything carried. True: the whole list
// shows and the game's own highlight is not needed.
bool Update(PPCContext& ctx, uint8_t* base, uint32_t player, int slot);
// A slot button this menu fills. True: item is its weapon (0: none).
bool ButtonItem(uint8_t* base, uint32_t ui, uint32_t& item, bool& second_of_pair);
}
