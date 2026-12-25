// SkyrimQoL - thirty-three small improvements for Skyrim Special/Anniversary Edition in one DLL, no SKSE needed.
// Each feature has its own header and can be switched off in SkyrimQoL.ini.
//
// Ships as hid.dll in the game folder, and works the same if renamed to winhttp.dll or dinput8.dll.
// The game loads all three at start. Every call is passed on to the real Windows file of the same name
// (forward.asm). Nothing on disk is modified; every change is made to the running game's memory.
//
// Everything is installed at one moment: when the game creates its Direct3D device. The game's code is
// ready by then, SKSE plugins have been loaded, and no world is running yet.
//
// The game's code is found by pattern, so it survives updates that only move it around. A feature that
// does not find exactly what it expects switches itself off and leaves the others running.

#include "common.h"
#include "fps.h"
#include "sprintjump.h"
#include "containermarker.h"
#include "storeall.h"
#include "storeallhint.h"
#include "horsewhistle.h"
#include "underwatercombat.h"
#include "bookmarker.h"
#include "mousefix.h"
#include "forgeupgrade.h"
#include "volumekeys.h"
#include "calmhorse.h"
#include "horsecantdie.h"
#include "fasterintro.h"
#include "chopwood.h"
#include "tworings.h"
#include "fastwait.h"
#include "memoryfix.h"
#include "mouselook.h"
#include "stuckbuttons.h"
#include "stuckkeys.h"
#include "unlearned.h"
#include "skiplogos.h"
#include "lefthand.h"
#include "preview.h"
#include "previewback.h"
#include "werewolfrest.h"
#include "lootall.h"
#include "horsestorage.h"
#include "rednamefix.h"
#include "cheapertraining.h"
#include "drainfix.h"
#include "effecttimer.h"
#include "speechstacks.h"
#include "plantregrowth.h"
#include "powercooldowns.h"

#define SKYRIMQOL_VERSION "0.32"

