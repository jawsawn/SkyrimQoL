// Saves the waiting time of every power you have used, not only of the last one.
//
// The game goes through the list of used powers when it saves, but writes the first one each time. The step to the next
// one is in one register, what gets written is read from another. Two bytes make both the same.
#pragma once
#include "find.h"

namespace powercooldowns {

constexpr Logger Log{ "PowerCooldowns" };

// Returns the loop that writes the list, or null.
uint8_t* FindGame(uint8_t* base) {
    uint8_t* code = FindCode(base,
        "4D 8B B6 88 01 00 00 49 8B F6 4D 85 F6 74 46 48 89 6C 24 58 0F 1F 40 00 0F 1F 84 00 00 00 00 00 "
        "49 8B 16 45 33 C0 48 8B CF E8 ?? ?? ?? ?? 41 B9 04 00 00 00 89 5C 24 20 45 8B C1 "
        "49 8D 56 08 48 8B CF E8 ?? ?? ?? ?? 48 8B 76 10 48 85 F6 75 D0");
    return code ? code + 32 : nullptr;
}

bool Install(uint8_t* loop) {  // both read from r14, the first power; now from rsi, the current one
    const uint8_t current = 0x48;
    return WriteCode(loop, &current, 1) && WriteCode(loop + 27, &current, 1);
}

void Start(uint8_t* base) {
    uint8_t* loop = FindGame(base);
    if (loop && Install(loop)) Log("ACTIVE: the waiting time of every used power is saved");
    else Log("DISABLED: this game version is not recognised, or another mod changed the same code");
}

}  // namespace powercooldowns
