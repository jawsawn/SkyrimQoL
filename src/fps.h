// Frame rate unlocker.
//   1. Turns off the game's own ~61 FPS limiter (bLockFramerate) and VSync.
//   2. Caps the frame rate at FPSLimit (default 120).
//   3. Sets the Havok timestep to the real length of each frame. The game always runs at least one
//      full physics step per frame, so with the stock fixed 1/60 s step, physics runs twice as fast
//      at 120 FPS.
// If the game does not look the way we expect, the frame rate is left locked rather than unlocked
// with broken physics.
#pragma once
#include "common.h"
#include <d3d11.h>
#include <dxgi.h>

namespace fps {

constexpr Logger Log{ "FPS" };

LONGLONG g_qpcFreq = 1;
int g_atLeast = 0;  // another feature needs the limit to be this high for a while

struct Config {
    int  fpsLimit = 120;   // 0 = unlimited
    bool vsync = false;
} g_cfg;

struct GameRefs {
    float*   maxTime = nullptr;         // fMaxTime:HAVOK
    float*   maxTimeComplex = nullptr;  // fMaxTimeComplex:HAVOK
    uint8_t* lockFramerate = nullptr;   // bLockFramerate:Display
    float*   timeMult = nullptr;        // global time multiplier (slow motion)
    uint8_t* physicsCall = nullptr;     // the E8 call we redirect
} g_game;

constexpr float kStockStep = 1.0f / 60.0f;
constexpr float kStockStepComplex = 1.0f / 30.0f;
constexpr float kMinStep = 0.0005f;

// Written by the physics hook, reported in the log.
struct PhysicsStats { unsigned calls; float minStep, maxStep; } g_phys = { 0, 1e9f, 0.0f };

void LoadConfig() {
    const int fps = SettingInt(L"FPS", L"FPSLimit", 120);
    g_cfg.fpsLimit = (fps <= 0) ? 0 : std::clamp(fps, 30, 1000);
    g_cfg.vsync = SettingInt(L"FPS", L"VSync", 0) != 0;
    Log("FPSLimit=%d VSync=%d", g_cfg.fpsLimit, g_cfg.vsync);
}

// ---------------------------------------------------------------- finding things in the game

struct Range { uint8_t* begin; uint8_t* end; };

template <class F>
void ForEachSection(uint8_t* base, DWORD wantedFlags, DWORD unwantedFlags, F&& fn) {
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    auto* sec = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++sec)
        if ((sec->Characteristics & wantedFlags) == wantedFlags && !(sec->Characteristics & unwantedFlags))
            fn(Range{ base + sec->VirtualAddress, base + sec->VirtualAddress + sec->Misc.VirtualSize });
}

// The game's settings are static objects laid out as { vtable, value, const char* name }.
// Finding them by name keeps this working when an update moves them around.
void* FindSetting(uint8_t* base, const char* name) {
    const size_t len = strlen(name) + 1;
    void* value = nullptr;
    ForEachSection(base, IMAGE_SCN_MEM_READ, IMAGE_SCN_MEM_WRITE | IMAGE_SCN_MEM_EXECUTE, [&](Range ro) {
        for (uint8_t* p = ro.begin + 1; !value && p + len <= ro.end; ++p) {
            p = static_cast<uint8_t*>(memchr(p, name[0], ro.end - p - len + 1));
            if (!p) break;
            if (p[-1] != 0 || memcmp(p, name, len) != 0) continue;
            ForEachSection(base, IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_WRITE, IMAGE_SCN_MEM_EXECUTE, [&](Range rw) {
                for (uint8_t* q = rw.begin + 16; !value && q + 8 <= rw.end; q += 8)
                    if (*reinterpret_cast<uint8_t**>(q) == p) value = q - 8;
            });
        }
    });
    return value;
}

// Call site of the function that decides how much physics to run this frame:
//   cmp dword ptr [rax+20h],4 / sete r8b / cmp dword ptr [x],0 / setne dl / call f
uint8_t* FindPhysicsCall(uint8_t* base, int& matches) {
    static const int pat[] = { 0x83,0x78,0x20,0x04, 0x41,0x0F,0x94,0xC0, 0x83,0x3D,-1,-1,-1,-1,0x00, 0x0F,0x95,0xC2, 0xE8,-1,-1,-1,-1 };
    constexpr size_t n = sizeof(pat) / sizeof(pat[0]);
    uint8_t* hit = nullptr;
    matches = 0;
    ForEachSection(base, IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_CNT_CODE, 0, [&](Range r) {
        for (uint8_t* p = r.begin; p + n <= r.end; ++p) {
            size_t i = 0;
            while (i < n && (pat[i] < 0 || p[i] == pat[i])) ++i;
            if (i == n) { hit = p + 18; ++matches; }
        }
    });
    return hit;
}

