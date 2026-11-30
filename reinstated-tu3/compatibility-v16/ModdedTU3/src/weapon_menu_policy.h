#pragma once
// The weapon menu with more weapons than its four slots hold (Ignore weapon
// size): one page shows at a time and follows the selected weapon. A page turned
// by hand stays until the selection or the weapons change. Pure logic, tested by
// tests/weapon_menu_test.cpp; the game side is in mousehook.cpp.
#include "input_logic.h"
#include <array>
#include <cstdint>

namespace pdz_input {
// The weapons carried, in the game's order; each takes 1 to 3 slots.
struct MenuWeapons {
  std::array<uint32_t, 13> ids{}, entities{};
  std::array<int, 13> sizes{};
  int count = 0;
  bool operator==(const MenuWeapons&) const = default;
};

// The weapon that begins at this slot, counted over all weapons (-1: none).
inline int IndexOfSlot(const MenuWeapons& w, int slot) {
  for (int i = 0, used = 0; i < w.count && used <= slot; used += std::clamp(w.sizes[i++], 1, 3))
    if (used == slot) return i;
  return -1;
}

// The weapon before `current`, from a function that finds the one after a weapon
// (0: none): the last one found before `current` comes round.
template <typename Next>
uint32_t PreviousWeapon(uint32_t current, Next next) {
  std::array<uint32_t, 16> seen{};
  uint32_t last = 0;
  for (size_t n = 0; n < seen.size(); ++n) {
    const uint32_t found = next(last ? last : current);
    if (!found || found == current) break;
    if (std::find(seen.begin(), seen.begin() + n, found) != seen.begin() + n) break;
    seen[n] = last = found;
  }
  return last;
}

// The whole list at once, when it does not fit the four slots: rows of four, the
// last one where the four slots are. More than three rows: rows of eight, and
// smaller if that is still more than three.
struct ListLayout {
  struct Place { int row = 0, column = 0; };
  bool active = false;
  int columns = 4, rows = 1;
  float scale = 1.f;
  std::array<Place, 13> at{};
};
inline ListLayout LayOutList(const MenuWeapons& w) {
  ListLayout l;
  const auto pack = [&](int columns) {
    int row = 0, used = 0;
    for (int i = 0; i < w.count; ++i) {
      const int size = std::clamp(w.sizes[i], 1, 3);
      if (used + size > columns) { ++row; used = 0; }
      l.at[i] = {row, used};
      used += size;
    }
    l.columns = columns;
    l.rows = row + 1;
  };
  pack(4);
  l.active = l.rows > 1;
  if (l.rows > 3) pack(8);
  if (l.rows > 3) l.scale = 3.f / float(l.rows);
  return l;
}

class WeaponMenu {
 public:
  // Call with what the player carries before anything below. reveal: a menu that
  // lists the weapons is open and turns to one just added.
  void Update(uint32_t player, const MenuWeapons& weapons, bool reveal) {
    const bool known = player == player_;
    if (!known) { *this = {}; player_ = player; }
    if (known && weapons == weapons_) return;
    by_hand_ = known && reveal && weapons.count > weapons_.count;
    weapons_ = weapons;
    layout_ = PaginateInventory(weapons.sizes, weapons.count);
    page_ = by_hand_ ? layout_.pages - 1 : std::min(page_, layout_.pages - 1);
  }

  // The selected weapon's first slot, counted over all weapons as the game does
  // (-1: none). Returns the slot to highlight on the page that shows (-1: none).
  int Select(int slot) {
    const int index = At(0, slot);
    const uint32_t entity = index >= 0 ? weapons_.entities[index] : 0;
    if (entity != selected_) { selected_ = entity; by_hand_ = false; }
    if (index < 0) return -1;
    if (!by_hand_) page_ = PageOf(index);
    return PageOf(index) == page_ ? slot - FirstSlot(page_) : -1;
  }

  // The index-th weapon of the page (0: none).
  uint32_t Item(uint32_t index) const {
    const uint64_t at = uint64_t(layout_.starts[page_]) + index;
    return at < uint64_t(layout_.starts[page_ + 1]) ? weapons_.ids[size_t(at)] : 0;
  }

  // The weapon that begins at this slot of the page, if one with the same id comes
  // before it on any page (the second of a pair); 0 otherwise.
  uint32_t SecondOfPair(int slot) const {
    const int index = At(layout_.starts[page_], slot);
    if (index < 0 || index >= layout_.starts[page_ + 1]) return 0;
    for (int i = 0; i < index; ++i)
      if (weapons_.ids[i] == weapons_.ids[index]) return weapons_.ids[index];
    return 0;
  }

  void Turn(int direction) {
    page_ = ((page_ + direction) % layout_.pages + layout_.pages) % layout_.pages;
    by_hand_ = true;
  }
  int Page() const { return page_; }
  int Pages() const { return layout_.pages; }

 private:
  int Size(int index) const { return std::clamp(weapons_.sizes[index], 1, 3); }
  // The weapon that begins `slot` slots after weapon `first`.
  int At(int first, int slot) const {
    for (int i = first, used = 0; i < weapons_.count && used <= slot; used += Size(i++))
      if (used == slot) return i;
    return -1;
  }
  int PageOf(int index) const {
    int page = 0;
    while (page + 1 < layout_.pages && index >= layout_.starts[page + 1]) ++page;
    return page;
  }
  int FirstSlot(int page) const {
    int slot = 0;
    for (int i = 0; i < layout_.starts[page]; ++i) slot += Size(i);
    return slot;
  }

  uint32_t player_ = 0, selected_ = 0;
  MenuWeapons weapons_{};
  InventoryLayout layout_{};
  int page_ = 0;
  bool by_hand_ = false;
};
}  // namespace pdz_input
