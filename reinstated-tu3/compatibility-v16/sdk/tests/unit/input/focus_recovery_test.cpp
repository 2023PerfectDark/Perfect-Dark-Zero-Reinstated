#include <catch2/catch_test_macros.hpp>

#include <rex/input/mnk/focus_recovery.h>

using rex::input::mnk::RestoreKeyboardLevels;

TEST_CASE("Held movement survives SDL synthetic releases before focus returns", "[input][focus]") {
  bool physical[256] = {}, down[256] = {}, tapped[256] = {};
  uint32_t order[256] = {}, sequence = 12;
  // W remains physically held, even though SDL_ResetKeyboard released it.
  physical['W'] = true;
  order['W'] = 11;
  RestoreKeyboardLevels(physical, down, tapped, order, sequence);
  CHECK(down['W']);
  CHECK_FALSE(tapped['W']);
  CHECK(order['W'] == 11);
  CHECK(sequence == 12);
}

TEST_CASE("Refocusing drops stale keys and never replays pointer or wheel presses", "[input][focus]") {
  bool physical[256] = {}, down[256] = {}, tapped[256] = {};
  uint32_t order[256] = {}, sequence = 0;
  down['S'] = tapped['S'] = true; // S was released in the other application.
  for (uint16_t key : {1, 2, 4, 5, 6, 0x0E, 0x0F}) {
    physical[key] = down[key] = tapped[key] = true;
  }
  physical['W'] = true;
  RestoreKeyboardLevels(physical, down, tapped, order, sequence);
  CHECK_FALSE(down['S']);
  CHECK_FALSE(tapped['S']);
  for (uint16_t key : {1, 2, 4, 5, 6, 0x0E, 0x0F}) {
    CHECK_FALSE(down[key]);
    CHECK_FALSE(tapped[key]);
  }
  CHECK(down['W']);
  CHECK_FALSE(tapped['W']);
}

TEST_CASE("Refocusing preserves the newest opposing movement key", "[input][focus]") {
  bool physical[256] = {}, down[256] = {}, tapped[256] = {};
  uint32_t order[256] = {}, sequence = 30;
  physical['W'] = physical['S'] = true;
  order['W'] = 29;
  order['S'] = 30;
  RestoreKeyboardLevels(physical, down, tapped, order, sequence);
  CHECK(down['W']);
  CHECK(down['S']);
  CHECK(order['S'] > order['W']);
  CHECK(sequence == 30);
  // Losing focus again clears every level, including held modifiers.
  physical['W'] = physical['S'] = false;
  RestoreKeyboardLevels(physical, down, tapped, order, sequence);
  for (bool pressed : down) CHECK_FALSE(pressed);
}

TEST_CASE("A modifier release after refocusing leaves no side-specific key stuck", "[input][focus]") {
  bool physical[256] = {}, down[256] = {}, tapped[256] = {};
  uint32_t order[256] = {}, sequence = 0;
  for (uint16_t key : {0x10, 0x11, 0x12, 0xA0, 0xA1, 0xA2, 0xA3, 0xA4, 0xA5}) {
    physical[key] = true;
  }
  RestoreKeyboardLevels(physical, down, tapped, order, sequence);
  CHECK(down[0x10]);
  CHECK(down[0x11]);
  CHECK(down[0x12]);
  // SDL emits only these generic modifier releases.
  down[0x10] = down[0x11] = down[0x12] = false;
  for (bool pressed : down) CHECK_FALSE(pressed);
}
