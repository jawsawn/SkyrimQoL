// Runs the game's own keyboard and mouse setup from the real SkyrimSE.exe on a real window, with the real
// DirectInput of Windows, before and after the change. The only key it presses is F24, which does nothing, and
// only while its own window is in front. With "volume" as a second argument it also presses the volume down key
// for real, checks the volume of this computer, and sets it back.
// The addresses are for game version 1.7.104.0; the DLL itself does not use them.
#define DIRECTINPUT_VERSION 0x800
#include "image.h"
#include "../src/volumekeys.h"
using namespace volumekeys;
#include <dinput.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <string>
#pragma comment(lib, "dinput8.lib")
#pragma comment(lib, "dxguid.lib")
#pragma comment(lib, "ole32.lib")

static std::string g_got;  // what reaches the game's window
static int g_focusLost;
static LRESULT CALLBACK GameWindow(HWND w, UINT m, WPARAM a, LPARAM b) {  // like the game's: most goes to Windows
    if (m >= WM_KEYFIRST && m <= WM_KEYLAST) g_got += std::to_string(m) + ":" + std::to_string(a) + " ";
    if (m == WM_SYSCOMMAND) { g_got += "menu "; return 0; }
    if (m == WM_SYSKEYUP) return 0;
    if (m == WM_USER) return 1234;
    if (m == WM_KILLFOCUS && IsWindowVisible(w)) ++g_focusLost;
    return DefWindowProcA(w, m, a, b);
}
static void Pump(int ms) {
    MSG m;
    for (const DWORD t = GetTickCount(); GetTickCount() - t < static_cast<DWORD>(ms); Sleep(5))
        while (PeekMessageA(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); }
}
static DWORD Registered(USHORT usage) {  // 6 keyboard, 2 mouse
    RAWINPUTDEVICE d[8];
    UINT n = 8;
    const UINT got = GetRegisteredRawInputDevices(d, &n, sizeof(d[0]));
    for (UINT i = 0; got != static_cast<UINT>(-1) && i < got; ++i) if (d[i].usUsagePage == 1 && d[i].usUsage == usage) return d[i].dwFlags;
    return 0xFFFFFFFF;
}
static HWND g_window_;
static uint8_t g_keyboard[0x400], g_mouse[0x200];
static int g_events;
static bool Press(WORD key, WORD scan) {
    if (GetForegroundWindow() != g_window_) return false;
    INPUT in[2]{};
    for (INPUT& i : in) { i.type = INPUT_KEYBOARD; i.ki.wVk = key; i.ki.wScan = scan; }
    in[1].ki.dwFlags = KEYEVENTF_KEYUP;
    g_got.clear();
    SendInput(2, in, sizeof(INPUT));
    Pump(80);
    return true;
}
static IDirectInputDevice8A* SetUpKeyboard() {
    memset(g_keyboard, 0, sizeof(g_keyboard));
    Real<void(void*)>(0xE126F0)(g_keyboard);
    auto* device = At<IDirectInputDevice8A*>(g_keyboard, 0x70);
    if (device) device->Acquire();
    Pump(50);
    return device;
}
static IAudioEndpointVolume* g_volume;
static float Volume() { float v = -1; if (g_volume) g_volume->GetMasterVolumeLevelScalar(&v); return v; }
static bool VolumeKeyWorks() {  // presses volume down, and puts the volume back
    const float before = Volume();
    const bool pressed = Press(VK_VOLUME_DOWN, 0);
    Pump(350);
    const bool changed = pressed && Volume() < before - 0.004f;
    g_volume->SetMasterVolumeLevelScalar(before, nullptr);
    Pump(50);
    return changed;
}
static void Done(IDirectInputDevice8A* device) { device->Unacquire(); device->Release(); Pump(20); }
static std::string Send(UINT message, WPARAM key, LPARAM info = 0) {
    g_got.clear();
    SendMessageA(g_window_, message, key, info);
    Pump(10);
    return g_got;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: volumekeys_test <SkyrimSE.exe>"), 2;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    puts("Finding the game code");
    uint8_t* flags = FindGame(g_base);
    Check(flags == g_base + 0xE12747, "found, at the expected address");
    if (!flags) return 1;

    WNDCLASSA c{};
    c.lpfnWndProc = GameWindow;
    c.hInstance = GetModuleHandleW(nullptr);
    c.lpszClassName = "volumekeys test";
    RegisterClassA(&c);
    g_window_ = CreateWindowA(c.lpszClassName, "Volume keys test", WS_POPUP, 0, 0, 200, 60, nullptr, nullptr, c.hInstance, nullptr);
    ShowWindow(g_window_, SW_SHOW);
    SetForegroundWindow(g_window_);
    Pump(200);
    IDirectInput8A* input = nullptr;
    DirectInput8Create(c.hInstance, DIRECTINPUT_VERSION, IID_IDirectInput8A, reinterpret_cast<void**>(&input), nullptr);
    void* holder[2] = { nullptr, input };
    At<void*>(g_base, 0x32309D0) = holder;
    At<void*>(g_base, 0x17C8970) = reinterpret_cast<void*>(&GetActiveWindow);
    At<void*>(g_base, 0x17C8908) = reinterpret_cast<void*>(&GetKeyState);
    At<void*>(g_base, 0x17C8A28) = reinterpret_cast<void*>(&memset);
    const bool front = GetForegroundWindow() == g_window_;
    if (!front) puts("        (another window is in front, so the F24 checks are skipped)");

    if (argc > 2 && !wcscmp(argv[2], L"volume") && front) {
        IMMDeviceEnumerator* list;
        IMMDevice* speakers;
        CoInitialize(nullptr);
        if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&list))) &&
            SUCCEEDED(list->GetDefaultAudioEndpoint(eRender, eConsole, &speakers)))
            speakers->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&g_volume));
        if (Volume() < 0.05f) g_volume = nullptr;
    }

    puts("The game's own keyboard setup");
    auto* device = SetUpKeyboard();
    Check(device != nullptr, "runs");
    if (!device) return 1;
    Check(!front || (Registered(6) & RIDEV_NOLEGACY) == RIDEV_NOLEGACY, "Windows is told to send no key messages");
    Check(!front || (Press(VK_F24, 0x76) && g_got.empty()), "so the window gets none");
    if (g_volume) Check(!VolumeKeyWorks(), "and a real press of the volume key does nothing");
    Done(device);

    puts("With the change");
    Check(Install(flags, g_window_), "installed");
    device = SetUpKeyboard();
    const DWORD shared = Registered(6);
    Check(!front || (shared != 0xFFFFFFFF && !(shared & RIDEV_NOLEGACY)), "Windows sends key messages again");
    Check(!front || (shared & RIDEV_NOHOTKEYS), "the Windows key stays off");
    Check(!front || (Press(VK_F24, 0x76) && g_got.empty()), "but the game's window still gets none for an ordinary key");
    uint8_t keys[256];
    Check(!front || SUCCEEDED(device->GetDeviceState(sizeof(keys), keys)), "the game can read the keyboard");
    if (g_volume) Check(VolumeKeyWorks(), "a real press of the volume key changes the volume");
    Done(device);
    Real<void(void*)>(0xE13080)(g_mouse);
    auto* mouse = At<IDirectInputDevice8A*>(g_mouse, 0x78);
    Check(mouse != nullptr, "the mouse setup runs");
    if (mouse) {
        mouse->Acquire();
        Pump(20);
        Check(!front || (Registered(2) & RIDEV_NOLEGACY) == RIDEV_NOLEGACY, "and the mouse is still the game's alone");
        Done(mouse);
    }

    puts("Keys");
    bool media = true;
    for (WPARAM key = VK_VOLUME_MUTE; key <= VK_MEDIA_PLAY_PAUSE; ++key)
        for (UINT message : { WM_KEYDOWN, WM_KEYUP, WM_SYSKEYDOWN, WM_SYSKEYUP }) media &= Send(message, key).empty();
    Check(media, "volume and media keys do not reach the game's window");
    const bool alt = Send(WM_SYSKEYDOWN, VK_MENU, 1 << 29).empty() && Send(WM_SYSKEYDOWN, VK_SPACE, 1 << 29).empty() && Send(WM_SYSCHAR, ' ', 1 << 29).empty() &&
        Send(WM_SYSCHAR, 'w', 1 << 29).empty() && Send(WM_SYSKEYUP, VK_MENU).empty() && Send(WM_SYSKEYDOWN, VK_F10).empty() && Send(WM_SYSKEYUP, VK_F10).empty();
    Check(alt, "Alt, Alt with Space, Alt with a letter and F10 do nothing in Windows");
    Check(Send(WM_KEYDOWN, 'W').empty() && Send(WM_CHAR, 'w').empty() && Send(WM_KEYUP, 'W').empty() && Send(WM_SYSKEYDOWN, VK_F4, 1 << 29).empty(), "nor do letters or Alt+F4");
    Check(Send(WM_KEYDOWN, VK_BROWSER_HOME).empty(), "nor do the browser keys");
    Check(SendMessageA(g_window_, WM_USER, 0, 0) == 1234, "all other messages reach the game");
    Check(!FindGame(g_base) && !Install(flags, g_window_), "a second time: recognised and left alone");
    const int lost = g_focusLost;
    DestroyWindow(g_window_);
    if (front && lost) {  // the keyboard and mouse then belong to that window, which says nothing about the game
        printf("INCONCLUSIVE: another window came to the front %d time(s) during the test, run it again\n", lost);
        return 4;
    }
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
