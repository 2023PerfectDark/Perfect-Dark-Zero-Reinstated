#pragma once
// Test stand-in for the rexglue settings registry: only the lookup that
// src/slider_reset.h uses. tests/slider_reset_test.cpp defines its entries.
#include <string>
#include <string_view>

namespace rex::cvar {
struct FlagEntry {
  std::string name;
  std::string default_value;
};
const FlagEntry* GetFlagInfo(std::string_view name);
}  // namespace rex::cvar
