#pragma once

#include <cstdint>

namespace rex::ui {

class Window;

// Virtual keys reserved for pointer buttons and the emulated wheel are not
// keyboard levels. Never restore them when returning from another window.
constexpr bool IsPhysicalKeyboardKey(uint16_t key) {
  return key > 0 && key < 256 && key != 1 && key != 2 &&
         key != 4 && key != 5 && key != 6 && key != 0x0E && key != 0x0F &&
         // TranslateSDLScancode uses generic Shift/Ctrl/Alt, so side-specific
         // levels would never receive their matching release event.
         !(key >= 0xA0 && key <= 0xA5);
}

// UI thread only. Returns false and clears keys unless this window currently
// owns native keyboard focus. Unlike SDL's cached key state, the Windows query
// survives SDL's synthetic key releases during a momentary focus handoff.
// This only reads levels: callers must not turn the snapshot into key-down
// events, taps, menu commands, or mouse clicks.
bool QueryFocusedPhysicalKeyboard(const Window& window, bool (&keys)[256]);

}  // namespace rex::ui
