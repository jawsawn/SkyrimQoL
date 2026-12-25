// Shared by all features: log, settings file and small patching helpers.
#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <type_traits>
#include <vector>

inline HMODULE g_self = nullptr;
inline HANDLE g_log = INVALID_HANDLE_VALUE;

struct Logger {  // writes "[time] feature: text"
    const char* feature;
    void operator()(const char* fmt, ...) const {
        if (g_log == INVALID_HANDLE_VALUE) return;
        char text[900], line[1024];
        va_list ap;
        va_start(ap, fmt);
        _vsnprintf_s(text, _TRUNCATE, fmt, ap);
        va_end(ap);
        SYSTEMTIME t;
        GetLocalTime(&t);
        const int n = _snprintf_s(line, _TRUNCATE, "[%02u:%02u:%02u] %s: %s\r\n", t.wHour, t.wMinute, t.wSecond, feature, text);
        DWORD written;
        WriteFile(g_log, line, n < 0 ? static_cast<DWORD>(strlen(line)) : n, &written, nullptr);
    }
};
inline constexpr Logger g_mainLog{ "SkyrimQoL" };

// Path of a file sitting next to this DLL.
inline bool SiblingPath(const wchar_t* name, wchar_t (&out)[MAX_PATH]) {
    const DWORD n = GetModuleFileNameW(g_self, out, MAX_PATH);
    if (!n || n == MAX_PATH) return false;
    if (wchar_t* slash = wcsrchr(out, L'\\')) slash[1] = 0;
    return wcslen(out) + wcslen(name) < MAX_PATH && wcscat_s(out, name) == 0;
}

// Every setting is in [Features]. A feature's own settings are below its switch and start with its name, such as
// ChopWoodChance. Up to version 0.27 they had sections of their own, such as [ChopWood] Chance, which still work.
struct SettingName {
    wchar_t text[64];
    SettingName(const wchar_t* feature, const wchar_t* key) {
        const size_t length = wcslen(feature);
        const bool complete = wcscmp(feature, L"Features") == 0 || wcsncmp(key, feature, length) == 0;      // FPS, FPSLimit
        const bool twice = length >= wcslen(key) && wcscmp(feature + length - wcslen(key), key) == 0;       // LeftHandKey, Key
        _snwprintf_s(text, _TRUNCATE, L"%ls%ls", complete ? L"" : feature, twice ? L"Letter" : key);
    }
};

inline int SettingInt(const wchar_t* feature, const wchar_t* key, int fallback) {
    wchar_t ini[MAX_PATH];
    if (!SiblingPath(L"SkyrimQoL.ini", ini)) return fallback;
    fallback = static_cast<int>(GetPrivateProfileIntW(feature, key, fallback, ini));
    return static_cast<int>(GetPrivateProfileIntW(L"Features", SettingName(feature, key).text, fallback, ini));
}

inline void SettingText(const wchar_t* feature, const wchar_t* key, const wchar_t* fallback, wchar_t* value, DWORD size) {
    wchar_t ini[MAX_PATH], old[64];
    wcsncpy_s(value, size, fallback, _TRUNCATE);
    if (!SiblingPath(L"SkyrimQoL.ini", ini)) return;
    GetPrivateProfileStringW(feature, key, fallback, old, 64, ini);
    GetPrivateProfileStringW(L"Features", SettingName(feature, key).text, old, value, size, ini);
}

inline uint8_t* RipTarget(uint8_t* disp32) {
    int32_t d;
    memcpy(&d, disp32, 4);
    return disp32 + 4 + d;
}

inline bool InsideImage(uint8_t* base, const uint8_t* p) {
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    return p >= base && p < base + nt->OptionalHeader.SizeOfImage;
}

// Allocates memory close enough to a call for a 32-bit relative jump.
inline uint8_t* AllocNear(uint8_t* target, size_t size) {
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    const uintptr_t gran = si.dwAllocationGranularity;
    const uintptr_t origin = reinterpret_cast<uintptr_t>(target) & ~(gran - 1);
    for (uintptr_t off = gran; off < 0x70000000; off += gran) {
        for (uintptr_t addr : { origin + off, origin > off ? origin - off : 0 }) {
            if (!addr) continue;
            MEMORY_BASIC_INFORMATION mbi;
            if (!VirtualQuery(reinterpret_cast<void*>(addr), &mbi, sizeof(mbi)) || mbi.State != MEM_FREE) continue;
            if (void* p = VirtualAlloc(reinterpret_cast<void*>(addr), size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE))
                return static_cast<uint8_t*>(p);
        }
    }
    return nullptr;
}

inline bool HookImport(uint8_t* base, const char* dll, const char* func, void* hook, void** original) {
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return false;
    for (auto* imp = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress); imp->Name; ++imp) {
        if (_stricmp(reinterpret_cast<char*>(base + imp->Name), dll) != 0 || !imp->OriginalFirstThunk) continue;
        auto* names = reinterpret_cast<IMAGE_THUNK_DATA64*>(base + imp->OriginalFirstThunk);
        auto* addrs = reinterpret_cast<IMAGE_THUNK_DATA64*>(base + imp->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++addrs) {
            if (IMAGE_SNAP_BY_ORDINAL64(names->u1.Ordinal)) continue;
            if (strcmp(reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData)->Name, func) != 0) continue;
            DWORD old;
            if (!VirtualProtect(&addrs->u1.Function, 8, PAGE_READWRITE, &old)) return false;
            *original = reinterpret_cast<void*>(addrs->u1.Function);
            addrs->u1.Function = reinterpret_cast<ULONGLONG>(hook);
            VirtualProtect(&addrs->u1.Function, 8, old, &old);
            return true;
        }
    }
    return false;
}

inline void LogGameVersion(const wchar_t* exe) {
    DWORD ignored;
    static uint8_t data[8192];
    VS_FIXEDFILEINFO* info;
    UINT len;
    const DWORD size = GetFileVersionInfoSizeW(exe, &ignored);
    if (size && size <= sizeof(data) && GetFileVersionInfoW(exe, 0, size, data) &&
        VerQueryValueW(data, L"\\", reinterpret_cast<void**>(&info), &len))
        g_mainLog("Game version %u.%u.%u.%u", HIWORD(info->dwFileVersionMS), LOWORD(info->dwFileVersionMS),
            HIWORD(info->dwFileVersionLS), LOWORD(info->dwFileVersionLS));
}
