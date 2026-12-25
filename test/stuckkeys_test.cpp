// Runs the game's own keyboard code from the real SkyrimSE.exe, before and after the change. First with a pretended
// keyboard, where every press and every loss of the keyboard is known, then with the real DirectInput of Windows and two
// small windows. There it only presses left Ctrl and Caps Lock, only while one of its windows is in front, and leaves Caps
// Lock as it was. The addresses are for game version 1.7.104.0; the DLL itself does not use them.
#define DIRECTINPUT_VERSION 0x800
#include "image.h"
#include "../src/stuckkeys.h"
#include "../src/volumekeys.h"
#include <dinput.h>
#include <string>

static uint8_t g_kb[0x400];
static std::string g_events;
static int Nothing() { return 0; }

// The game's own code for the Run key and Caps Lock, with the player's controls it belongs to.
static struct Handler { void** table; uint64_t unused; bool held, letGo; uint8_t rest[14]; } g_run, g_toggle;
static uint8_t g_controls[0x200];
static bool g_playing = false;
static void Handle(int key, bool before, bool now) {
    if (!g_playing || (key != 0x2A && key != 0x3A)) return;
    Handler& h = key == 0x2A ? g_run : g_toggle;
    uint8_t event[0x30]{};
    At<float>(event, 0x28) = now ? 1.0f : 0.0f;
    At<float>(event, 0x2C) = before ? 0.5f : 0.0f;
    if (&h == &g_run) reinterpret_cast<void(*)(void*, void*)>(h.table[7])(&h, event);
    reinterpret_cast<void(*)(void*, void*, void*)>(h.table[6])(&h, event, g_controls + 0x24);
}
static bool Runs() { return g_controls[0x49] != 0; }
static void Tell(void*, uint32_t key, float, bool before, bool now) {  // the game tells those who listen
    if (!before && !now) return;
    Handle(key, before, now);
    char t[40];
    snprintf(t, sizeof(t), "%02X:%s ", key, !now ? "up" : before ? "held" : "down");
    g_events += t;
}
static void** g_table;
static std::string Read() {  // one frame of the game
    g_events.clear();
    reinterpret_cast<void(*)(void*, float)>(g_table[2])(g_kb, 0.01f);
    return g_events;
}
static uint8_t& Table(int key) { return g_kb[0x268 + key]; }

// ---------------------------------------------------------------- a pretended keyboard
static bool g_have, g_canHave, g_real[256], g_windows[256];
static std::vector<DIDEVICEOBJECTDATA> g_waiting;
static ULONGLONG g_time = 1000000;
static bool g_caps;
static long __stdcall Acquire(void*) { if (g_have) return 1; if (!g_canHave) return DIERR_OTHERAPPHASPRIO; g_have = true; g_waiting.clear(); return 0; }
static long __stdcall GetState(void*, DWORD, uint8_t* s) { if (!g_have) return DIERR_NOTACQUIRED; for (int i = 0; i < 256; ++i) s[i] = g_real[i] ? 0x80 : 0; return 0; }
static long __stdcall GetData(void*, DWORD, DIDEVICEOBJECTDATA* d, DWORD* n, DWORD) {
    if (!g_have) return *n = 0, DIERR_NOTACQUIRED;
    *n = std::min<DWORD>(*n, static_cast<DWORD>(g_waiting.size()));
    std::copy_n(g_waiting.begin(), *n, d);
    g_waiting.erase(g_waiting.begin(), g_waiting.begin() + *n);
    return 0;
}
static long __stdcall Poll(void*) { return 0; }
static void Key(int key, bool down, bool heard = true) {
    g_real[key] = g_windows[key] = down;
    if (g_have && heard) { DIDEVICEOBJECTDATA d{}; d.dwOfs = key; d.dwData = down ? 0x80 : 0; g_waiting.push_back(d); }
}
static SHORT WINAPI IsDown(int name) {
    for (int k = 0; k < 256; ++k)
        if (g_windows[k] && static_cast<int>(MapVirtualKeyA((k & 0x7F) | (k & 0x80 ? 0xE000 : 0), MAPVK_VSC_TO_VK_EX)) == name) return static_cast<SHORT>(0x8000);
    return 0;
}
static SHORT WINAPI KeyState(int) { return g_caps; }
static ULONGLONG WINAPI Clock() { return g_time; }
static void* g_functions[32];
static struct { void** table = g_functions; } g_device;
static void Fresh() {
    memset(g_kb, 0, sizeof(g_kb));
    At<void*>(g_kb, 0) = g_table;
    At<void*>(g_kb, 0x70) = &g_device;
    g_have = g_canHave = true;
    g_waiting.clear();
    memset(g_real, 0, sizeof(g_real));
    memset(g_windows, 0, sizeof(g_windows));
    memset(stuckkeys::g_keys, 0, sizeof(stuckkeys::g_keys));
    stuckkeys::g_away = false;
}
static std::string News(const std::string& events) {  // besides "held"
    std::string all;
    for (size_t i = 0, end; i < events.size(); i = end) {
        end = events.find(' ', i) + 1;
        if (events.compare(i + 3, 4, "held") != 0) all += events.substr(i, end - i);
    }
    return all;
}
static std::string Wait(int ms) {
    std::string all;
    for (int t = 0; t < ms; t += 10) { g_time += 10; all += News(Read()); }
    return all;
}
static void Is(const std::string& got, const std::string& want, const char* what) {
    Check(got == want, what);
    if (got != want) printf("        got  \"%s\"\n        want \"%s\"\n", got.c_str(), want.c_str());
}
constexpr int kTab = 0x0F, kAlt = 0x38, kW = 0x11, kShift = 0x2A, kPad8 = 0x48;
static void AltTabAway() { Key(kAlt, true); Key(kTab, true); Read(); g_have = g_canHave = false; Key(kTab, false); Key(kAlt, false); }
static std::string TapTab() { Key(kTab, true); std::string e = News(Read()); Key(kTab, false); return e + News(Read()); }

