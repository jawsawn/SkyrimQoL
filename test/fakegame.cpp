// Stand-in for the game: same imports, settings layout, 61 FPS limiter and VSync'd Present.
// Prints: average FPS, frame time deviation, average physics step, whether DirectInput works.
#define WIN32_LEAN_AND_MEAN
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <d3d11.h>
#include <dinput.h>
#include <setupapi.h>
#include <hidsdi.h>
#include <string>
#include <cmath>
#include <cstdio>
#include <cstdlib>

struct FloatSetting { void* vt; float value; const char* name; };
struct BoolSetting { void* vt; bool value; const char* name; };
extern "C" {
    FloatSetting s_fMaxTime = { nullptr, 1 / 60.f, "fMaxTime:HAVOK" };
    FloatSetting s_fMaxTimeComplex = { nullptr, 1 / 30.f, "fMaxTimeComplex:HAVOK" };
    BoolSetting s_bLockFramerate = { nullptr, true, "bLockFramerate:Display" };
    float g_timeMult = 1, g_delta = 0, g_step = 0, g_last = 0;
    int g_flag = 0, g_maxSteps = 3;
    unsigned char g_dummy[64] = {};
    void FakePhysicsTick();
}

// Reads every input device through hid.dll. The result must be the same with and without the mod.
static unsigned HidChecksum(int& devices) {
    unsigned sum = 0;
    const auto add = [&](const void* p, size_t n) { for (size_t i = 0; i < n; ++i) sum = sum * 31 + static_cast<const unsigned char*>(p)[i]; };
    GUID guid;
    HidD_GetHidGuid(&guid);
    add(&guid, sizeof(guid));
    HDEVINFO set = SetupDiGetClassDevsW(&guid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    SP_DEVICE_INTERFACE_DATA d = { sizeof(d) };
    for (DWORD i = 0; SetupDiEnumDeviceInterfaces(set, nullptr, &guid, i, &d); ++i) {
        alignas(8) BYTE buf[2048] = {};
        auto* detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(buf);
        detail->cbSize = sizeof(*detail);
        if (!SetupDiGetDeviceInterfaceDetailW(set, &d, detail, sizeof(buf), nullptr, nullptr)) continue;
        HANDLE h = CreateFileW(detail->DevicePath, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE) continue;
        HIDD_ATTRIBUTES a = { sizeof(a) };
        PHIDP_PREPARSED_DATA pre = nullptr;
        if (HidD_GetAttributes(h, &a) && HidD_GetPreparsedData(h, &pre)) {
            HIDP_CAPS caps = {};
            HidP_GetCaps(pre, &caps);
            add(&a, sizeof(a));
            add(&caps, sizeof(caps));
            HidD_FreePreparsedData(pre);
            ++devices;
        }
        CloseHandle(h);
    }
    SetupDiDestroyDeviceInfoList(set);
    return sum;
}

// Functions of the real Windows DLL that the loaded one lacks, or -1 if it is the real one.
static int MissingFunctions(const char* name) {
    HMODULE loaded = GetModuleHandleA(name), real = LoadLibraryA((std::string("C:\\Windows\\System32\\") + name).c_str());
    if (loaded == real) return -1;
    auto* base = reinterpret_cast<BYTE*>(real);
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    auto* ex = reinterpret_cast<IMAGE_EXPORT_DIRECTORY*>(base + nt->OptionalHeader.DataDirectory[0].VirtualAddress);
    int missing = 0;
    for (DWORD i = 0; i < ex->NumberOfNames; ++i)
        missing += !GetProcAddress(loaded, reinterpret_cast<char*>(base + reinterpret_cast<DWORD*>(base + ex->AddressOfNames)[i]));
    return missing;
}

static double Seconds() {
    LARGE_INTEGER t, f;
    QueryPerformanceCounter(&t);
    QueryPerformanceFrequency(&f);
    return double(t.QuadPart) / f.QuadPart;
}

int main(int argc, char** argv) {
    const double duration = argc > 1 ? atof(argv[1]) : 4;
    WNDCLASSW wc = {};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"SkyrimFPSTest";
    RegisterClassW(&wc);
    HWND w = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOPMOST, wc.lpszClassName, L"SkyrimFPS test", WS_POPUP, 40, 40, 200, 120, nullptr, nullptr, wc.hInstance, nullptr);
    ShowWindow(w, SW_SHOWNOACTIVATE);

    IDirectInput8W* di = nullptr;
    const HRESULT diHr = DirectInput8Create(wc.hInstance, DIRECTINPUT_VERSION, IID_IDirectInput8W, reinterpret_cast<void**>(&di), nullptr);
    IDirectInputDevice8W* kb = nullptr;
    const bool diOk = SUCCEEDED(diHr) && di && SUCCEEDED(di->CreateDevice(GUID_SysKeyboard, &kb, nullptr));

    DXGI_SWAP_CHAIN_DESC d = {};
    d.BufferDesc = { 200, 120, { 60, 1 }, DXGI_FORMAT_R8G8B8A8_UNORM };
    d.SampleDesc.Count = 1;
    d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    d.BufferCount = 2;
    d.OutputWindow = w;
    d.Windowed = TRUE;
    IDXGISwapChain* sc;
    ID3D11Device* dev;
    ID3D11DeviceContext* ctx;
    if (FAILED(D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &d, &sc, &dev, nullptr, &ctx)))
        return puts("no device"), 2;

    double start = 0, last = Seconds(), sum = 0, sumSq = 0, steps = 0;
    int n = 0;
    for (int frame = 0;; ++frame) {
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        FakePhysicsTick();
        while (*static_cast<volatile bool*>(&s_bLockFramerate.value) && Seconds() - last < 0.016393) Sleep(0);
        sc->Present(1, 0);
        const double now = Seconds(), dt = now - last;
        last = now;
        g_delta = static_cast<float>(dt);
        if (frame == 30) start = now;  // skip warm-up
        if (frame <= 30) continue;
        sum += dt; sumSq += dt * dt; steps += g_step; ++n;
        if (now - start > duration) break;
    }
    const double mean = sum / n;
    int devices = 0;
    const unsigned hid = HidChecksum(devices);
    printf("fps=%.1f deviation_ms=%.2f physics_step_ms=%.2f frame_ms=%.2f dinput=%s hid=%08X/%d devices, missing hid=%d dinput8=%d\n", 1 / mean,
        sqrt(fmax(0, sumSq / n - mean * mean)) * 1000, steps / n * 1000, mean * 1000, diOk ? "ok" : "FAILED", hid, devices, MissingFunctions("hid.dll"), MissingFunctions("dinput8.dll"));
    return 0;
}
