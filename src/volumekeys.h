// Lets the volume and media keys of the keyboard work while the game is in front.
//
// The game asks Windows for the keyboard for itself alone, and then Windows does not see the volume keys either.
// So the game is made to ask for a shared keyboard instead. It still reads the keyboard the same way, and the
// Windows key stays switched off, as the game wants it.
//
// The game's window would now also be sent every other key, which it is not used to: Alt with a letter or Space
// (sprinting and jumping) would make Windows beep or look for a menu. Those messages are dropped, so the window
// gets no keys, as before. Windows handles the volume keys itself and does not need the window for that.

#pragma once
#include "find.h"

namespace volumekeys {

constexpr Logger Log{ "VolumeKeys" };

// How to share the keyboard (DirectInput): 1 alone, 2 shared, 4 only while in front, 10h no Windows key.
constexpr uint8_t kAlone = 0x15, kShared = 0x16;

WNDPROC g_window = nullptr;

LRESULT CALLBACK HookWindow(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message >= WM_KEYFIRST && message <= WM_KEYLAST) {
        const bool media = message <= WM_KEYUP && wParam >= VK_VOLUME_MUTE && wParam <= VK_MEDIA_PLAY_PAUSE;
        return media ? DefWindowProcA(window, message, wParam, lParam) : 0;
    }
    return CallWindowProcA(g_window, window, message, wParam, lParam);
}

uint8_t* FindGame(uint8_t* base) {  // where the keyboard is set up: mov r8d, 15h / mov rdx, window / call SetCooperativeLevel
    uint8_t* at = FindCode(base, "48 8B 1B FF 15 ?? ?? ?? ?? 48 8B 4F 70 41 B8 15 00 00 00 48 8B D0 FF 53 68 48 8B 4F 70");
    return at ? at + 15 : nullptr;
}

bool Install(uint8_t* flags, HWND window) {
    if (*flags != kAlone || !IsWindow(window)) return false;
    g_window = reinterpret_cast<WNDPROC>(GetWindowLongPtrA(window, GWLP_WNDPROC));
    if (!g_window || !SetWindowLongPtrA(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&HookWindow))) return false;
    DWORD old;
    if (!VirtualProtect(flags, 1, PAGE_EXECUTE_READWRITE, &old)) return false;
    *flags = kShared;
    VirtualProtect(flags, 1, old, &old);
    FlushInstructionCache(GetCurrentProcess(), flags, 1);
    return true;
}

void Start(uint8_t* base, HWND window) {
    uint8_t* flags = FindGame(base);
    if (!flags) Log("DISABLED: this game version is not recognised, or another mod changed the same code");
    else if (!Install(flags, window)) Log("DISABLED: could not change the game's code");
    else Log("ACTIVE: volume and media keys work while the game is in front");
}

}  // namespace volumekeys
