// Goes straight to the main menu, without the logos at the start.
//
// The game has a setting for the name of that video, and skips it if the name is empty. That is all this does, in memory.
#pragma once
#include "find.h"

namespace skiplogos {

constexpr Logger Log{ "SkipLogos" };

struct Setting { void* table; const char* text; const char* name; };

Setting* FindGame(uint8_t* base) {
    uint8_t* code = FindCode(base, "48 8B 05 ?? ?? ?? ?? 48 85 C0 74 09 80 38 00 74 04 B0 01 EB 02 32 C0 88 05 ?? ?? ?? ??");
    if (!code) return nullptr;
    uint8_t* const text = Rip(code + 3);
    if (!InsideImage(base, text)) return nullptr;
    auto* setting = reinterpret_cast<Setting*>(text - offsetof(Setting, text));
    const auto* name = reinterpret_cast<const uint8_t*>(setting->name);
    return InsideImage(base, name) && strcmp(setting->name, "sIntroSequence:General") == 0 ? setting : nullptr;
}

void Start(uint8_t* base) {
    Setting* video = FindGame(base);
    if (!video) return Log("DISABLED: this game version is not recognised, or another mod changed the same code");
    video->text = "";
    Log("ACTIVE: the logos at the start are skipped");
}

}  // namespace skiplogos
