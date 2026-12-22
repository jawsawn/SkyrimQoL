// Which horse is yours: the last one you rode, as remembered by the game (and by your save).
// The game only remembers a horse that is yours or has no owner, and never a dragon.
#pragma once
#include "player.h"

namespace horse {

constexpr size_t kBase = 0x40, kFormId = 0x14, kLifeState = 0xC8, kCombat = 0x160, kFlags = 0x204;
constexpr uint32_t kEssential = 1 << 18, kSummoned = 1 << 16;  // in kFlags
enum LifeState : uint32_t { kAlive = 0, kDying = 1, kDead = 2, kRaised = 4, kRecycled = 5, kDown = 7 };

inline void*(__fastcall* g_last)() = nullptr;
inline void** g_player = nullptr;

inline void* Last() { return *g_player ? g_last() : nullptr; }  // null if there is none, or it is not loaded
inline uint32_t Life(void* actor) { return At<uint32_t>(actor, kLifeState) >> 21 & 15; }

inline bool Find(uint8_t* base) {  // the game's "last ridden horse" script function
    if (g_last) return true;
    uint8_t* last = FindCode(base, "48 83 EC 38 48 C7 44 24 28 FE FF FF FF 48 8B 0D ?? ?? ?? ?? 48 8B 01 48 8D 54 24 58 FF 90 A0 08 00 00 "
        "48 C7 44 24 20 00 00 00 00 48 8D 54 24 20 48 8B C8 E8 ?? ?? ?? ?? 90");
    if (!last) return false;
    g_player = reinterpret_cast<void**>(Rip(last + 0x10));
    g_last = reinterpret_cast<decltype(g_last)>(last);
    return true;
}

}  // namespace horse