// ---------------------------------------------------------------- real windows
static HWND g_game, g_other;
static bool g_disturbed = false;
static LRESULT CALLBACK Window(HWND w, UINT m, WPARAM a, LPARAM b) { return m == WM_SYSCOMMAND ? 0 : DefWindowProcA(w, m, a, b); }
static void Pump(int ms) {
    MSG m;
    for (const ULONGLONG t = GetTickCount64(); GetTickCount64() - t < static_cast<ULONGLONG>(ms); Sleep(5))
        while (PeekMessageA(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); }
}
static void Press(HWND in, WORD name, WORD scan, bool down) {
    if (GetForegroundWindow() != in) { g_disturbed = true; return; }
    INPUT i{};
    i.type = INPUT_KEYBOARD;
    i.ki.wVk = name;
    i.ki.wScan = scan;
    i.ki.dwFlags = down ? 0 : KEYEVENTF_KEYUP;
    SendInput(1, &i, sizeof(i));
    Pump(40);
}
static void Tap(HWND in, WORD name, WORD scan) { Press(in, name, scan, true); Press(in, name, scan, false); }
static void Front(HWND w) { SetForegroundWindow(w); Pump(80); if (GetForegroundWindow() != w) g_disturbed = true; }
static bool Caps() { return GetKeyState(VK_CAPITAL) & 1; }
static std::string ReadFor(int ms) { std::string all; for (int t = 0; t < ms; t += 15) { Pump(10); all += News(Read()); } return all; }

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: stuckkeys_test <SkyrimSE.exe>"), 2;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    void* holder[2] = {};
    At<void*>(g_base, 0x32309D0) = holder;
    At<void*>(g_base, 0x17C8970) = reinterpret_cast<void*>(&GetActiveWindow);
    At<void*>(g_base, 0x17C8908) = reinterpret_cast<void*>(&GetKeyState);
    At<void*>(g_base, 0x17C8A28) = reinterpret_cast<void*>(&memset);
    At<void*>(g_base, 0x17C88F8) = reinterpret_cast<void*>(&MapVirtualKeyA);
    At<void*>(g_base, 0x17C8900) = reinterpret_cast<void*>(&ToAscii);
    Stub(0xD6F410, &Tell);
    Stub(0xCFB3F0, &Nothing);
    Stub(0x15A97F8, &memset);
    for (void*& f : g_functions) f = reinterpret_cast<void*>(&Poll);
    g_functions[7] = reinterpret_cast<void*>(&Acquire);
    g_functions[9] = reinterpret_cast<void*>(&GetState);
    g_functions[10] = reinterpret_cast<void*>(&GetData);

    puts("Finding the game code");
    void** table = stuckkeys::FindGame(g_base);
    Check(table == reinterpret_cast<void**>(g_base + 0x1A2CE50) && reinterpret_cast<uint8_t*>(stuckkeys::g_tell) == g_base + 0xD6F410, "found, at the expected address");
    if (!table) return 1;
    g_table = table;

    puts("The original game");
    Fresh();
    Is(TapTab(), "0F:down 0F:up ", "Tab is heard");
    AltTabAway();
    Read();
    Check(Table(kAlt) == 0x80 && Table(kTab) == 0x80, "after Alt+Tab it thinks both are still held");
    g_canHave = true;
    Is(Wait(500) + TapTab(), "", "back again, Tab does nothing");
    Key(kAlt, true); Key(kAlt, false);
    Is(Wait(20) + TapTab(), "38:up 0F:down 0F:up ", "until you press Alt");

    puts("With the change");
    Check(stuckkeys::Install(table), "installed");
    stuckkeys::g_isDown = &IsDown;
    stuckkeys::g_keyState = &KeyState;
    stuckkeys::g_clock = &Clock;
    Fresh();
    Is(TapTab(), "0F:down 0F:up ", "Tab is heard as before");
    AltTabAway();
    Is(News(Read()), "0F:up 38:up ", "after Alt+Tab both are let go");
    Is(Wait(500), "", "once");
    g_canHave = true;
    Read();
    Is(TapTab(), "0F:down 0F:up ", "back again, Tab works at once");
    Fresh();
    AltTabAway();
    reinterpret_cast<void(*)(void*)>(g_table[8])(g_kb);
    Check(Table(kAlt) == 0 && Table(kTab) == 0, "the game clears its table itself");
    Is(News(Read()), "0F:up 38:up ", "everyone still hears that they were let go");
    Is(Wait(500), "", "once");

    puts("An overlay that takes the keys, but not the window");
    Fresh();
    Key(kAlt, true);
    Read();
    Key(kAlt, false, false);
    Is(Wait(90), "", "not at once, the news may be on its way");
    Is(Wait(60), "38:up ", "but soon Alt is let go");
    Is(TapTab(), "0F:down 0F:up ", "and Tab works");
    Fresh();
    Key(kAlt, true);
    Wait(50);
    g_windows[kAlt] = false;
    Is(Wait(200), "", "if only Windows knows about it, it takes a little longer");
    Is(Wait(150), "38:up ", "then Alt is let go too");

    puts("Nothing else changes");
    Fresh();
    Key(kW, true);
    Is(Wait(5000), "11:down ", "a key you hold stays held");
    Check(Table(kW) == 0x80, "in the table too");
    Key(kW, false);
    Is(Wait(500), "11:up ", "let go: heard once");
    Fresh();
    Key(kW, true);
    g_windows[kW] = false;
    Is(Wait(5000), "11:down ", "a key Windows never knew about is left alone");
    Fresh();
    Key(kShift, true); Key(kPad8, true);
    Wait(50);
    g_windows[kShift] = false;
    Is(Wait(2000), "", "Shift with the number pad stays held");
    Fresh();
    Key(kW, true);
    Read();
    g_real[kW] = g_windows[kW] = false;
    Is(Wait(50), "", "a slow frame:");
    { DIDEVICEOBJECTDATA d{}; d.dwOfs = kW; g_waiting.push_back(d); }
    Is(Wait(500), "11:up ", "the late news counts once");

    puts("Caps Lock after switching");
    Fresh();
    Read();
    g_have = g_canHave = false;
    Read();
    g_caps = true;
    g_canHave = true;
    HWND front = GetForegroundWindow();
    Read();
    Check(front == nullptr || !g_kb[0x368] || GetWindowThreadProcessId(front, nullptr) == GetCurrentThreadId(), "only asked for in front");

    puts("Walking and running");
    static uint8_t names[0x100];
    static void* handlers[] = { &g_run };
    Stub(0xEB11E0, &Nothing);
    Stub(0xEB1100, &Nothing);
    At<void*>(g_base, 0x32048D0) = names;
    At<void*>(g_base, 0x31A5698) = g_controls;
    g_run.table = reinterpret_cast<void**>(g_base + 0x1935458);
    g_toggle.table = reinterpret_cast<void**>(g_base + 0x1935418);
    At<void*>(g_controls, 0x70) = handlers;
    At<int>(g_controls, 0x80) = 1;
    At<void*>(g_controls, 0x1A0) = &g_run;
    At<void*>(g_controls, 0x1A8) = &g_toggle;
    const auto leave = [&] { reinterpret_cast<void(*)(void*)>(g_table[8])(g_kb); Real<void(void*)>(0x7AE8B0)(g_controls); g_have = g_canHave = false; };
    const auto comeBack = [&] { g_canHave = true; reinterpret_cast<void(*)(void*)>(g_table[8])(g_kb); Real<void(void*)>(0x7AE910)(g_controls); };
    const auto play = [&] { Fresh(); g_controls[0x49] = 1; g_run.held = g_run.letGo = false; stuckkeys::g_settle = 0; g_playing = true; };
    const auto tap = [&](int key) { Key(key, true); Read(); Key(key, false); Read(); };
    constexpr int kCaps = 0x3A;

    play();
    Key(kShift, true); Wait(50);
    Check(!Runs(), "Shift: walks");
    leave(); Key(kShift, false); comeBack();
    Check(Runs(), "the game itself lets go of Shift when you come back");
    Read();
    Check(!Runs(), "without this part, hearing it twice left you walking");
    Check(stuckkeys::FindRunning(g_base) && stuckkeys::g_controls == &At<uint8_t*>(g_base, 0x31A5698) &&
          reinterpret_cast<const uint8_t*>(stuckkeys::g_runByDefault) == g_base + 0x20B83E8, "found, at the expected addresses");
    Wait(50);
    Check(Runs(), "with it, you run again");

    play();
    Key(kAlt, true); Read();
    leave(); Key(kAlt, false); comeBack(); Wait(50);
    Check(Runs(), "Alt+Tab while running: still running");
    tap(kCaps);
    Check(!Runs(), "Caps Lock: walks");
    Wait(5000);
    Check(!Runs(), "and stays that way while you play");
    leave(); comeBack(); Wait(50);
    Check(Runs(), "after switching windows: runs");
    tap(kCaps); tap(kCaps);
    Check(Runs(), "Caps Lock works as before");
    leave(); comeBack();
    Read(); Key(kShift, true); Wait(50);
    Check(!Runs(), "Shift pressed right after coming back: walks");
    Key(kShift, false); Wait(50);
    Check(Runs(), "let go: runs");
    g_base[0x20B83E8] = 0;
    leave(); comeBack(); Wait(50);
    Check(!Runs(), "bAlwaysRunByDefault=0: walks");
    g_base[0x20B83E8] = 1;
    At<void*>(g_base, 0x31A5698) = nullptr;
    leave(); comeBack(); Wait(50);
    Check(true, "nothing happens before a game is loaded");
    g_playing = false;

    puts("With the real keyboard");
    stuckkeys::g_isDown = &GetAsyncKeyState;
    stuckkeys::g_keyState = &GetKeyState;
    stuckkeys::g_clock = &GetTickCount64;
    Fresh();
    WNDCLASSA c{};
    c.lpfnWndProc = Window;
    c.hInstance = GetModuleHandleW(nullptr);
    c.lpszClassName = "stuckkeys test";
    RegisterClassA(&c);
    g_other = CreateWindowA(c.lpszClassName, "other", WS_POPUP, 210, 0, 200, 60, nullptr, nullptr, c.hInstance, nullptr);
    g_game = CreateWindowA(c.lpszClassName, "game", WS_POPUP, 0, 0, 200, 60, nullptr, nullptr, c.hInstance, nullptr);
    ShowWindow(g_other, SW_SHOW);
    ShowWindow(g_game, SW_SHOW);
    Front(g_game);
    const bool capsBefore = Caps();
    const int failuresBefore = g_failures;
    IDirectInput8A* input = nullptr;
    DirectInput8Create(c.hInstance, DIRECTINPUT_VERSION, IID_IDirectInput8A, reinterpret_cast<void**>(&input), nullptr);
    holder[1] = input;
    uint8_t* flags = volumekeys::FindGame(g_base);
    Check(flags && volumekeys::Install(flags, g_game), "VolumeKeys installed as well");
    reinterpret_cast<void(*)(void*)>(g_table[1])(g_kb);
    ReadFor(100);
    Press(g_game, VK_LCONTROL, 0x1D, true);
    ReadFor(100);
    int held = 0;
    for (int k = 0; k < 256; ++k) if (Table(k)) held = k;
    Check(held != 0, "a key is down");
    Check(ReadFor(700).find("up") == std::string::npos && Table(held), "and stays down while it is held");
    Tap(g_game, VK_CAPITAL, 0x3A);
    ReadFor(60);
    Check(Caps() != capsBefore, "Caps Lock pressed in the game switches it in Windows");
    Front(g_other);
    Check(ReadFor(60).find("up") != std::string::npos && !Table(held), "another window in front: let go");
    Press(g_other, VK_LCONTROL, 0x1D, false);
    Pump(250);
    Check(Caps() == capsBefore, "and Caps Lock is as it was before the game");
    Tap(g_other, VK_CAPITAL, 0x3A);
    Front(g_game);
    ReadFor(60);
    Check(Caps() != capsBefore && (g_kb[0x368] != 0) == Caps(), "switched there on purpose: the game knows");
    Front(g_other);
    Pump(250);
    Check(Caps() != capsBefore, "and it stays that way");
    Tap(g_other, VK_CAPITAL, 0x3A);
    Check(Caps() == capsBefore, "put back");
    Check(!stuckkeys::FindGame(g_base), "a second copy refuses");
    if (auto* device = At<IDirectInputDevice8A*>(g_kb, 0x70)) { device->Unacquire(); device->Release(); }
    DestroyWindow(g_game);
    DestroyWindow(g_other);
    if (g_disturbed && failuresBefore == 0) return puts("INCONCLUSIVE: another window came to the front during the test, run it again"), 4;
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
