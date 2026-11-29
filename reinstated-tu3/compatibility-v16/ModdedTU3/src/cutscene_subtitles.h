#pragma once
#include <cstdint>
struct ImFontAtlas;
struct ImFont;
namespace pdz_subtitles { void Initialize(ImFontAtlas* atlas); ImFont* Font(); void Tick(uint8_t* base, bool active); void Draw(); }
