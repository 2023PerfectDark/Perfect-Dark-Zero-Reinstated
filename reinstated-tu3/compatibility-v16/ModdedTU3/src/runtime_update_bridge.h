#pragma once
#include <array>
#include <filesystem>
#include <span>
#include <string>

namespace pdz_update_bridge {
struct File { const wchar_t* name; const char* sha256; };
const std::array<File,7>& Files();
// Called before loading any GPU plugin. Older updater scripts can install the
// verified compatibility copies under mod_assets but cannot install new root
// DLL names. This completes that one-time migration without changing settings.
bool Apply(const std::filesystem::path& root,std::span<const File> files,std::string& error);
bool Ensure(const std::filesystem::path& root,std::string& error);
}
