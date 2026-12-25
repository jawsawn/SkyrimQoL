// Keeps the conditions of long-lasting effects working after many hours of play.
//
// Perks, standing stones, worn enchantments and sun damage ask their conditions again once a second. The game notices the
// second by adding the time since the last frame to the effect's age. The age is a 32-bit number that gets coarser as it
// grows: after 73 hours at 120 FPS (146 at 60) a frame is too short to change it. It then stands still, and the
// conditions are never asked again. Old effects get their own count of the last second here instead.
#pragma once
#include <cmath>
#include "find.h"

namespace effecttimer {

constexpr Logger Log{ "EffectTimerFix" };

constexpr size_t kAge = 0x70, kReplaced = 0x79;  // in an effect; bytes of code that make the decision
constexpr float kOld = 16384.0f;  // seconds, 4.5 hours: up to here the age is precise enough and nothing changes

struct Timer {
    const void* effect;
    float seconds;
};
Timer g_timers[4096];  // two effects that share a place only make each other ask more often
const float* g_perSecond = nullptr;  // how often to ask, 1 in the original game

bool __fastcall HookIsDue(void* effect, float seconds) {
    const float age = At<float>(effect, kAge), rate = *g_perSecond;
    if (age < kOld) return floorf(age * rate) != floorf((age + seconds) * rate);  // as the game does it
    const auto key = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(effect) >> 4);
    Timer& timer = g_timers[key * 2654435761u >> 20];
    if (timer.effect == effect && (timer.seconds += seconds) * rate < 1) return false;
    timer = { effect, 0 };
    return true;
}

// Returns the code that decides whether to ask now, or null.
uint8_t* FindGame(uint8_t* base) {
    uint8_t* code = FindCode(base,
        "84 DB 75 79 F3 0F 10 4F 70 0F 28 D1 F3 0F 10 1D ?? ?? ?? ?? F3 0F 59 D3 F3 0F 2C CA 81 F9 00 00 00 80 74 1E "
        "66 0F 6E C1 0F 5B C0 0F 2E C2 74 12 0F 14 D2 0F 50 C2 83 E0 01 2B C8 66 0F 6E D1 0F 5B D2 "
        "F3 0F 58 CE F3 0F 59 CB F3 0F 2C C9 81 F9 00 00 00 80 74 1E 66 0F 6E C1 0F 5B C0 0F 2E C1 74 12 "
        "0F 14 C9 0F 50 C1 83 E0 01 2B C8 66 0F 6E C9 0F 5B C9 0F 2E D1 0F 84 C6 00 00 00 "
        "8B 47 34 89 44 24 70 33 F6 48 89 B4 24 88 00 00 00");
    if (!code) return nullptr;
    const uint8_t* rate = Rip(code + 16);
    if (!InsideImage(base, rate)) return nullptr;
    g_perSecond = reinterpret_cast<const float*>(rate);
    return code + 4;
}

bool Install(uint8_t* code) {
    uint8_t bytes[kReplaced];
    memset(bytes, 0xCC, sizeof(bytes));
    const uint8_t call[] = { 0x0F, 0x28, 0xCE, 0x48, 0x8B, 0xCF, 0x48, 0xB8 };  // seconds, effect, mov rax, HookIsDue
    const uint8_t test[] = { 0xFF, 0xD0, 0x84, 0xC0, 0x0F, 0x84 };              // call rax, test al, je "not now"
    bool(__fastcall* const hook)(void*, float) = &HookIsDue;
    memcpy(bytes, call, 8);
    memcpy(bytes + 8, &hook, 8);
    memcpy(bytes + 16, test, 6);
    const int32_t notNow = static_cast<int32_t>(kReplaced) + 0xC6 - 26;
    memcpy(bytes + 22, &notNow, 4);
    bytes[26] = 0xEB;  // jmp to where the conditions are asked
    bytes[27] = kReplaced - 28;
    return WriteCode(code, bytes, sizeof(bytes));
}

void Start(uint8_t* base) {
    uint8_t* code = FindGame(base);
    if (code && Install(code)) Log("ACTIVE: long-lasting effects keep asking their conditions, however long you play");
    else Log("DISABLED: this game version is not recognised, or another mod changed the same code");
}

}  // namespace effecttimer
