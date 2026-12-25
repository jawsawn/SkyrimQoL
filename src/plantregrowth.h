// Lets plants that have grown back stay that way after saving and loading.
//
// Picking a plant marks it and notes "picked" for the save file. When it grows back, the game takes away the mark but
// forgets the note, so after loading the plant is bare again. Here the note goes away as well.
#pragma once
#include "find.h"

namespace plantregrowth {

constexpr Logger Log{ "PlantRegrowth" };

constexpr uint32_t kPicked = 0x200000;  // the note for the save file
constexpr size_t kForgetChange = 0x0B;  // in the function table of a thing in the world

void(__fastcall* g_setPicked)(void* plant, bool picked) = nullptr;

void __fastcall HookGrowBack(void* plant, bool picked) {
    g_setPicked(plant, picked);
    if (!picked) reinterpret_cast<void(__fastcall*)(void*, uint32_t)>(At<void**>(plant, 0)[kForgetChange])(plant, kPicked);
}

// Null on success, otherwise what was not found.
const char* FindGame(uint8_t* base, CallHook& hook) {
    // Picking: notes the change (0x200000), then sets the mark.
    uint8_t* pick = FindCode(base, "49 8B 06 BA 00 00 20 00 49 8B CE FF 50 50 B2 01 49 8B CE E8 ?? ?? ?? ?? 49 8B 06 49 8B CE FF 90 80 03 00 00");
    // Growing back: trees and plants (types 26h and 27h) only lose the mark.
    uint8_t* grow = FindCode(base, "0F B6 50 1A 80 FA 1C 0F 84 ?? ?? ?? ?? 80 FA 1D 74 ?? 80 EA 26 80 FA 01 77 0C 33 D2 E8 ?? ?? ?? ?? E9");
    if (!pick || !grow) return "picking and growing back";
    uint8_t* mark = Rip(pick + 20);
    const Pattern setMark("44 8B 41 10 41 8B C0 0F BA F0 0D 41 0F BA E8 0D 84 D2 44 0F 44 C0 44 89 41 10 C3");
    if (!InsideImage(base, mark) || !setMark.Matches(mark) || Rip(grow + 29) != mark) return "the mark of a picked plant";
    void** table = FindFunctionTable(base, ".?AVTESObjectREFR@@");
    const Pattern forget("48 8B C1 48 8B 0D ?? ?? ?? ?? 48 85 C9 74 0B 44 8B C2 48 8B D0 E9 ?? ?? ?? ?? C3");
    if (!table || (InsideImage(base, static_cast<uint8_t*>(table[kForgetChange])) &&
        !forget.Matches(static_cast<uint8_t*>(table[kForgetChange])))) return "forgetting a change";
    g_setPicked = reinterpret_cast<decltype(g_setPicked)>(mark);
    hook = { grow + 28, reinterpret_cast<void*>(&HookGrowBack) };
    return hook.Prepare() ? nullptr : "no memory near the game";
}

bool Install(const CallHook& hook) { return hook.Apply(); }

void Start(uint8_t* base) {
    CallHook hook;
    const char* missing = FindGame(base, hook);
    if (!missing && !Install(hook)) missing = "could not be changed";
    if (missing) Log("DISABLED: not recognised in this game version, or changed by another mod: %s", missing);
    else Log("ACTIVE: plants that grew back stay that way after loading");
}

}  // namespace plantregrowth
