// Makes waiting and sleeping go by faster.
//
// While you wait, the menu counts up real time and lets one hour pass each time it reaches one second. The number it
// compares with is swapped for a smaller one, for this menu only. Every hour still passes one by one, exactly as before,
// so healing, shops, quests and everything else that depends on the time see no difference.
#pragma once
#include "find.h"

namespace fastwait {

constexpr Logger Log{ "FastWait" };

// Returns the address part of the instruction that compares with one second, or null.
uint8_t* FindGame(uint8_t* base) {
    uint8_t* code = FindCode(base,
        "F3 0F 10 05 ?? ?? ?? ?? F3 0F 58 46 30 F3 0F 11 46 30 "  // add the length of this frame to the count
        "0F 2F 05 ?? ?? ?? ?? 0F 82 ?? ?? ?? ?? "                 // less than a second: nothing yet
        "48 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 4C 89 7D E0");       // one hour passes
    if (!code) return nullptr;
    uint8_t* const second = Rip(code + 21);
    return InsideImage(base, second) && At<float>(second, 0) == 1.0f ? code + 21 : nullptr;
}

bool Install(uint8_t* place, int percent) {
    uint8_t* const pause = AllocNear(place, sizeof(float));
    if (!pause) return false;
    At<float>(pause, 0) = 100.0f / percent;
    const int32_t distance = static_cast<int32_t>(pause - (place + 4));
    DWORD old;
    if (!VirtualProtect(place, 4, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(place, &distance, 4);
    VirtualProtect(place, 4, old, &old);
    FlushInstructionCache(GetCurrentProcess(), place, 4);
    return true;
}

void Start(uint8_t* base) {
    const int percent = std::clamp(SettingInt(L"FastWait", L"Speed", 500), 100, 2000);
    uint8_t* place = FindGame(base);
    if (place && Install(place, percent)) Log("ACTIVE: waiting and sleeping go by at %d%% speed", percent);
    else Log("DISABLED: this game version is not recognised, or another mod changed the same code");
}

}  // namespace fastwait
