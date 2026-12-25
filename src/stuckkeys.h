// Keys do not stay "pressed" after you switch to another window or open an overlay.
//
// The game keeps a table of the keys that are down, and changes it when it hears that a key was pressed or let go. It
// hears nothing while another window has the keyboard, so a key you let go there can stay down in the table until you
// press it again. Alt is the worst one: while the game thinks it is held, it ignores Tab. When the game itself notices
// that you switched, it clears the table, but tells nobody that the keys were let go.
//
// So before the game reads the keyboard, every key in the table is compared with the real keyboard. Those that are not
// down any more are let go the way the game does it. Keys the game forgot by itself are reported as let go too.
//
// Walking and running is one switch that Caps Lock flips, and that the Run key (Shift) flips when it goes down and again
// when it comes up. One message too many or too few, and you walk until you press Caps Lock again. So after you switched
// windows it is set to what the game starts with (bAlwaysRunByDefault), which is running.
#pragma once
#include "find.h"

namespace stuckkeys {

constexpr Logger Log{ "StuckKeyFix" };

constexpr size_t kDevice = 0x70, kNow = 0x268, kCapsLock = 0x368;  // of the game's keyboard
constexpr size_t kRead = 2, kClear = 8, kGetState = 0x48 / 8;      // functions of the keyboard, and of DirectInput's
constexpr int kKeys = 256;
constexpr long kNotAcquired = static_cast<long>(0x8007000C), kInputLost = static_cast<long>(0x8007001E);
constexpr uint8_t kLeftShift = 0x2A, kRightShift = 0x36, kNumpadFirst = 0x47, kNumpadLast = 0x53;
constexpr uint32_t kPatience = 100, kMorePatience = 250;  // milliseconds, the news may still be on its way

void(__fastcall* g_read)(void* keyboard, float time) = nullptr;
void(__fastcall* g_clear)(void* keyboard) = nullptr;
void(__fastcall* g_tell)(void* keyboard, uint32_t key, float time, bool before, bool now) = nullptr;  // everyone who listens
SHORT(WINAPI* g_isDown)(int key) = &GetAsyncKeyState;
SHORT(WINAPI* g_keyState)(int key) = &GetKeyState;
ULONGLONG(WINAPI* g_clock)() = &GetTickCount64;

struct Key { bool forgotten, seen; ULONGLONG upSince; } g_keys[kKeys] = {};  // seen: Windows agreed that it was down
bool g_away = false;

constexpr size_t kRunning = 0x49, kHandlers = 0x168, kHandlersEnd = 0x1D8, kHeld = 0x10;  // of the player's controls
uint8_t** g_controls = nullptr;
const bool* g_runByDefault = nullptr;
void** g_runKey = nullptr;  // the function table of what handles the Run key
int g_settle = 0;           // frames until everyone has heard about the keys

void Note(int key, const char* why) {
    static int logged = 0;
    if (logged >= 100) return;
    ++logged;
    char name[64] = "";
    GetKeyNameTextA((key & 0x7F) << 16 | (key & 0x80) << 17, name, sizeof(name));
    Log("Let go of %s (key %d): %s", name, key, why);
}

void LetGo(void* keyboard, int key, const char* why) {
    At<uint8_t>(keyboard, kNow + key) = 0;
    g_keys[key] = {};
    g_tell(keyboard, key, 0.0f, true, false);
    Note(key, why);
}

void SetRunning() {
    uint8_t* controls = g_controls ? *g_controls : nullptr;
    if (!controls) return;
    bool held = false;
    for (size_t at = kHandlers; at < kHandlersEnd; at += sizeof(void*))
        if (void* handler = At<void*>(controls, at)) if (At<void**>(handler, 0) == g_runKey) held = At<bool>(handler, kHeld);
    const bool running = *g_runByDefault != held;
    if (At<bool>(controls, kRunning) == running) return;
    At<bool>(controls, kRunning) = running;
    static int logged = 0;
    if (++logged <= 50) Log("Back to %s after you switched windows", running ? "running" : "walking");
}

bool WindowsSaysUp(const uint8_t* now, int key) {  // only if it said "down" before, so an unknown key is left alone
    if (key == kLeftShift || key == kRightShift)   // Windows itself lets go of Shift while a number pad key is down
        for (int k = kNumpadFirst; k <= kNumpadLast; ++k) if (now[k]) return false;
    const UINT name = MapVirtualKeyA((key & 0x7F) | (key & 0x80 ? 0xE000 : 0), MAPVK_VSC_TO_VK_EX);
    const bool down = name && (g_isDown(static_cast<int>(name)) & 0x8000);
    if (down) g_keys[key].seen = true;
    return !down && g_keys[key].seen;
}

// False if the game does not have the keyboard at the moment.
bool GetState(void* keyboard, uint8_t (&state)[kKeys], bool& known) {
    void* device = At<void*>(keyboard, kDevice);
    if (!device) return known = false, true;
    const long result = reinterpret_cast<long(__stdcall*)(void*, DWORD, void*)>(At<void**>(device, 0)[kGetState])(device, kKeys, state);
    known = result >= 0;
    return result != kNotAcquired && result != kInputLost;
}

void Check(void* keyboard, bool have, bool known, const uint8_t* state) {
    const uint8_t* now = &At<uint8_t>(keyboard, kNow);
    for (int key = 0; key < kKeys; ++key) {
        Key& k = g_keys[key];
        if (k.forgotten) {
            k = {};
            if (!now[key]) {
                g_tell(keyboard, key, 0.0f, true, false);
                Note(key, "you switched windows");
                continue;
            }
        }
        if (!now[key]) { k = {}; continue; }
        if (!have) { LetGo(keyboard, key, "the game lost the keyboard"); continue; }
        const bool up = known && !(state[key] & 0x80), alsoUp = !up && WindowsSaysUp(now, key);
        if (!up && !alsoUp) { k.upSince = 0; continue; }
        const ULONGLONG time = g_clock();
        if (!k.upSince) k.upSince = time;
        else if (time - k.upSince >= (up ? kPatience : kMorePatience)) LetGo(keyboard, key, "it is not pressed any more");
    }
}

void __fastcall HookRead(void* keyboard, float time) {
    uint8_t state[kKeys] = {};
    bool known = false;
    const bool have = GetState(keyboard, state, known);
    Check(keyboard, have, known, state);
    if (!have) g_away = true, g_settle = 3;
    else if (g_settle && --g_settle == 0) SetRunning();
    g_read(keyboard, time);  // also takes the keyboard back, if it can
    if (g_away && GetState(keyboard, state, known)) {
        g_away = false;  // Caps Lock may have been pressed in the other window
        if (GetWindowThreadProcessId(GetForegroundWindow(), nullptr) == GetCurrentThreadId())
            At<bool>(keyboard, kCapsLock) = (g_keyState(VK_CAPITAL) & 1) != 0;
    }
}

void __fastcall HookClear(void* keyboard) {
    for (int key = 0; key < kKeys; ++key) if (At<uint8_t>(keyboard, kNow + key)) g_keys[key].forgotten = true;
    g_settle = 3;  // the game only does this when you switch windows
    g_clear(keyboard);
}

bool FindRunning(uint8_t* base) {  // where the player's controls are made
    uint8_t* end = FindCode(base, "0F B6 05 ?? ?? ?? ?? 88 46 49 48 8B C6");
    void** runKey = FindFunctionTable(base, ".?AURunHandler@@");
    if (!end || !runKey || !Pattern("48 89 05 ?? ?? ?? ?? EB 07").Matches(end - 0x214)) return false;
    g_runByDefault = reinterpret_cast<const bool*>(Rip(end + 3));
    g_runKey = runKey;
    g_controls = reinterpret_cast<uint8_t**>(Rip(end - 0x214 + 3));
    return true;
}

void** FindGame(uint8_t* base) {
    void** table = FindFunctionTable(base, ".?AVBSWin32KeyboardDevice@@");
    if (!table) return nullptr;
    uint8_t *read = static_cast<uint8_t*>(table[kRead]), *clear = static_cast<uint8_t*>(table[kClear]);
    if (!InsideImage(base, read) || !InsideImage(base, clear) ||
        !Pattern("48 8B C4 53 55 57 48 83 EC 60 0F 29 70 B8 48 8D A9 68 02 00 00").Matches(read) ||
        !Pattern("40 38 BB 68 03 00 00 0F 94 C0 88 83 68 03 00 00").Matches(read + 0x249) ||
        !Pattern("41 B1 01 C6 44 24 20 01 0F 28 D6 8B D7 48 8B CB E8").Matches(read + 0x32F) ||
        !Pattern("48 81 C1 68 01 00 00 33 D2 41 B8 00 02 00 00 E9").Matches(clear)) return nullptr;
    g_read = reinterpret_cast<decltype(g_read)>(read);
    g_clear = reinterpret_cast<decltype(g_clear)>(clear);
    g_tell = reinterpret_cast<decltype(g_tell)>(Rip(read + 0x340));
    return InsideImage(base, reinterpret_cast<uint8_t*>(g_tell)) ? table : nullptr;
}

bool Install(void** table) {
    return SwapSlot(&table[kClear], reinterpret_cast<void*>(&HookClear)) && SwapSlot(&table[kRead], reinterpret_cast<void*>(&HookRead));
}

void Start(uint8_t* base) {
    void** table = FindGame(base);
    if (!table) Log("DISABLED: this game version is not recognised, or another mod changed the same code");
    else if (!Install(table)) Log("DISABLED: could not change the game's code");
    else Log("ACTIVE: keys do not get stuck when you switch windows%s",
             FindRunning(base) ? "" : " (walking may, that part of the game was not recognised)");
}

}  // namespace stuckkeys
