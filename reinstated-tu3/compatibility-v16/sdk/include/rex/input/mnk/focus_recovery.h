#pragma once

#include <cstdint>

#include <rex/ui/physical_keyboard.h>

namespace rex::input::mnk {

// Focus recovery is a level synchronization, never a fresh press. In
// particular SDL may already have cleared every key before FOCUS_LOST arrives.
inline void RestoreKeyboardLevels(const bool (&physical)[256], bool (&down)[256],
                                  bool (&tapped)[256], uint32_t (&order)[256],
                                  uint32_t& sequence) {
  for (uint16_t key = 0; key < 256; ++key) {
    down[key] = rex::ui::IsPhysicalKeyboardKey(key) && physical[key];
    tapped[key] = false;
    // Preserve which opposing movement key was pressed last across the loss.
    if (down[key] && !order[key]) {
      order[key] = ++sequence;
    }
  }
}

}  // namespace rex::input::mnk
