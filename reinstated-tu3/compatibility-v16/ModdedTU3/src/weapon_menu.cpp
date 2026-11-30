// The HUD's weapon menu has four slots. With more weapons than they hold (Ignore
// weapon size) every weapon gets a slot button of its own: the four the scene
// has, and more of the same native class created in it, in rows above them.
#include "weapon_menu.h"
#include "generated/default/pdzstocktu3_init.h"
#include "mousehook.h"
#include "weapon_menu_policy.h"
#include "wheel_bindings.h"
#include <rex/hook.h>
#include <rex/logging.h>
#include <array>
#include <bit>
#include <cmath>
#include <mutex>
#include <string>
#include <string_view>

namespace pdz_weapon_menu {
namespace {
using pdz_input::ListLayout;
using pdz_input::MenuWeapons;
constexpr uint32_t kButtonVtable = 0x820B2EC4, kButtonClass = 0x820B2E9C, kHandles = 0x82D36460;
constexpr uint32_t kIdProperty = 0x820A9608, kVisualProperty = 0x820ABBFC;
struct Button { uint32_t handle = 0, object = 0; };
struct State {
  uint32_t scene = 0;  // WeaponSelectScene's handle
  bool failed = false;
  std::array<Button, 13> buttons{};
  float x = 0, y = 0, width = 0, height = 0, pitch = 0;
  MenuWeapons weapons{};
  ListLayout layout{};
  bool active = false;
  int selected = -1, lit = -1;
};
// Creating or lighting a button can ask for its item from the same thread.
std::recursive_mutex mutex;
State state;

// Generation-checked, like the game's own lookup (sub_8277B718).
uint32_t Object(uint8_t* base, uint32_t handle) {
  const uint32_t index = handle & 0xFFFF;
  if (!handle || index >= REX_LOAD_U32(kHandles + 8)) return 0;
  const uint32_t entry = REX_LOAD_U32(kHandles) + index * 12;
  return (REX_LOAD_U16(entry + 2) & 1) && REX_LOAD_U16(entry) == handle >> 16 ? REX_LOAD_U32(entry + 4) : 0;
}
uint32_t Instance(uint8_t* base, uint32_t handle) {
  const uint32_t object = Object(base, handle);
  const uint32_t instance = object ? REX_LOAD_U32(object + 28) : 0;
  return instance && REX_LOAD_U32(instance) == kButtonVtable && REX_LOAD_U32(instance + 4) == handle ? instance : 0;
}
// The helpers work on a copy of the registers, in the stack gap Update opened.
uint32_t Element(PPCContext call, uint8_t* base, uint32_t handle) {
  call.r3.u64 = handle;
  call.r4.u64 = REX_LOAD_U32(0x82D363C4);
  sub_827897B0(call, base);
  return call.r3.u32;
}
uint32_t Whole(PPCContext call, uint8_t* base, uint32_t handle) {
  call.r3.u64 = handle;
  sub_8277BE58(call, base);
  return call.r3.u32;
}
float F(uint8_t* base, uint32_t at) { return std::bit_cast<float>(REX_LOAD_U32(at)); }
void WriteText(uint8_t* base, uint32_t at, std::u16string_view text) {
  for (const char16_t c : text) { REX_STORE_U16(at, uint16_t(c)); at += 2; }
  REX_STORE_U16(at, uint16_t(0));
}
void SetText(PPCContext call, uint8_t* base, uint32_t handle, uint32_t property, std::u16string_view text) {
  WriteText(base, call.r1.u32 + 256, text);
  call.r3.u64 = handle; call.r4.u64 = property; call.r5.u64 = call.r1.u32 + 256;
  sub_823B7160(call, base);
}
void SetVector(PPCContext call, uint8_t* base, uint32_t handle, float x, float y, bool scale) {
  const uint32_t v = call.r1.u32 + 96;
  REX_STORE_U32(v, std::bit_cast<uint32_t>(x));
  REX_STORE_U32(v + 4, std::bit_cast<uint32_t>(y));
  REX_STORE_U32(v + 8, std::bit_cast<uint32_t>(scale ? 1.f : 0.f));
  call.r3.u64 = handle; call.r4.u64 = v;
  if (scale) sub_8278A8D8(call, base); else sub_8278A7E8(call, base);
}
void Enable(PPCContext call, uint8_t* base, uint32_t handle, bool on) {
  call.r3.u64 = handle; call.r4.u64 = on;
  sub_823A63E8(call, base);
}

bool FindNative(const PPCContext& call, uint8_t* base) {
  const uint32_t out = call.r1.u32 + 80, text = call.r1.u32 + 128;
  for (unsigned i = 0; i < 4; ++i) {
    WriteText(base, text, std::u16string(u"WeaponSelect") + char16_t(u'1' + i));
    REX_STORE_U32(out, 0u);
    PPCContext c = call;
    c.r3.u64 = state.scene; c.r4.u64 = text; c.r5.u64 = out;
    sub_8278AB18(c, base);
    if (!REX_LOAD_U32(out)) return false;
    const uint32_t handle = Whole(call, base, REX_LOAD_U32(out));
    state.buttons[i] = {handle, Instance(base, handle)};
    const uint32_t e = Element(call, base, handle);
    if (!state.buttons[i].object || !e) return false;
    if (i == 0) {
      state.x = F(base, e + 44); state.y = F(base, e + 48);
      state.width = F(base, e + 12); state.height = F(base, e + 16);
    } else if (i == 1) {
      state.pitch = F(base, e + 44) - state.x;
    }
  }
  return std::isfinite(state.pitch) && state.pitch > 1.f && state.height > 1.f;
}

bool Create(const PPCContext& call, uint8_t* base, unsigned index) {
  const uint32_t out = call.r1.u32 + 80;
  PPCContext c = call;
  REX_STORE_U32(out, 0u);
  c.r3.u64 = kButtonClass; c.r4.u64 = out;
  sub_827865B8(c, base);
  const uint32_t created = REX_LOAD_U32(out);
  if (c.r3.s32 < 0 || !created) return false;
  const uint32_t handle = Whole(call, base, created), object = Instance(base, handle);
  const auto destroy = [&] {
    PPCContext d = call;
    d.r3.u64 = created;
    sub_82786628(d, base);
    return false;
  };
  if (!object) return destroy();
  SetText(call, base, handle, kIdProperty, std::u16string(u"WeaponList") + char16_t(u'1' + index % 9));
  SetText(call, base, handle, kVisualProperty, u"WeaponIcon");
  c = call;
  c.r3.u64 = handle; c.f1.f64 = state.width; c.f2.f64 = state.height;
  sub_8278E350(c, base);
  c = call;
  c.r3.u64 = state.scene; c.r4.u64 = created;
  sub_8278A3B8(c, base);
  if (c.r3.s32 < 0) return destroy();
  // What a scene sends its own children when it loads, then the button's init.
  c = call;
  c.r3.u64 = call.r1.u32 + 96; c.r4.u64 = 41;
  sub_827999E8(c, base);
  c = call;
  c.r3.u64 = handle; c.r4.u64 = call.r1.u32 + 96;
  sub_82786680(c, base);
  if (!REX_LOAD_U32(object + 12)) {  // no picture name yet: not set up
    c = call;
    c.r3.u64 = object; c.r4.u64 = 0; c.r5.u64 = 0;
    sub_823F5958(c, base);
  }
  // Never one of the game's own four slots, nor the pickup list.
  REX_STORE_U32(object + 28, 1000u);
  REX_STORE_U8(object + 32, uint8_t(0));
  state.buttons[index] = {handle, object};
  return true;
}

void Place(const PPCContext& call, uint8_t* base) {
  const ListLayout& l = state.layout;
  const float row = state.height + 6.f, s = state.active ? l.scale : 1.f, gap = state.pitch - state.width;
  const float middle = state.x + (state.pitch * 4.f - gap) * .5f;
  for (int i = 0; i < 13; ++i) {
    const Button& b = state.buttons[size_t(i)];
    if (!b.handle || Instance(base, b.handle) != b.object) continue;
    float x = state.x + float(i < 4 ? i : 0) * state.pitch, y = state.y;
    if (state.active && i < state.weapons.count) {
      const auto& at = l.at[size_t(i)];
      x = middle - (state.pitch * float(l.columns) - gap) * .5f * s + float(at.column) * state.pitch * s;
      y = state.y + state.height - state.height * s - float(l.rows - 1 - at.row) * row * s;
    }
    SetVector(call, base, b.handle, x, y, false);
    SetVector(call, base, b.handle, s, s, true);
  }
}
}  // namespace

bool Update(PPCContext& ctx, uint8_t* base, uint32_t player, int slot) {
  // Another player's HUD is the game's own.
  if (!pdz_input::LocalMenuPlayer(player)) return false;
  MenuWeapons weapons;
  const bool ours = pdz_input::LocalMenuWeapons(player, weapons);
  std::lock_guard lock(mutex);
  const uint32_t scene = REX_LOAD_U32(ctx.r3.u32 + 92);
  if (scene != state.scene || !Object(base, scene)) {
    state = {};
    if (!Object(base, scene)) return false;
    state.scene = scene;
  }
  const ListLayout layout = ours ? pdz_input::LayOutList(weapons) : ListLayout{};
  if (!layout.active && !state.active) return false;
  PPCContext call = ctx;
  call.r1.u32 -= 4096;
  if (layout.active && !state.failed) {
    if (!state.buttons[0].handle && !FindNative(call, base)) state.failed = true;
    for (int i = 0; i < weapons.count && !state.failed; ++i)
      if (!state.buttons[size_t(i)].handle && !Create(call, base, unsigned(i))) state.failed = true;
    if (state.failed) REXLOG_WARN("Weapon menu: the list could not be built; showing pages");
  }
  const bool active = layout.active && !state.failed;
  if (active != state.active || (active && !(weapons == state.weapons))) {
    if (state.lit >= 0) Enable(call, base, state.buttons[size_t(state.lit)].handle, true);
    state.lit = -1;
    state.active = active;
    state.weapons = weapons;
    state.layout = layout;
    Place(call, base);
    if (active)
      REXLOG_INFO("Weapon menu: whole list, {} weapons in {} rows of {} slots, scale {:.2f}", weapons.count,
                  layout.rows, layout.columns, layout.scale);
  }
  state.selected = active ? pdz_input::IndexOfSlot(weapons, slot) : -1;
  return active;
}

bool ButtonItem(uint8_t* base, uint32_t ui, uint32_t& item, bool& second) {
  std::lock_guard lock(mutex);
  for (size_t i = 0; i < state.buttons.size(); ++i) {
    const Button& b = state.buttons[i];
    if (!b.object || b.object != ui || REX_LOAD_U32(ui + 4) != b.handle) continue;
    if (!state.active && i < 4) return false;
    item = 0;
    second = false;
    if (state.active && int(i) < state.weapons.count) {
      item = state.weapons.ids[i];
      for (size_t k = 0; k < i; ++k) second |= state.weapons.ids[k] == item;
    }
    return true;
  }
  return false;
}

void Light(PPCContext& ctx, uint8_t* base, uint32_t scene) {
  uint32_t off = 0, on = 0;
  {
    std::lock_guard lock(mutex);
    if (!state.active || scene != state.scene) return;
    if (state.lit != state.selected && state.lit >= 0) off = state.buttons[size_t(state.lit)].handle;
    state.lit = state.selected;
    if (state.lit >= 0) on = state.buttons[size_t(state.lit)].handle;
  }
  PPCContext call = ctx;
  call.r1.u32 -= 4096;
  if (off) Enable(call, base, off, true);
  // Every frame, as the game does: a new picture starts unlit.
  if (on) Enable(call, base, on, false);
}
}  // namespace pdz_weapon_menu

