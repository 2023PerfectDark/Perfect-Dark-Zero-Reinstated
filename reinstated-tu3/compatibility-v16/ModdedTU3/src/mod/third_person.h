// Third-person camera mod.
#pragma once
#include <cstdint>

namespace third_person
{
  // Registers the toggle hotkey (bind_third_person, default V).
  void RegisterBinds();
  uint32_t PlayerCameraMode();
  // The Data Thief or binoculars were in use within the last moment (their
  // screens keep the native first-person view model).
  bool GadgetActive();
  constexpr uint32_t kModeCameraPosition=4,kModeEyePosition=188;
} // namespace third_person
