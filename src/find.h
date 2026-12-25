// Finding game code by pattern, and changing what it calls.
#pragma once
#include "common.h"

template <class T> T& At(void* p, size_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + offset); }

struct Pattern {
    std::vector<int> bytes;  // -1 matches anything
    explicit Pattern(const char* text) {
        while (*text) {
            if (*text == ' ') { ++text; continue; }
            bytes.push_back(*text == '?' ? -1 : static_cast<int>(strtol(text, nullptr, 16)));
            text += 2;
        }
    }
    bool Matches(const uint8_t* p) const {
        for (int b : bytes) if (const uint8_t c = *p++; b >= 0 && c != b) return false;
        return true;
    }
};

inline uint8_t* Rip(uint8_t* disp32, int after = 0) {  // after: bytes of the instruction that follow the address
    int32_t d;
    memcpy(&d, disp32, 4);
    return disp32 + 4 + after + d;
}

template <class F> void ForEachSection(uint8_t* base, DWORD flags, F f) {
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    auto* sec = IMAGE_FIRST_SECTION(nt);
    for (WORD s = 0; s < nt->FileHeader.NumberOfSections; ++s, ++sec)
        if ((sec->Characteristics & flags) == flags) f(base + sec->VirtualAddress, sec->Misc.VirtualSize);
}

inline uint8_t* FindCode(uint8_t* base, const char* text) {  // null unless there is exactly one match
    constexpr DWORD kCode = IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_CNT_CODE;
    static std::vector<uint32_t> common;  // how often the game's code has each byte
    if (common.empty()) {
        common.resize(256);
        ForEachSection(base, kCode, [&](uint8_t* p, size_t size) { for (size_t i = 0; i < size; ++i) ++common[p[i]]; });
    }
    const Pattern pat(text);
    const size_t length = pat.bytes.size();
    size_t rare = length;  // look for the rarest byte of the pattern first, which is much faster
    for (size_t i = 0; i < length; ++i)
        if (pat.bytes[i] >= 0 && (rare == length || common[pat.bytes[i]] < common[pat.bytes[rare]])) rare = i;
    if (rare == length) return nullptr;
    uint8_t* hit = nullptr;
    int matches = 0;
    ForEachSection(base, kCode, [&](uint8_t* p, size_t size) {
        if (size < length) return;
        uint8_t* const end = p + size - length + rare + 1;
        for (uint8_t* at = p + rare; at < end && (at = static_cast<uint8_t*>(memchr(at, pat.bytes[rare], end - at))) != nullptr; ++at)
            if (pat.Matches(at - rare)) { hit = at - rare; ++matches; }
    });
    return matches == 1 ? hit : nullptr;
}

// The function table of a class, from the type information the compiler stores next to it.
inline void** FindFunctionTable(uint8_t* base, const char* typeName) {
    const size_t len = strlen(typeName) + 1;
    uint8_t* type = nullptr;
    ForEachSection(base, IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ, [&](uint8_t* p, size_t size) {
        for (size_t i = 0x10; !type && i + len <= size; i += 8)
            if (memcmp(p + i, typeName, len) == 0) type = p + i - 0x10;
    });
    if (!type) return nullptr;
    const uint32_t typeRva = static_cast<uint32_t>(type - base);
    uint8_t* locator = nullptr;
    ForEachSection(base, IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ, [&](uint8_t* p, size_t size) {
        for (size_t i = 0; !locator && i + 24 <= size; i += 4)
            if (At<uint32_t>(p + i, 0) == 1 && At<uint32_t>(p + i, 4) == 0 && At<uint32_t>(p + i, 12) == typeRva &&
                At<uint32_t>(p + i, 20) == static_cast<uint32_t>(p + i - base)) locator = p + i;
    });
    if (!locator) return nullptr;
    void** table = nullptr;
    ForEachSection(base, IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ, [&](uint8_t* p, size_t size) {
        for (size_t i = 0; !table && i + 16 <= size; i += 8)
            if (At<uint8_t*>(p + i, 0) == locator) table = &At<void*>(p + i, 8);
    });
    return table;
}

// Overwrites a few bytes of the game's code.
inline bool WriteCode(uint8_t* place, const void* bytes, size_t size) {
    DWORD old;
    if (!VirtualProtect(place, size, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(place, bytes, size);
    VirtualProtect(place, size, old, &old);
    FlushInstructionCache(GetCurrentProcess(), place, size);
    return true;
}

// Replaces one entry of a class's function table.
inline bool SwapSlot(void** slot, void* hook) {
    DWORD old;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &old)) return false;
    InterlockedExchangePointer(slot, hook);
    VirtualProtect(slot, sizeof(void*), old, &old);
    return true;
}

// Makes one "call" instruction go to hook instead.
struct CallHook {
    uint8_t* call;
    void* hook;
    int32_t rel = 0;
    bool Prepare() {  // changes nothing in the game yet
        uint8_t* stub = AllocNear(call, 16);
        if (!stub) return false;
        const uint8_t jump[] = { 0xFF, 0x25, 0, 0, 0, 0 };  // jmp [rip+0], followed by the address
        memcpy(stub, jump, 6);
        memcpy(stub + 6, &hook, 8);
        DWORD old;
        if (!VirtualProtect(stub, 16, PAGE_EXECUTE_READ, &old)) return false;
        FlushInstructionCache(GetCurrentProcess(), stub, 16);
        rel = static_cast<int32_t>(stub - (call + 5));
        return true;
    }
    bool Apply() const {
        DWORD old;
        if (!VirtualProtect(call + 1, 4, PAGE_EXECUTE_READWRITE, &old)) return false;
        memcpy(call + 1, &rel, 4);
        VirtualProtect(call + 1, 4, old, &old);
        FlushInstructionCache(GetCurrentProcess(), call, 5);
        return true;
    }
};