namespace {

bool Enabled(const wchar_t* feature, const Logger& log, int byDefault = 1) {
    if (SettingInt(L"Features", feature, byDefault) != 0) return true;
    log("OFF: switched off in SkyrimQoL.ini");
    return false;
}

PFN_D3D11_CREATE_DEVICE_AND_SWAP_CHAIN g_origCreate = nullptr;

HRESULT WINAPI HookCreate(IDXGIAdapter* adapter, D3D_DRIVER_TYPE type, HMODULE software, UINT flags,
    const D3D_FEATURE_LEVEL* levels, UINT numLevels, UINT sdk, const DXGI_SWAP_CHAIN_DESC* desc, IDXGISwapChain** chain,
    ID3D11Device** device, D3D_FEATURE_LEVEL* level, ID3D11DeviceContext** context) {
    auto* base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    static bool first = true;
    if (first) {
        first = false;
        if (Enabled(L"FPS", fps::Log)) fps::Configure();
        if (Enabled(L"SprintJump", sprintjump::Log)) sprintjump::Start(base);
        if (Enabled(L"ContainerMarker", containermarker::Log)) containermarker::Start(base);
        if (Enabled(L"StoreAll", storeall::Log) && storeall::Start(base)) storeallhint::Start(base);
        if (Enabled(L"HorseWhistle", horsewhistle::Log)) horsewhistle::Start(base);
        if (Enabled(L"UnderwaterCombat", underwatercombat::Log)) underwatercombat::Start(base);
        if (Enabled(L"BookMarker", bookmarker::Log)) bookmarker::Start(base);
        if (Enabled(L"MouseFix", mousefix::Log)) mousefix::Start(base);
        if (Enabled(L"ForgeUpgrade", forgeupgrade::Log)) forgeupgrade::Start(base);
        if (Enabled(L"VolumeKeys", volumekeys::Log)) volumekeys::Start(base, desc ? desc->OutputWindow : nullptr);
        if (Enabled(L"CalmHorse", calmhorse::Log)) calmhorse::Start(base);
        if (Enabled(L"HorseCantDie", horsecantdie::Log)) horsecantdie::Start(base);
        if (Enabled(L"FasterIntro", fasterintro::Log)) fasterintro::Start(base);
        if (Enabled(L"ChopWood", chopwood::Log)) chopwood::Start(base);
        if (Enabled(L"TwoRings", tworings::Log)) tworings::Start(base);
        if (Enabled(L"FastWait", fastwait::Log)) fastwait::Start(base);
        if (Enabled(L"MemoryFix", memoryfix::Log)) memoryfix::Start(base);
        if (Enabled(L"MouseLookFix", mouselook::Log)) mouselook::Start(base);
        if (Enabled(L"StuckMouseFix", stuckbuttons::Log)) stuckbuttons::Start(base);
        if (Enabled(L"StuckKeyFix", stuckkeys::Log)) stuckkeys::Start(base);
        if (Enabled(L"UnlearnedMarker", unlearned::Log)) unlearned::Start(base);
        if (Enabled(L"SkipLogos", skiplogos::Log, 0)) skiplogos::Start(base);
        if (Enabled(L"LeftHandKey", lefthand::Log)) lefthand::Start(base);
        if (Enabled(L"ContainerPreview", preview::Log) && preview::Start(base)) previewback::Start(base);
        if (Enabled(L"WerewolfRest", werewolfrest::Log)) werewolfrest::Start(base);
        if (Enabled(L"LootAll", lootall::Log)) lootall::Start(base);
        if (Enabled(L"HorseStorage", horsestorage::Log)) horsestorage::Start(base);
        if (Enabled(L"RedNameFix", rednamefix::Log)) rednamefix::Start(base);
        if (Enabled(L"CheaperTraining", cheapertraining::Log)) cheapertraining::Start(base);
        if (Enabled(L"VampireDrainFix", drainfix::Log)) drainfix::Start(base);
        if (Enabled(L"EffectTimerFix", effecttimer::Log)) effecttimer::Start(base);
        if (Enabled(L"SpeechStacks", speechstacks::Log)) speechstacks::Start(base);
        if (Enabled(L"PlantRegrowth", plantregrowth::Log)) plantregrowth::Start(base);
        if (Enabled(L"PowerCooldowns", powercooldowns::Log)) powercooldowns::Start(base);
    }
    fps::BeforeSwapChain(desc);
    const HRESULT hr = g_origCreate(adapter, type, software, flags, levels, numLevels, sdk, desc, chain, device, level, context);
    static bool started = false;
    if (SUCCEEDED(hr) && desc && chain && *chain && !started) {
        started = true;
        fps::Start(base, *chain, desc);
    }
    return hr;
}

void Startup() {
    wchar_t exe[MAX_PATH], path[MAX_PATH], self[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    const wchar_t* name = wcsrchr(exe, L'\\');
    if (_wcsicmp(name ? name + 1 : exe, L"SkyrimSE.exe") != 0) return;  // only pass calls on for anything else

    if (SiblingPath(L"SkyrimQoL.log", path))
        g_log = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (g_log == INVALID_HANDLE_VALUE && GetLastError() == ERROR_SHARING_VIOLATION) return;  // a second copy under another name
    GetModuleFileNameW(g_self, self, MAX_PATH);
    const wchar_t* file = wcsrchr(self, L'\\');
    g_mainLog("version " SKYRIMQOL_VERSION ", loaded as %ls", file ? file + 1 : self);
    LogGameVersion(exe);
    if (SiblingPath(L"SkyrimQoL.ini", path) && GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES)
        g_mainLog("SkyrimQoL.ini not found, everything is on with default settings");
    if (!HookImport(reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr)), "d3d11.dll", "D3D11CreateDeviceAndSwapChain",
            reinterpret_cast<void*>(&HookCreate), reinterpret_cast<void**>(&g_origCreate)))
        g_mainLog("DISABLED: this does not look like the game, nothing was changed");
}

}  // namespace

// ---------------------------------------------------------------- passing calls on (used by forward.asm)

extern "C" {
extern void* g_forward[];
extern const char* const g_forwardNames[];

DWORD_PTR ForwardMissing() {  // this Windows version does not have the function
    SetLastError(ERROR_PROC_NOT_FOUND);
    return 0;
}

void* ResolveForward(uint32_t index) {
    static const HMODULE real = [] {  // the Windows file with the name this DLL has right now
        wchar_t self[MAX_PATH], path[MAX_PATH];
        GetModuleFileNameW(g_self, self, MAX_PATH);
        const wchar_t* file = wcsrchr(self, L'\\');
        GetSystemDirectoryW(path, MAX_PATH);
        wcscat_s(path, file ? file : L"\\hid.dll");
        const HMODULE m = LoadLibraryW(path);
        if (!m) g_mainLog("WARNING: could not load %ls. Was this DLL given another name?", path);
        return m;
    }();
    void* fn = real ? reinterpret_cast<void*>(GetProcAddress(real, g_forwardNames[index])) : nullptr;
    if (!fn) fn = reinterpret_cast<void*>(&ForwardMissing);
    return g_forward[index] = fn;
}
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = inst;
        DisableThreadLibraryCalls(inst);
        Startup();
    }
    return TRUE;
}