// Fills g_game. Returns true only if every piece was found and they agree with each other.
bool ResolveGame(uint8_t* base) {
    g_game = {};
    g_game.maxTime = static_cast<float*>(FindSetting(base, "fMaxTime:HAVOK"));
    g_game.maxTimeComplex = static_cast<float*>(FindSetting(base, "fMaxTimeComplex:HAVOK"));
    g_game.lockFramerate = static_cast<uint8_t*>(FindSetting(base, "bLockFramerate:Display"));
    int matches = 0;
    uint8_t* call = FindPhysicsCall(base, matches);

    auto rva = [&](void* p) { return p ? static_cast<unsigned long long>(static_cast<uint8_t*>(p) - base) : 0ull; };
    Log("Found: fMaxTime=+%llX fMaxTimeComplex=+%llX bLockFramerate=+%llX physicsCall=+%llX (%d match(es))",
        rva(g_game.maxTime), rva(g_game.maxTimeComplex), rva(g_game.lockFramerate), rva(call), matches);
    if (!g_game.maxTime || !g_game.maxTimeComplex || !g_game.lockFramerate || matches != 1) return false;

    // The called function must load fMaxTime and multiply it by the time multiplier.
    uint8_t* fn = RipTarget(call + 1);
    static const uint8_t loadMaxTime[] = { 0xF3,0x0F,0x10,0x0D };
    static const uint8_t mulTimeMult[] = { 0xF3,0x0F,0x59,0x0D };
    if (memcmp(fn + 0x18, loadMaxTime, 4) != 0 || RipTarget(fn + 0x1C) != reinterpret_cast<uint8_t*>(g_game.maxTime) ||
        memcmp(fn + 0x20, mulTimeMult, 4) != 0) {
        Log("Physics function at +%llX does not look as expected", rva(fn));
        return false;
    }
    g_game.timeMult = reinterpret_cast<float*>(RipTarget(fn + 0x24));
    g_game.physicsCall = call;
    return true;
}

// ---------------------------------------------------------------- physics timestep

using SetPhysicsTime_t = void(__fastcall*)(float delta, bool complex, bool unused);
SetPhysicsTime_t g_origSetPhysicsTime = nullptr;

// delta is this frame's game time, already scaled by the time multiplier. The game
// multiplies the setting by that same multiplier, so divide it out first.
void __fastcall HookSetPhysicsTime(float delta, bool complex, bool unused) {
    const float mult = *g_game.timeMult;
    if (delta > 0.0f && mult > 0.001f) {
        const float frame = delta / mult;
        // Below 60 FPS keep the stock step and let the game run extra steps as it always did.
        const float step = std::clamp(frame, kMinStep, kStockStep);
        *g_game.maxTime = step;
        *g_game.maxTimeComplex = std::clamp(frame, kMinStep, kStockStepComplex);
        ++g_phys.calls;
        g_phys.minStep = std::min(g_phys.minStep, step);
        g_phys.maxStep = std::max(g_phys.maxStep, step);
    }
    g_origSetPhysicsTime(delta, complex, unused);
}