// The menu scene's render handler, which lights the selected slot.
REX_EXTERN(__imp__sub_823A69B0);
REX_HOOK_RAW(sub_823A69B0) {
  const uint32_t scene = REX_LOAD_U32(ctx.r3.u32 + 4);
  // The game only records a newly lit slot (+12) when it has one to put out, so
  // after "none" every slot it lights would stay lit.
  if (const uint32_t owner = REX_LOAD_U32(ctx.r3.u32 + 8); owner && REX_LOAD_U32(ctx.r3.u32 + 12) > 3) {
    const uint32_t pad = REX_LOAD_U32(owner + 1680) & 0xFF;
    const uint32_t hud = pad < 4 ? REX_LOAD_U32(0x82E2F594 + pad * 4) : 0;
    if (hud && REX_LOAD_U32(hud + 96) < 4) REX_STORE_U32(ctx.r3.u32 + 12, REX_LOAD_U32(hud + 96));
  }
  __imp__sub_823A69B0(ctx, base);
  pdz_weapon_menu::Light(ctx, base, scene);
}
// Scrolling through the weapons with the wheel. The game's weapon handling
// ([player+5780], +76 player, +69 menu shown, +96 its timer, +40/+44 the weapons
// being switched to) only knows "next".
namespace {
thread_local int scrolling = 0;
}
// Takes the player's presses: r4 the switch button.
REX_EXTERN(__imp__sub_824F9A50);
REX_HOOK_RAW(sub_824F9A50) {
  const uint32_t handling = ctx.r3.u32;
  const int scroll = (ctx.r4.u32 & 0xFF) && pdz_input::LocalMenuPlayer(REX_LOAD_U32(handling + 76))
      ? pdz_input::TakeWheelScroll() : 0;
  scrolling = scroll;
  __imp__sub_824F9A50(ctx, base);
  scrolling = 0;
  if (scroll && REX_LOAD_U8(handling + 69)) pdz_input::WheelScrolled();
}
// The weapon after r4 (r5 1: weapons). Back: the last one before r4 comes round.
REX_EXTERN(__imp__sub_824F8A60);
REX_HOOK_RAW(sub_824F8A60) {
  if (scrolling != -1 || ctx.r5.u32 != 1 || ctx.r7.u32 || !ctx.r4.u32) {
    __imp__sub_824F8A60(ctx, base);
    return;
  }
  const PPCContext entry = ctx;
  const uint32_t current = entry.r4.u32;
  const uint32_t found = pdz_input::PreviousWeapon(current, [&](uint32_t from) {
    PPCContext call = entry;
    call.r4.u64 = from;
    __imp__sub_824F8A60(call, base);
    return call.r3.u32;
  });
  ctx.r3.u64 = found;
}
// Near a weapon on the ground the switch button picks it up; not while scrolling.
REX_EXTERN(__imp__sub_824F8D38);
REX_HOOK_RAW(sub_824F8D38) {
  if (scrolling != 1 && scrolling != -1) {
    __imp__sub_824F8D38(ctx, base);
    return;
  }
  const uint32_t handling = ctx.r3.u32;
  ctx.r4.u64 = 1;
  sub_824F9608(ctx, base);
  REX_STORE_U32(handling + 96, REX_LOAD_U32(0x820A77A8));
  REX_STORE_U8(handling + 69, uint8_t(1));
}
// Puts a gadget away. Closing the Locktopus tells the player to hold nothing,
// which drops the weapon being switched to; keep it.
REX_EXTERN(__imp__sub_8257BA68);
REX_HOOK_RAW(sub_8257BA68) {
  const uint32_t tool = ctx.r3.u32;
  const uint32_t player = REX_LOAD_U32(tool) == 0x820C7038 ? REX_LOAD_U32(tool + 92) : 0;
  const uint32_t handling = pdz_input::LocalMenuPlayer(player) ? REX_LOAD_U32(player + 5780) : 0;
  const uint32_t mini = handling ? REX_LOAD_U32(tool + 1316) : 0;
  const uint32_t right = handling ? REX_LOAD_U32(handling + 40) : 0, left = handling ? REX_LOAD_U32(handling + 44) : 0;
  __imp__sub_8257BA68(ctx, base);
  if (!mini || (!right && !left)) return;
  const bool dropped = !REX_LOAD_U32(handling + 40) && !REX_LOAD_U32(handling + 44);
  if (dropped) {
    REX_STORE_U32(handling + 40, right);
    REX_STORE_U32(handling + 44, left);
  }
  REXLOG_INFO("Locktopus put away for a weapon switch{}", dropped ? "; the weapon chosen is kept" : "");
}
// A slot button's item.
REX_EXTERN(__imp__sub_823F5B78);
REX_HOOK_RAW(sub_823F5B78) {
  uint32_t item = 0;
  bool second = false;
  if (pdz_weapon_menu::ButtonItem(base, ctx.r3.u32, item, second)) {
    ctx.r3.u64 = item;
    return;
  }
  __imp__sub_823F5B78(ctx, base);
}
