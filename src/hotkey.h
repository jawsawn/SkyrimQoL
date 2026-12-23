// For features with a key of their own that works while you play: reading the setting, whether a key counts right now,
// and messages in the corner of the screen.
#pragma once
#include "find.h"

namespace hotkey {

inline void(__fastcall* g_notify)(const char* text, const char* sound, bool skipIfQueued) = nullptr;
inline bool(__fastcall* g_isInMenu)() = nullptr;
inline bool(__fastcall* g_canMove)() = nullptr;    // false in scenes that take the controls away
inline bool(__fastcall* g_canFight)() = nullptr;

inline bool GameInFront() {
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    return process == GetCurrentProcessId();
}

inline bool ShiftDown() { return (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0 && GameInFront(); }

// Returns null, or what could not be recognised.
inline const char* FindGame(uint8_t* base) {
    uint8_t* notify = FindCode(base, "40 53 48 83 EC 20 49 8B C9 49 8B D9 E8 ?? ?? ?? ?? 85 C0 74 12 48 8B 0B 41 B0 01 33 D2 48 83 C4 20 5B "
        "E9 ?? ?? ?? ?? 48 83 C4 20 5B C3");
    if (!notify) return "on-screen messages";
    uint8_t* menu = FindCode(base, "80 3D ?? ?? ?? ?? 00 75 0C 80 3D ?? ?? ?? ?? 00 75 03 32 C0 C3 B0 01 C3");
    uint8_t* move = FindCode(base, "48 8B 05 ?? ?? ?? ?? 8B 88 20 01 00 00 81 E1 01 04 00 00 81 F9 01 04 00 00 0F 94 C0 C3");
    uint8_t* fight = FindCode(base, "48 8B 05 ?? ?? ?? ?? 8B 80 20 01 00 00 C1 E8 06 24 01 C3");
    if (!menu || !move || !fight || Rip(move + 3) != Rip(fight + 3)) return "the menu check";
    g_notify = reinterpret_cast<decltype(g_notify)>(Rip(notify + 0x23));
    g_isInMenu = reinterpret_cast<decltype(g_isInMenu)>(menu);
    g_canMove = reinterpret_cast<decltype(g_canMove)>(move);
    g_canFight = reinterpret_cast<decltype(g_canFight)>(fight);
    return nullptr;
}

inline int Read(const wchar_t* section, wchar_t standard, const Logger& log) {
    wchar_t path[MAX_PATH], key[16] = { standard };
    if (SiblingPath(L"SkyrimQoL.ini", path)) GetPrivateProfileStringW(section, L"Key", key, key, 16, path);
    const wchar_t c = towupper(key[0]);
    if (c && key[1] == 0 && ((c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9'))) return c;
    log("Key must be one letter or digit, using %c", static_cast<char>(standard));
    return standard;
}

}  // namespace hotkey
