#pragma once
// Double-click a settings slider to put it back to its default value: the F4
// overlay sliders (input_settings.h), the keybind editor's text size, and the
// PD-style option rows (pd_menu_classic.h Number, also used by
// pd_menu_overlay.h). Tested with ImGui 1.92.5 in tests/slider_reset_test.cpp.
#include <rex/cvar.h>
#include <imgui.h>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <string>

namespace pdz_slider {
// ImGuiSliderFlags_ReadOnly from imgui_internal.h (1.92.5). That header cannot
// follow imgui.h here, so the value is pinned by the test instead.
constexpr ImGuiSliderFlags kReadOnly = 1 << 21;

// Compiled-in default of a registered numeric setting, as the settings
// registry holds it ("58.000000", "128", ...). nullopt if unknown or not a number.
inline std::optional<double> Default(const char* setting) {
  if (!setting) return std::nullopt;
  const auto* info = rex::cvar::GetFlagInfo(setting);
  if (!info) return std::nullopt;
  const std::string text = info->default_value;  // the registry pointer is short-lived
  char* end = nullptr;
  const double value = std::strtod(text.c_str(), &end);
  if (end == text.c_str() || !std::isfinite(value)) return std::nullopt;
  return value;
}

// The second click of a double-click also grabs an ImGui slider, and a grabbed
// slider takes the mouse position every frame until the button is released.
// The slider just reset is therefore drawn read-only until then, so it keeps
// its default value.
inline ImGuiID& Held() {
  static ImGuiID id = 0;
  return id;
}
inline ImGuiSliderFlags Flags(const char* label) {
  ImGuiID& held = Held();
  if (held && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) held = 0;
  return held && held == ImGui::GetID(label) ? kReadOnly : ImGuiSliderFlags_None;
}
// Call right after drawing the slider.
inline bool DoubleClicked() {
  return ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
}
inline void Hold() { Held() = ImGui::GetItemID(); }

// ImGui sliders for a registered setting. They return true when the value
// changed, including a double-click reset.
inline bool Float(const char* label, const char* setting, float& value, float lo, float hi,
                  const char* format = "%.3f") {
  bool changed = ImGui::SliderFloat(label, &value, lo, hi, format, Flags(label));
  if (DoubleClicked())
    if (const auto reset = Default(setting)) {
      value = float(*reset);
      changed = true;
      Hold();
    }
  return changed;
}
inline bool Int(const char* label, const char* setting, int& value, int lo, int hi) {
  bool changed = ImGui::SliderInt(label, &value, lo, hi, "%d", Flags(label));
  if (DoubleClicked())
    if (const auto reset = Default(setting)) {
      value = int(std::lround(*reset));
      changed = true;
      Hold();
    }
  return changed;
}
// Slider for a value that is not a registered setting, with its own default.
inline bool Fixed(const char* label, float& value, float lo, float hi, const char* format,
                  float default_value) {
  bool changed = ImGui::SliderFloat(label, &value, lo, hi, format, Flags(label));
  if (DoubleClicked()) {
    value = default_value;
    changed = true;
    Hold();
  }
  return changed;
}

constexpr const char* kHint = "Double-click a slider to reset it to its default.";
}  // namespace pdz_slider