bool InstallPhysicsHook() {
    uint8_t* call = g_game.physicsCall;
    uint8_t* stub = AllocNear(call, 16);
    if (!stub) return false;

    // stub: jmp qword ptr [rip+0] / dq HookSetPhysicsTime
    static const uint8_t jmp[] = { 0xFF,0x25,0,0,0,0 };
    void* hook = reinterpret_cast<void*>(&HookSetPhysicsTime);
    memcpy(stub, jmp, 6);
    memcpy(stub + 6, &hook, 8);
    DWORD old;
    VirtualProtect(stub, 16, PAGE_EXECUTE_READ, &old);
    FlushInstructionCache(GetCurrentProcess(), stub, 16);

    g_origSetPhysicsTime = reinterpret_cast<SetPhysicsTime_t>(RipTarget(call + 1));
    const int32_t rel = static_cast<int32_t>(stub - (call + 5));
    if (!VirtualProtect(call + 1, 4, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(call + 1, &rel, 4);
    VirtualProtect(call + 1, 4, old, &old);
    FlushInstructionCache(GetCurrentProcess(), call, 5);
    return true;
}

// ---------------------------------------------------------------- frame limiter

LONGLONG Now() {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart;
}

void LimitFrameRate() {
    static HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    static LONGLONG next = 0;
    if (g_cfg.fpsLimit <= 0) return;

    const LONGLONG period = g_qpcFreq / std::max(g_cfg.fpsLimit, g_atLeast);
    LONGLONG now = Now();
    if (now > next + period) next = now;  // first frame, or we fell behind: restart the schedule

    while (now < next) {
        const LONGLONG us = (next - now) * 1000000 / g_qpcFreq;
        if (timer && us > 1500) {
            LARGE_INTEGER due;
            due.QuadPart = -(us - 1000) * 10;  // sleep, waking 1 ms early; the rest is a short spin
            if (SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)) WaitForSingleObject(timer, 100);
        } else {
            YieldProcessor();
        }
        now = Now();
    }
    next += period;
}

// One line every 30 seconds, so a bug report shows what the frame rate was doing.
void ReportStats() {
    static LONGLONG windowStart = 0, last = 0;
    static unsigned frames = 0;
    static LONGLONG worst = 0;
    const LONGLONG now = Now();
    if (!windowStart) { windowStart = last = now; return; }
    worst = std::max(worst, now - last);
    last = now;
    ++frames;
    const double secs = double(now - windowStart) / g_qpcFreq;
    if (secs < 30.0) return;
    if (g_phys.calls)
        Log("Stats: %.1f FPS avg, slowest frame %.1f ms, physics step %.2f-%.2f ms over %u updates", frames / secs,
            worst * 1000.0 / g_qpcFreq, g_phys.minStep * 1000, g_phys.maxStep * 1000, g_phys.calls);
    else
        Log("Stats: %.1f FPS avg, slowest frame %.1f ms, no physics updates", frames / secs, worst * 1000.0 / g_qpcFreq);
    windowStart = now;
    frames = 0;
    worst = 0;
    g_phys = { 0, 1e9f, 0.0f };
}

// ---------------------------------------------------------------- Direct3D hooks

using Present_t = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);
Present_t g_origPresent = nullptr;

HRESULT STDMETHODCALLTYPE HookPresent(IDXGISwapChain* chain, UINT syncInterval, UINT flags) {
    if (flags & DXGI_PRESENT_TEST) return g_origPresent(chain, syncInterval, flags);
    *g_game.lockFramerate = 0;
    LimitFrameRate();
    const HRESULT hr = g_origPresent(chain, g_cfg.vsync ? syncInterval : 0, flags);
    ReportStats();
    return hr;
}

bool HookVtable(void* object, size_t index, void* hook, void** original) {
    void** slot = *reinterpret_cast<void***>(object) + index;
    if (*slot == hook) return true;
    DWORD old;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &old)) return false;
    *original = *slot;
    *slot = hook;
    VirtualProtect(slot, sizeof(void*), old, &old);
    return true;
}

// ---------------------------------------------------------------- start

bool g_enabled = false;

void Configure() {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    g_qpcFreq = f.QuadPart;
    LoadConfig();
    if (GetModuleHandleW(L"SSEDisplayTweaks.dll")) return Log("OFF: SSE Display Tweaks is installed and does the same job");
    g_enabled = true;
}

void BeforeSwapChain(const DXGI_SWAP_CHAIN_DESC* desc) {
    if (g_enabled && desc && !desc->Windowed) {
        // In exclusive fullscreen the game asks for the mode closest to 60 Hz. It reuses this
        // same struct for ResizeTarget right afterwards, so correct it in place.
        DEVMODEW dm = {};
        dm.dmSize = sizeof(dm);
        if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency > 60) {
            auto& rate = const_cast<DXGI_SWAP_CHAIN_DESC*>(desc)->BufferDesc.RefreshRate;
            Log("Exclusive fullscreen: refresh rate %u/%u -> %lu Hz", rate.Numerator, rate.Denominator, dm.dmDisplayFrequency);
            rate = { dm.dmDisplayFrequency, 1 };
        }
    }
}

void Start(uint8_t* base, IDXGISwapChain* chain, const DXGI_SWAP_CHAIN_DESC* desc) {
    if (!g_enabled) return;
    Log("Swap chain: %ux%u, %s, swap effect %d", desc->BufferDesc.Width, desc->BufferDesc.Height,
        desc->Windowed ? "windowed/borderless" : "exclusive fullscreen", desc->SwapEffect);
    if (!ResolveGame(base)) Log("DISABLED: this game version is not recognised, or another mod changed the same code. The frame rate stays at the game's own limit");
    else if (!InstallPhysicsHook()) Log("DISABLED: could not install the physics hook (error %lu)", GetLastError());
    else if (!HookVtable(chain, 8, reinterpret_cast<void*>(&HookPresent), reinterpret_cast<void**>(&g_origPresent)))
        Log("DISABLED: could not hook Present (error %lu)", GetLastError());
    else Log("ACTIVE: physics and frame rate hooks installed");
}

}  // namespace fps
