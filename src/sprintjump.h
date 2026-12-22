// Lets the player jump while sprinting.
//
// The game's jump button handler ends with two separate sprint checks:
//     call IsSprintAnimating    ; animation variable iSyncSprintState > 0
//     test al, al
//     jne  done                 ; ignore the button   <-- replaced with two NOPs
//     mov  edx, 100h            ; movement flag "sprinting"
//     call HasMovementFlag
//     test al, al
//     jne  done                 ; ignore the button   <-- replaced with two NOPs
//     jmp  Jump
//
// The code is found by pattern, so it survives updates that only move it around. If it does not
// match exactly once, nothing is changed.

#pragma once
#include "common.h"

namespace sprintjump {

constexpr Logger Log{ "SprintJump" };

constexpr size_t kAnimCheckJne = 14, kFlagCheckJne = 42;  // offsets into the pattern below

// Returns the start of the two sprint checks in the jump button handler, or null.
uint8_t* FindSprintChecks(uint8_t* base) {
    static const int pat[] = {
        0x48,0x8B,0x0D,-1,-1,-1,-1,               // mov rcx, [player]
        0xE8,-1,-1,-1,-1,                         // call IsSprintAnimating
        0x84,0xC0,                                // test al, al
        0x75,0x2D,                                // jne done
        0x48,0x8B,0x0D,-1,-1,-1,-1,               // mov rcx, [player]
        0xBA,0x00,0x01,0x00,0x00,                 // mov edx, 100h
        0x48,0x81,0xC1,0xC0,0x00,0x00,0x00,       // add rcx, 0C0h
        0xE8,-1,-1,-1,-1,                         // call HasMovementFlag
        0x84,0xC0,                                // test al, al
        0x75,0x11,                                // jne done
        0x48,0x8B,0x0D,-1,-1,-1,-1,               // mov rcx, [player]
        0x48,0x83,0xC4,0x20,0x5B,                 // add rsp, 20h / pop rbx
        0xE9,-1,-1,-1,-1,                         // jmp Jump
        0x48,0x83,0xC4,0x20,0x5B,0xC3 };          // done: add rsp, 20h / pop rbx / ret
    constexpr size_t n = sizeof(pat) / sizeof(pat[0]);

    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    auto* sec = IMAGE_FIRST_SECTION(nt);
    uint8_t* hit = nullptr;
    int matches = 0;
    for (WORD s = 0; s < nt->FileHeader.NumberOfSections; ++s, ++sec) {
        constexpr DWORD code = IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_CNT_CODE;
        if ((sec->Characteristics & code) != code) continue;
        uint8_t* end = base + sec->VirtualAddress + sec->Misc.VirtualSize;
        for (uint8_t* p = base + sec->VirtualAddress; p + n <= end; ++p) {
            size_t i = 0;
            while (i < n && (pat[i] < 0 || p[i] == pat[i])) ++i;
            if (i == n) { hit = p; ++matches; }
        }
    }
    if (matches != 1) {
        Log("Sprint checks: %d matches, expected 1", matches);
        return nullptr;
    }

    // Both called functions must be the ones we know: one reads an integer animation variable and
    // returns whether it is above zero, the other tests movement flags.
    static const uint8_t animStart[] = { 0x40,0x53,0x48,0x83,0xEC,0x20,0x48,0x8B,0xD9, 0xC7,0x44,0x24,0x30,0,0,0,0, 0xE8 };
    static const uint8_t animEnd[] = { 0x41,0xFF,0x91,0x88,0,0,0, 0x83,0x7C,0x24,0x30,0x00, 0x0F,0x9F,0xC0, 0x48,0x83,0xC4,0x20,0x5B,0xC3 };
    static const uint8_t hasFlag[] = { 0x8B,0x41,0x08, 0x44,0x0F,0xB7,0xC2, 0x41,0x23,0xC0, 0x25,0xFF,0x3F,0x00,0x00,
        0x41,0x3B,0xC0, 0x0F,0x94,0xC0, 0xC3 };
    uint8_t* anim = RipTarget(hit + 8);
    if (memcmp(anim, animStart, sizeof(animStart)) != 0 || memcmp(anim + 0x2A, animEnd, sizeof(animEnd)) != 0 ||
        memcmp(RipTarget(hit + 36), hasFlag, sizeof(hasFlag)) != 0) {
        Log("Sprint checks: a function they call has changed");
        return nullptr;
    }
    Log("Sprint checks found at +%llX", static_cast<unsigned long long>(hit - base));
    return hit;
}

bool RemoveSprintChecks(uint8_t* base) {
    uint8_t* code = FindSprintChecks(base);
    if (!code) return false;
    constexpr size_t size = kFlagCheckJne + 2;
    DWORD old;
    if (!VirtualProtect(code, size, PAGE_EXECUTE_READWRITE, &old)) return false;
    memset(code + kAnimCheckJne, 0x90, 2);
    memset(code + kFlagCheckJne, 0x90, 2);
    VirtualProtect(code, size, old, &old);
    FlushInstructionCache(GetCurrentProcess(), code, size);
    return true;
}

void Start(uint8_t* base) {
    if (RemoveSprintChecks(base)) Log("ACTIVE: you can jump while sprinting");
    else Log("DISABLED: this game version is not recognised, or another mod changed the same code");
}

}  // namespace sprintjump
