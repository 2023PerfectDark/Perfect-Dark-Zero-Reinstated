// Double-click reset for settings sliders (src/slider_reset.h), driven through
// the real ImGui 1.92.5 slider with simulated mouse input: a single click still
// moves the slider, a double-click restores the setting's default and keeps it
// while the button is still held, and the slider works normally afterwards.
#define IMGUI_DEFINE_MATH_OPERATORS
#include <imgui.h>
#include <imgui_internal.h>
#include "../src/slider_reset.h"
#include <cassert>
#include <cstdio>
#include <functional>

namespace rex::cvar {
const FlagEntry* GetFlagInfo(std::string_view name) {
  static const FlagEntry entries[] = {
      {"pdz_fov", "58.000000"}, {"pdz_ads_pressure", "128"}, {"pdz_tp_fov", "0.000000"},
      {"not_a_number", "abc"}};
  for (const auto& entry : entries)
    if (entry.name == name) return &entry;
  return nullptr;
}
}  // namespace rex::cvar

// The flag value slider_reset.h uses without including imgui_internal.h.
static_assert(pdz_slider::kReadOnly == ImGuiSliderFlags_ReadOnly);

namespace {
struct Slider {
  ImVec2 min{}, max{};
  float width = 0.f;
};

void Frame(const std::function<void()>& body) {
  ImGuiIO& io = ImGui::GetIO();
  io.DeltaTime = 1.f / 60.f;
  ImGui::NewFrame();
  ImGui::SetNextWindowPos({0, 0});
  ImGui::SetNextWindowSize({700, 300});
  ImGui::Begin("settings", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
  body();
  ImGui::End();
  ImGui::Render();
}

// One mouse event per frame, so ImGui sees every press and release.
struct Mouse {
  std::function<void()> draw;
  Slider* slider;
  ImVec2 At(float t) const {
    return {slider->min.x + t * slider->width, 0.5f * (slider->min.y + slider->max.y)};
  }
  void Move(float t) { ImGui::GetIO().AddMousePosEvent(At(t).x, At(t).y); Frame(draw); }
  void Press() { ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, true); Frame(draw); }
  void Release() { ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, false); Frame(draw); }
  void Wait(int frames) { for (int i = 0; i < frames; ++i) Frame(draw); }
  void Click(float t) { Move(t); Press(); Release(); Wait(30); }
  // Press, release, press: the second press is the double-click.
  void DoubleClickAndHold(float t) { Move(t); Press(); Release(); Press(); }
};

template <class Draw>
Mouse Setup(Slider& slider, Draw draw) {
  Mouse mouse{[&slider, draw] {
                slider.width = ImGui::CalcItemWidth();
                draw();
                slider.min = ImGui::GetItemRectMin();
                slider.max = ImGui::GetItemRectMax();
              },
              &slider};
  ImGui::GetIO().AddMousePosEvent(-100.f, -100.f);
  mouse.Wait(3);
  return mouse;
}
}  // namespace

int main() {
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.DisplaySize = {800, 600};
  io.IniFilename = nullptr;
  io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
  io.Fonts->AddFontDefault();

  // Registry defaults.
  assert(pdz_slider::Default("pdz_fov") == 58.0);
  assert(pdz_slider::Default("pdz_ads_pressure") == 128.0);
  assert(!pdz_slider::Default("not_a_number") && !pdz_slider::Default("missing") &&
         !pdz_slider::Default(nullptr));

  {  // A registered float setting.
    Slider slider;
    float value = 102.f;
    auto mouse = Setup(slider, [&] { pdz_slider::Float("FOV scale", "pdz_fov", value, 40.f, 120.f, "%.0f"); });
    mouse.Click(0.1f);
    assert(value < 55.f);  // a single click still moves the slider
    mouse.DoubleClickAndHold(0.9f);
    assert(value == 58.f);
    for (float t : {0.8f, 0.5f, 0.2f}) {  // held after the double-click: stays at the default
      mouse.Move(t);
      assert(value == 58.f);
    }
    mouse.Release();
    mouse.Wait(30);
    assert(value == 58.f);
    mouse.Click(0.9f);
    assert(value > 100.f);  // and it is an ordinary slider again
    std::printf("float slider: click moved it, double-click reset it to 58 and held it\n");
  }
  {  // A registered int setting.
    Slider slider;
    int value = 200;
    auto mouse = Setup(slider, [&] { pdz_slider::Int("Aim trigger pressure", "pdz_ads_pressure", value, 32, 255); });
    mouse.DoubleClickAndHold(0.95f);
    mouse.Move(0.1f);
    mouse.Release();
    assert(value == 128);
  }
  {  // The third-person FOV default (0) lies left of its rail (39-120).
    Slider slider;
    float value = 90.f;
    auto mouse = Setup(slider, [&] { pdz_slider::Float("Third-person FOV", "pdz_tp_fov", value, 39.f, 120.f, "%.0f"); });
    mouse.DoubleClickAndHold(0.7f);
    mouse.Release();
    assert(value == 0.f);
  }
  {  // A value with its own default (keybind editor text size).
    Slider slider;
    float value = 3.f;
    auto mouse = Setup(slider, [&] { pdz_slider::Fixed("Text size", value, 1.2f, 3.5f, "%.2fx", 2.1f); });
    mouse.DoubleClickAndHold(0.1f);
    mouse.Release();
    assert(value == 2.1f);
  }
  {  // Unknown setting: no reset, the slider behaves as before.
    Slider slider;
    float value = 10.f;
    auto mouse = Setup(slider, [&] { pdz_slider::Float("Unknown", "missing", value, 0.f, 100.f, "%.0f"); });
    mouse.DoubleClickAndHold(0.5f);
    mouse.Release();
    assert(value > 40.f && value < 60.f);
  }
  ImGui::DestroyContext();
  std::puts("PASS: double-click resets settings sliders to their defaults");
}
