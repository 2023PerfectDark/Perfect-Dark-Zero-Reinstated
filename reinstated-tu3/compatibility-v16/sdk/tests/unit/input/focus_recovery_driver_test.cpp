#include <catch2/catch_test_macros.hpp>
#include <rex/cvar.h>
#include <rex/input/mnk/mnk_input_driver.h>
#include <rex/ui/ui_event.h>
#include <string>
#include <utility>
#include <vector>

using rex::X_RESULT;
using rex::input::DeviceId;
using rex::input::X_INPUT_STATE;
using rex::input::X_INPUT_KEYSTROKE;
using rex::input::mnk::MnkInputDriver;
using rex::ui::VirtualKey;

namespace {
struct DriverFixture {
  std::vector<std::pair<std::string, std::string>> previous;
  MnkInputDriver driver{nullptr, 0};
  DeviceId id{};
  void Set(const char* name, const char* value) {
    previous.emplace_back(name, rex::cvar::GetFlagByName(name));
    REQUIRE(rex::cvar::SetFlagByName(name, value));
  }
  DriverFixture() {
    Set("mnk_mode", "true"); Set("mnk_passthrough", "false");
    Set("mnk_mouse", "false"); Set("mnk_stick_ramp", "0");
    for (const char* name : {"keybind_a", "keybind_b", "keybind_x", "keybind_y",
        "keybind_left_shoulder", "keybind_right_shoulder", "keybind_left_trigger",
        "keybind_right_trigger", "keybind_lstick_press", "keybind_rstick_press",
        "keybind_back", "keybind_start", "keybind_guide", "keybind_dpad_up",
        "keybind_dpad_down", "keybind_dpad_left", "keybind_dpad_right",
        "keybind_lstick_up", "keybind_lstick_down", "keybind_lstick_left",
        "keybind_lstick_right", "keybind_rstick_up", "keybind_rstick_down",
        "keybind_rstick_left", "keybind_rstick_right"}) Set(name, "");
    Set("keybind_lstick_up", "W"); Set("keybind_lstick_down", "S");
    Set("keybind_a", "E"); Set("keybind_back", "Tab");
    Set("keybind_start", "Escape"); Set("keybind_x", "R");
    Set("keybind_left_trigger", "Q"); Set("keybind_right_trigger", "LMB");
    Set("keybind_right_shoulder", "Space");
    REQUIRE(driver.Setup() == 0);
    std::vector<rex::input::DeviceInfo> devices;
    driver.EnumerateDevices(devices);
    REQUIRE(devices.size() == 1);
    id = devices.front().id;
  }
  ~DriverFixture() {
    for (auto it = previous.rbegin(); it != previous.rend(); ++it)
      rex::cvar::SetFlagByName(it->first, it->second);
  }
  void Key(uint16_t key, bool down, bool repeat = false) {
    rex::ui::KeyEvent event(nullptr, VirtualKey(key), 1, repeat, false, false, false, false);
    if (down) driver.OnKeyDown(event); else driver.OnKeyUp(event);
  }
  X_INPUT_STATE State() {
    X_INPUT_STATE state{};
    REQUIRE(driver.GetDeviceState(id, &state) == X_ERROR_SUCCESS);
    return state;
  }
  void Lose() { rex::ui::UISetupEvent e(nullptr); driver.OnLostFocus(e); }
  void Regain(const bool (&physical)[256]) {
    rex::ui::UISetupEvent e(nullptr);
    driver.OnGotFocus(e);
    // The real UI gain handler obtains this snapshot from the native window.
    driver.SynchronizeFocusedKeyboard(physical);
  }
  void RequireNoKeystroke() {
    X_INPUT_KEYSTROKE event{};
    CHECK(driver.GetDeviceKeystroke(id, 0, &event) == X_ERROR_EMPTY);
  }
};
}

TEST_CASE("Driver resumes held movement after SDL reset without background input", "[input][focus]") {
  DriverFixture f;
  f.Key('W', true);
  CHECK(f.State().gamepad.thumb_ly > 0);
  f.Key('W', false); // SDL_ResetKeyboard sends this before FOCUS_LOST.
  f.Lose();
  CHECK(f.State().gamepad.thumb_ly == 0);
  bool physical[256]{}; physical['W'] = true;
  f.Regain(physical);
  CHECK(f.State().gamepad.thumb_ly > 0);
  f.Key('W', false);
  CHECK(f.State().gamepad.thumb_ly == 0);
}

TEST_CASE("Refocus does not activate packet-polled dialogs or keyboard actions", "[input][focus]") {
  DriverFixture f;
  bool physical[256]{};
  for (uint16_t key : std::initializer_list<uint16_t>{'W', 'E', 'R', 'Q', 9, 27, 32, 1, 2, 4, 5, 6, 14, 15}) physical[key] = true;
  f.Lose(); f.Regain(physical);
  auto state = f.State();
  CHECK(state.gamepad.thumb_ly > 0);
  CHECK(state.gamepad.buttons == 0);
  CHECK(state.gamepad.left_trigger == 0);
  CHECK(state.gamepad.right_trigger == 0);
  f.RequireNoKeystroke();
  f.Key(9, true, true); f.Key('E', true, true); // OS repeat cannot bypass suppression.
  CHECK(f.State().gamepad.buttons == 0);
  f.RequireNoKeystroke();
  f.Key('E', false); f.Key('E', true);
  CHECK(f.State().gamepad.buttons == rex::input::X_INPUT_GAMEPAD_A);
}

TEST_CASE("Released keys do not reappear and inactive overlays keep the pad neutral", "[input][focus]") {
  DriverFixture f;
  f.Key('W', true); (void)f.State(); f.Lose();
  bool physical[256]{}; f.Regain(physical);
  CHECK(f.State().gamepad.thumb_ly == 0);
  physical['W'] = true; f.Regain(physical);
  f.driver.set_is_active_callback([] { return false; });
  CHECK(f.State().gamepad.thumb_ly == 0);
  f.driver.set_is_active_callback([] { return true; });
  CHECK(f.State().gamepad.thumb_ly > 0);
}

TEST_CASE("Recovered generic modifiers release normally through SDL key events", "[input][focus]") {
  DriverFixture f;
  f.Set("keybind_lstick_up", "Shift+W");
  bool physical[256]{};
  physical['W'] = physical[uint16_t(VirtualKey::kShift)] = true;
  f.Lose(); f.Regain(physical);
  CHECK(f.State().gamepad.thumb_ly > 0);
  f.Key(uint16_t(VirtualKey::kShift), false);
  CHECK(f.State().gamepad.thumb_ly == 0);
  f.Key(uint16_t(VirtualKey::kShift), true);
  CHECK(f.State().gamepad.thumb_ly > 0);
}
