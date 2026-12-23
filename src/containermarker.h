// Adds a symbol to the on-screen name of containers that never respawn, so you can see where items are
// safe from the game's reset.
//
// The function that builds a container's on-screen text asks for the object's display name. That one
// call is redirected to HookGetName, which appends the marker when the game's own "does this
// respawn?" function says no. The location reset uses the same function to decide what to empty.
//
// The code is found by pattern, so it survives updates that only move it around. If it does not
// match exactly once, nothing is changed.

#pragma once
#include "common.h"
#include "symbol.h"

namespace containermarker {

constexpr Logger Log{ "ContainerMarker" };

using GetName_t = const char*(__fastcall*)(void* ref);
using Predicate_t = bool(__fastcall*)(void* ref);
GetName_t g_getName = nullptr;      // display name of an object in the world
Predicate_t g_respawns = nullptr;   // true if a location reset empties and refills it
Predicate_t g_isCreated = nullptr;  // true if it was created during play; a forced reset can remove those

constexpr uint8_t kTypeContainer = 0x1C;
char g_mark[symbol::kSize] = " \xE2\x80\xA2";  // what is added to the name

bool IsSafeContainer(void* ref) {
    auto* base = *reinterpret_cast<uint8_t**>(static_cast<uint8_t*>(ref) + 0x40);
    return base && base[0x1A] == kTypeContainer && !g_isCreated(ref) && !g_respawns(ref);
}

const char* __fastcall HookGetName(void* ref) {
    const char* name = g_getName(ref);
    if (!name || !*name || !IsSafeContainer(ref)) return name;
    // The game appends this to a 260 byte buffer that may already hold the owner's name.
    static thread_local char marked[128];
    const size_t len = strlen(name), extra = strlen(g_mark) + 1;
    if (len + extra > sizeof(marked)) return name;
    memcpy(marked, name, len);
    memcpy(marked + len, g_mark, extra);
    return marked;
}

// ---------------------------------------------------------------- finding the code

template <size_t N>
bool Matches(const uint8_t* p, const int (&pat)[N]) {  // -1 matches any byte
    size_t i = 0;
    while (i < N && (pat[i] < 0 || p[i] == pat[i])) ++i;
    return i == N;
}

// Returns the only match in the game's code, or null.
template <size_t N>
uint8_t* FindUnique(uint8_t* base, const int (&pat)[N], const char* what) {
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    auto* sec = IMAGE_FIRST_SECTION(nt);
    uint8_t* hit = nullptr;
    int matches = 0;
    for (WORD s = 0; s < nt->FileHeader.NumberOfSections; ++s, ++sec) {
        constexpr DWORD code = IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_CNT_CODE;
        if ((sec->Characteristics & code) != code) continue;
        uint8_t* end = base + sec->VirtualAddress + sec->Misc.VirtualSize;
        for (uint8_t* p = base + sec->VirtualAddress; p + N <= end; ++p)
            if (Matches(p, pat)) { hit = p; ++matches; }
    }
    if (matches != 1) {
        Log("%s: %d matches, expected 1", what, matches);
        return nullptr;
    }
    Log("%s found at +%llX", what, static_cast<unsigned long long>(hit - base));
    return hit;
}

// Returns the call that fetches a container's name, or null.
uint8_t* FindNameCall(uint8_t* base) {
    static const int pat[] = {
        0x48,0x8B,0x84,0x24,0x70,0x01,0x00,0x00,  // mov rax, [container type]
        0x0F,0xBE,0x88,0xB9,0x00,0x00,0x00,       // movsx ecx, byte ptr [rax+0B9h]  ; flags
        0xC1,0xE9,0x02, 0xF6,0xC1,0x01,           // "show owner"?
        0x74,0x37, 0x4D,0x85,0xFF, 0x74,0x32,     // skip if not, or if there is no owner
        0x49,0x8B,0xCF, 0xE8,-1,-1,-1,-1,         // call GetOwnerName
        0x4C,0x8B,0xC0, 0x48,0x8D,0x4C,0x24,0x30, 0xBA,0x04,0x01,0x00,0x00,
        0xFF,0x15,-1,-1,-1,-1,                    // strcpy_s(text, 260, ownerName)
        0x4C,0x8D,0x05,-1,-1,-1,-1, 0xBA,0x04,0x01,0x00,0x00, 0x48,0x8D,0x4C,0x24,0x30,
        0xFF,0x15,-1,-1,-1,-1,                    // strcat_s(text, 260, "'s ")
        0x48,0x8B,0xCB, 0xE8,-1,-1,-1,-1,         // call GetName(ref)               ; <-- redirected
        0x4C,0x8B,0xC0, 0x48,0x8D,0x4C,0x24,0x30, 0xBA,0x04,0x01,0x00,0x00,
        0xFF,0x15,-1,-1,-1,-1 };                  // strcat_s(text, 260, name)
    static_assert(sizeof(pat) / sizeof(pat[0]) == 105, "the offset below depends on this layout");
    uint8_t* hit = FindUnique(base, pat, "Container name code");
    return hit ? hit + 81 : nullptr;
}

// Finds the game's "does this respawn?" function and checks every instruction of it, which also
// confirms each offset IsSafeContainer relies on.
bool FindPredicates(uint8_t* base) {
    static const int respawns[] = {
        0x40,0x53, 0x48,0x83,0xEC,0x20, 0x48,0x8B,0xD9,
        0xE8,-1,-1,-1,-1, 0x84,0xC0, 0x75,0x41,   // created during play: no
        0x48,0x8B,0x43,0x40, 0x0F,0xB6,0x50,0x1A, // type of the base object
        0x80,0xFA,0x1C, 0x74,0x23,                // container
        0x80,0xFA,0x2B, 0x74,0x10,                // character
        0x8B,0x43,0x10, 0xC1,0xE8,0x1E, 0xF6,0xD0, 0x24,0x01, 0x48,0x83,0xC4,0x20,0x5B,0xC3,
        0x8B,0x40,0x38, 0xC1,0xE8,0x03, 0x24,0x01, 0x48,0x83,0xC4,0x20,0x5B,0xC3,
        0x0F,0xBE,0x80,0xB9,0x00,0x00,0x00, 0xD1,0xE8, 0x24,0x01, 0x48,0x83,0xC4,0x20,0x5B,0xC3,  // container flag 2
        0x32,0xC0, 0x48,0x83,0xC4,0x20,0x5B,0xC3 };
    static const int isCreated[] = { 0x8B,0x51,0x14, 0x48,0x8B,0x0D,-1,-1,-1,-1, 0xE9,-1,-1,-1,-1 };
    static const int isCreatedId[] = { 0x81,0xFA,0x00,0x00,0x00,0xFF, 0x0F,0x93,0xC0, 0xC3 };  // id >= FF000000h

    uint8_t* hit = FindUnique(base, respawns, "Respawn check");
    if (!hit) return false;
    uint8_t* created = RipTarget(hit + 10);
    if (!Matches(created, isCreated) || !Matches(RipTarget(created + 11), isCreatedId)) {
        Log("Respawn check: a function it calls has changed");
        return false;
    }
    g_respawns = reinterpret_cast<Predicate_t>(hit);
    g_isCreated = reinterpret_cast<Predicate_t>(created);
    return true;
}

bool Install(uint8_t* base) {
    uint8_t* call = FindNameCall(base);
    if (!call || !FindPredicates(base)) return false;
    if (!InsideImage(base, RipTarget(call + 1))) {
        Log("Another mod already changes container names");
        return false;
    }

    uint8_t* stub = AllocNear(call, 16);
    if (!stub) {
        Log("No memory available near the game code");
        return false;
    }
    static const uint8_t jmp[] = { 0xFF,0x25,0,0,0,0 };  // jmp [rip+0], followed by the address
    void* hook = reinterpret_cast<void*>(&HookGetName);
    memcpy(stub, jmp, 6);
    memcpy(stub + 6, &hook, 8);
    DWORD old;
    VirtualProtect(stub, 16, PAGE_EXECUTE_READ, &old);
    FlushInstructionCache(GetCurrentProcess(), stub, 16);

    g_getName = reinterpret_cast<GetName_t>(RipTarget(call + 1));
    const int32_t rel = static_cast<int32_t>(stub - (call + 5));
    if (!VirtualProtect(call + 1, 4, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(call + 1, &rel, 4);
    VirtualProtect(call + 1, 4, old, &old);
    FlushInstructionCache(GetCurrentProcess(), call, 5);
    return true;
}

void Start(uint8_t* base) {
    symbol::Read(L"ContainerMarker", true, g_mark, Log);
    if (Install(base)) Log("ACTIVE: containers that never respawn are marked with%s", g_mark);
    else Log("DISABLED: this game version is not recognised, or another mod changed the same code");
}

}  // namespace containermarker
