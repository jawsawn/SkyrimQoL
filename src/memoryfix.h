// Frees textures properly, so that graphics memory does not fill up while you travel.
//
// When the last user of a texture is gone, game versions 1.7.99 and 1.7.104 release each of its parts twice instead of
// once. For a texture the graphics card is still using, that breaks Direct3D's own count of who needs it, and the
// texture stays in memory until the game is closed. The second round of releases is skipped here.
#pragma once
#include "find.h"

namespace memoryfix {

constexpr Logger Log{ "MemoryFix" };

constexpr uint8_t kSkip[] = { 0xEB, 0x2B };  // jump over the second round

// Returns where the second round starts, or null.
uint8_t* FindGame(uint8_t* base) {
    uint8_t* code = FindCode(base,
        "B8 FF FF FF FF F0 0F C1 42 20 83 F8 01 75 6C "           // the last user?
        "48 8B 4A 10 48 85 C9 74 06 48 8B 01 FF 50 10 "           // release the three parts
        "48 8B 0B 48 85 C9 74 06 48 8B 01 FF 50 10 "
        "48 8B 4B 08 48 85 C9 74 07 48 8B 01 FF 50 10 90 "
        "48 8B 0B 48 85 C9 74 06 48 8B 01 FF 50 10 "              // and once more
        "48 8B 4B 08 48 85 C9 74 06 48 8B 01 FF 50 10 "
        "48 8B 4B 10 48 85 C9 74 07 48 8B 01 FF 50 10 90 "
        "BA 28 00 00 00 48 8B CB 48 83 C4 30 5B E9");
    return code ? code + 60 : nullptr;
}

bool Install(uint8_t* place) { return WriteCode(place, kSkip, sizeof(kSkip)); }

void Start(uint8_t* base) {
    uint8_t* place = FindGame(base);
    if (place && Install(place)) Log("ACTIVE: textures are freed when they are no longer used");
    else Log("DISABLED: this game version does not have the bug or is not recognised, or another mod already changed this code");
}

}  // namespace memoryfix
