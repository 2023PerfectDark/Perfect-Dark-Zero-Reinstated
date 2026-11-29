// Third-person camera mod.
#pragma once
#include <cstdint>

namespace third_person
{
  // Registers the toggle hotkey (bind_third_person, default V).
  void RegisterBinds();
  uint32_t PlayerCameraMode();
  constexpr uint32_t kModeCameraPosition=4,kModeEyePosition=188;
} // namespace third_person
