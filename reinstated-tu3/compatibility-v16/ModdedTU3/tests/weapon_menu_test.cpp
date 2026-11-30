// Weapon menu pages (weapon_menu_policy.h): the page follows the selected weapon,
// the highlight counts on that page, and every weapon carried gets its turn.
#include "../src/weapon_menu_policy.h"
#include "../src/wheel_bindings.h"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

using namespace pdz_input;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

static MenuWeapons Make(const std::vector<std::pair<uint32_t, int>>& list, uint32_t first_entity = 0x1000) {
  MenuWeapons w;
  for (const auto& [id, size] : list) {
    w.ids[w.count] = id;
    w.entities[w.count] = first_entity + uint32_t(w.count) * 0x100;
    w.sizes[w.count++] = size;
  }
  return w;
}

// The game's slot button (sub_823F5AE8 + sub_823F5B78): the item that begins at
// its slot, from the list the menu hands out. sizes: by id.
static uint32_t Button(const WeaponMenu& menu, int slot, const std::vector<int>& sizes) {
  int used = 0;
  for (uint32_t i = 0;; ++i) {
    const uint32_t id = menu.Item(i);
    if (!id) return 0;
    if (used == slot) return id;
    used += sizes[id];
    if (used > slot) return 0;
  }
}

int main() {
  // A carried list taken from the game: P9P, RCP, two Falcons (5 slots).
  std::vector<int> size(64, 0);
  size[2] = 1; size[20] = 2; size[7] = 1;
  WeaponMenu menu;
  const MenuWeapons carried = Make({{2, 1}, {20, 2}, {7, 1}, {7, 1}});
  menu.Update(1, carried, false);
  CHECK(menu.Pages() == 2 && menu.Page() == 0);
  CHECK(menu.Select(0) == 0 && menu.Page() == 0 && Button(menu, 0, size) == 2);
  CHECK(Button(menu, 1, size) == 20 && Button(menu, 2, size) == 0 && Button(menu, 3, size) == 7);
  CHECK(menu.Select(1) == 1 && menu.Page() == 0);
  CHECK(menu.Select(3) == 3 && menu.Page() == 0 && !menu.SecondOfPair(3));
  // The second Falcon is on the other page: shown there, highlighted there, with
  // the pair's icon.
  CHECK(menu.Select(4) == 0 && menu.Page() == 1 && Button(menu, 0, size) == 7);
  CHECK(menu.SecondOfPair(0) == 7 && !menu.SecondOfPair(1) && Button(menu, 1, size) == 0);
  // And around again.
  CHECK(menu.Select(0) == 0 && menu.Page() == 0);
  // Nothing selected (unarmed): no highlight, the page stays.
  CHECK(menu.Select(4) == 0 && menu.Select(-1) == -1 && menu.Page() == 1);
  // A slot no weapon begins at says nothing.
  CHECK(menu.Select(2) == -1 && menu.Page() == 1);

  // Picking something up does not turn the page unless it becomes the selection.
  menu.Update(1, carried, false);
  CHECK(menu.Select(0) == 0 && menu.Page() == 0);
  MenuWeapons more = Make({{2, 1}, {20, 2}, {7, 1}, {7, 1}, {10, 3}});
  size[10] = 3;
  menu.Update(1, more, false);
  CHECK(menu.Pages() == 2 && menu.Select(0) == 0 && menu.Page() == 0);
  CHECK(menu.Select(5) == 1 && menu.Page() == 1 && Button(menu, 1, size) == 10);
  // With a menu open that lists the weapons (buy menu) it does, until the
  // selection changes; the selected weapon is on the other page meanwhile.
  CHECK(menu.Select(0) == 0);
  MenuWeapons bought = Make({{2, 1}, {20, 2}, {7, 1}, {7, 1}, {10, 3}, {37, 3}});
  menu.Update(1, bought, true);
  CHECK(menu.Page() == 2 && menu.Select(0) == -1 && menu.Page() == 2 && menu.Item(0) == 37);
  menu.Update(1, bought, true);
  CHECK(menu.Select(0) == -1 && menu.Page() == 2);
  CHECK(menu.Select(1) == 1 && menu.Page() == 0);

  // Pages turned by hand stay until the selection or the weapons change.
  menu.Turn(1);
  CHECK(menu.Page() == 1 && menu.Select(1) == -1 && menu.Page() == 1);
  menu.Turn(-1); menu.Turn(-1);
  CHECK(menu.Page() == 2 && menu.Select(1) == -1);
  menu.Turn(1);
  CHECK(menu.Page() == 0 && menu.Select(1) == 1);
  menu.Turn(1);
  CHECK(menu.Select(3) == 3 && menu.Page() == 0);
  menu.Turn(1);
  menu.Update(1, more, false);  // one dropped
  CHECK(menu.Select(3) == 3 && menu.Page() == 0);

  // Dropping what the last page showed.
  CHECK(menu.Select(5) == 1 && menu.Page() == 1);
  menu.Update(1, Make({{2, 1}}), false);
  CHECK(menu.Pages() == 1 && menu.Page() == 0 && menu.Select(0) == 0);
  menu.Turn(1);
  CHECK(menu.Page() == 0);
  menu.Update(1, Make({}), false);
  CHECK(menu.Pages() == 1 && menu.Select(0) == -1 && menu.Item(0) == 0 && !menu.SecondOfPair(0));
  // Another player (a new level) starts over.
  menu.Update(1, carried, false);
  CHECK(menu.Select(4) == 0 && menu.Page() == 1);
  menu.Update(2, carried, true);
  CHECK(menu.Page() == 0);
  // The menu keeps a page even when nothing was ever reported.
  CHECK(WeaponMenu{}.Page() == 0 && WeaponMenu{}.Pages() == 1 && WeaponMenu{}.Item(0) == 0);

  // Scrolling back undoes scrolling on, from anywhere in a list.
  for (uint32_t n = 0; n <= 13; ++n) {
    const auto next = [&](uint32_t from) { return n ? from % n + 1 : 0u; };
    for (uint32_t at = 1; at <= n; ++at) {
      const uint32_t before = PreviousWeapon(at, next);
      CHECK(n == 1 ? before == 0 : next(before) == at && before != at);
    }
    // From something not in the list (a gadget): the last weapon.
    if (n) CHECK(PreviousWeapon(99, [&](uint32_t from) { return from == 99 ? 1 : next(from); }) == n);
  }
  CHECK(PreviousWeapon(5, [](uint32_t) { return 0u; }) == 0 && PreviousWeapon(5, [](uint32_t) { return 5u; }) == 0);
  // Wheel notches: the bound direction goes on, the other back; otherwise bindings.
  for (const bool up : {false, true}) {
    CHECK(!WheelSwitch(up, true, true, false) && !WheelSwitch(up, false, false, true));
    CHECK(WheelSwitch(up, false, true, true) == (up ? -1 : 1));
    CHECK(WheelSwitch(up, true, false, true) == (up ? 1 : -1));
    CHECK(WheelSwitch(up, true, true, true) == (up ? -1 : 1));
  }
  {
    // Each press tells its scroll once; turning back drops what still waits.
    ButtonPulses p;
    p.Push(0x8000, kScrollStart); p.Push(0x8000, 1); p.Push(0x8000, 1); p.Push(0x2000);
    CHECK(p.Poll(0) == 0x8000 && p.TakeScroll() == kScrollStart && p.Poll(1) == 0x8000 && !p.TakeScroll());
    p.Push(0x8000, -1);
    CHECK(!p.Poll(80) && p.Poll(130) == 0x2000 && !p.TakeScroll());
    CHECK(!p.Poll(210) && p.Poll(260) == 0x8000 && p.TakeScroll() == -1);
    p.Clear();
    CHECK(!p.Poll(400) && !p.TakeScroll());
  }

  // Every weapon of every list: one page shows it, the highlighted button holds
  // it, and a page never needs a fifth slot.
  std::mt19937 random(20261129);
  unsigned weapons_checked = 0;
  for (int round = 0; round < 20000; ++round) {
    std::vector<std::pair<uint32_t, int>> list;
    std::vector<int> sizes(64, 0);
    const int count = int(random() % 14);
    for (int i = 0; i < count; ++i) {
      // Pairs share an id and a size; the second follows the first directly.
      if (i && random() % 4 == 0) { list.push_back(list.back()); continue; }
      const uint32_t id = uint32_t(i + 1);
      sizes[id] = 1 + int(random() % 3);
      list.push_back({id, sizes[id]});
    }
    WeaponMenu m;
    const MenuWeapons w = Make(list);
    m.Update(1, w, random() % 2);
    int slot = 0, total = 0;
    for (const auto& [id, s] : list) total += s;
    for (int i = 0; i < count; slot += list[size_t(i)].second, ++i) {
      if (random() % 3 == 0) m.Turn(random() % 2 ? 1 : -1);
      m.Update(1, w, random() % 2);
      const int highlight = m.Select(slot);
      // A page turned by hand only holds while the selection is the same weapon.
      if (i == 0 && highlight < 0) { CHECK(m.Select(-1) == -1); CHECK(m.Select(slot) >= 0); }
      const int at = m.Select(slot);
      CHECK(at >= 0 && at + list[size_t(i)].second <= 4);
      CHECK(Button(m, at, sizes) == list[size_t(i)].first);
      const bool second = i && list[size_t(i) - 1].first == list[size_t(i)].first;
      CHECK((m.SecondOfPair(at) != 0) == second);
      int used = 0;
      for (uint32_t k = 0; m.Item(k); ++k) used += sizes[m.Item(k)];
      CHECK(used <= 4 && used > 0);
      if (total <= 4) CHECK(m.Pages() == 1 && at == slot);
      ++weapons_checked;
    }
    CHECK(m.Select(total) == -1);
    // The whole list: only when the four slots do not hold it, no slot used twice.
    const ListLayout l = LayOutList(w);
    if (total <= 4) CHECK(!l.active && l.columns == 4 && l.scale == 1.f);
    CHECK(l.active || l.rows == 1);
    CHECK(float(l.rows) * l.scale <= 3.001f && l.rows <= 13);
    std::vector<int> taken(size_t(l.rows * l.columns), 0);
    int start = 0;
    for (int i = 0; i < count; ++i) {
      CHECK(IndexOfSlot(w, start) == i);
      start += w.sizes[i];
      CHECK(l.at[i].row < l.rows && l.at[i].column + w.sizes[i] <= l.columns);
      for (int k = 0; k < w.sizes[i]; ++k) CHECK(!taken[size_t(l.at[i].row * l.columns + l.at[i].column + k)]++);
    }
    CHECK(IndexOfSlot(w, start) == -1 && IndexOfSlot(w, -1) == -1);
  }
  std::printf("weapon menu tests passed (%u weapons of random lists)\n", weapons_checked);
}
