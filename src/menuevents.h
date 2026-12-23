// The one place where the game hands a mouse or keyboard event to a menu, shared by the features that need it.
#pragma once
#include "find.h"

namespace menuevents {

constexpr size_t kMovieEvent = 0x168;  // place in the menu player's function table
constexpr uint32_t kMouseDown = 2, kMouseUp = 3;

using Handler = void(*)(void* movie, uint32_t* event);
inline Handler g_before = nullptr, g_after = nullptr;
inline uint8_t* g_installed = nullptr;

inline uint32_t Send(void* movie, uint32_t* event) {
    return At<uint32_t(__fastcall*)(void*, uint32_t*)>(At<void*>(movie, 0), kMovieEvent)(movie, event);
}

inline uint32_t __fastcall HookEvent(void* movie, uint32_t* event) {
    if (event && g_before) g_before(movie, event);
    const uint32_t result = Send(movie, event);
    if (event && g_after) g_after(movie, event);
    return result;
}

// The "call [rax+168h]" that hands an event to the menu player, or null.
inline uint8_t* FindGame(uint8_t* base) {
    if (g_installed && InsideImage(base, g_installed)) return g_installed;
    uint8_t* menuEvent = FindCode(base,
        "48 83 EC 28 44 8B 42 08 41 83 F8 06 75 26 48 8B 49 10 48 85 C9 74 1D 48 8B 52 10 48 85 D2 74 14 48 8B 01 48 8B "
        "52 10 FF 90 68 01 00 00 33 C0 48 83 C4 28 C3");
    return menuEvent ? menuEvent + 0x27 : nullptr;
}

inline bool Install(uint8_t* place) {
    if (place == g_installed) return true;
    CallHook event{ place, reinterpret_cast<void*>(&HookEvent) };
    if (!event.Prepare()) return false;
    uint8_t code[6] = { 0xE8, 0, 0, 0, 0, 0x90 };  // a direct call is one byte shorter, so one "do nothing" follows it
    memcpy(code + 1, &event.rel, 4);
    if (!WriteCode(place, code, sizeof(code))) return false;
    g_installed = place;
    return true;
}

}  // namespace menuevents
