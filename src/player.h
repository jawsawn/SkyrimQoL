// What the features need to know about the player: where the game keeps things, and a call every frame.
#pragma once
#include "find.h"

namespace player {

// Offsets into the player and other characters.
constexpr size_t kFormFlags = 0x10, kAngleZ = 0x50, kPosition = 0x54, kCell = 0x60, kActorState = 0xC0, kWeaponBits = 0xCC, kRace = 0x1F8;
constexpr size_t kRaceFlags = 0x108, kCellFlags = 0x40, kPlayerFlags = 0xBEC;
constexpr uint32_t kSwimming = 0x400;  // movement flag in kActorState + 8
constexpr uint8_t kUpdateCrosshair = 2;  // in kPlayerFlags: write the text under the crosshair again

inline bool IsSwimming(void* actor) { return (At<uint32_t>(actor, kActorState + 8) & kSwimming) != 0; }
// 0 put away, 1 wants to draw, 2 drawing, 3 drawn, 4 wants to put away, 5 putting away
inline uint32_t WeaponState(void* actor) { return At<uint32_t>(actor, kWeaponBits) >> 5 & 7; }

using Callback = void(__fastcall*)(void* player);
inline void(__fastcall* g_update)(void* player, float seconds) = nullptr;
inline Callback g_callbacks[12] = {};
inline int g_count = 0;

inline void __fastcall HookUpdate(void* self, float seconds) {
    g_update(self, seconds);
    for (int i = 0; i < g_count; ++i) g_callbacks[i](self);
}

inline void** FunctionTable(uint8_t* base) { return FindFunctionTable(base, ".?AVPlayerCharacter@@"); }

// True if the table entry is the game's function, or already belongs to another mod (which then keeps working).
inline bool SlotIs(uint8_t* base, void** table, size_t index, const uint8_t* function) {
    const auto* now = static_cast<uint8_t*>(table[index]);
    return now == function || !InsideImage(base, now);
}

// The function behind drawing and sheathing: (character, true to draw).
constexpr size_t kDrawWeapon = 0xA6;
inline const uint8_t* FindDrawWeapon(uint8_t* base) {
    return FindCode(base, "40 57 48 81 EC A0 00 00 00 48 C7 44 24 30 FE FF FF FF 48 89 9C 24 B0 00 00 00 0F B6 FA 48 8B D9 "
        "84 D2 74 1D E8 ?? ?? ?? ?? 84 C0 0F 85 98 01 00 00 48 8B CB E8 ?? ?? ?? ?? 84 C0 0F 85 88 01 00 00 8B 8B CC 00 00 00 "
        "8B C1 40 84 FF 0F 84 AD 00 00 00 24 E0 3C 40 0F 84 6D 01 00 00 81 E1 E0 00 00 00 80 F9 60 0F 84 5E 01 00 00 B9 43 00 00 00");
}

// Calls back after each update of the player: once per frame, on the main thread, not while paused.
inline bool OnUpdate(uint8_t* base, Callback callback) {
    constexpr size_t kUpdate = 0xAD;
    if (g_count == static_cast<int>(std::size(g_callbacks))) return false;
    if (!g_update) {
        const uint8_t* function = FindCode(base, "48 8B C4 55 56 57 41 54 41 55 41 56 41 57 48 8D A8 98 FE FF FF 48 81 EC 30 02 00 00 "
            "48 C7 45 48 FE FF FF FF 48 89 58 10 0F 29 70 B8 0F 29 78 A8 44 0F 29 40 98 44 0F 29 48 88 44 0F 29 90 78 FF FF FF "
            "44 0F 29 98 68 FF FF FF 44 0F 29 A0 58 FF FF FF 44 0F 28 E1 48 8B F1 8B 15");
        void** table = FunctionTable(base);
        if (!function || !table || !SlotIs(base, table, kUpdate, function)) return false;
        g_update = reinterpret_cast<decltype(g_update)>(table[kUpdate]);
        if (!SwapSlot(&table[kUpdate], reinterpret_cast<void*>(&HookUpdate))) { g_update = nullptr; return false; }
    }
    g_callbacks[g_count++] = callback;
    return true;
}

}  // namespace player
