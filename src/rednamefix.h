// Things in a container that you may empty freely no longer have a red name.
//
// The game decides twice, and differently. Whether taking is stealing is decided once for the whole container, which
// has no value itself, so where friends may help themselves the answer is "no". The colour is decided for each thing,
// and compares its own price with the little that friends may take. Everything dearer than that becomes red, although
// taking it is no crime and leaves no "stolen" mark.
//
// A thing that has no owner itself counts as the container's owner's when the list picks the colour. In a window where
// nothing counts as stolen, it now counts as yours instead. Only the colour is picked with this.
#pragma once
#include "find.h"

namespace rednamefix {

constexpr Logger Log{ "RedNameFix" };

constexpr int kFree = 0;         // the kind of window in which taking is no theft; 1 steal, 2 pickpocket, 3 trade
constexpr size_t kBase = 0x40;   // of a character: who it is, which is what owners are compared with

struct Game {
    void*(__fastcall* ownerOf)(void* container);
    const int* window;  // its kind
    void** player;
} g_game{};

void* __fastcall HookOwnerOf(void* container) {
    void* player = *g_game.player;
    if (*g_game.window != kFree || !player) return g_game.ownerOf(container);
    return At<void*>(player, kBase);
}

// Null on success, otherwise what was not found.
const char* FindGame(uint8_t* base, CallHook& hook) {
    // For each thing in the list: its price and its own owner, or else the container's. May the player take that?
    uint8_t* list = FindCode(base, "48 8B 0F E8 ?? ?? ?? ?? 8B C8 E8 ?? ?? ?? ?? 84 C0 74 65 48 8B 07 48 8B 48 08 E8 ?? ?? ?? ?? 8B F0 "
        "48 8B 0F 48 8B 51 08 48 8B 4A 08 48 85 C9 74 12 48 8B 09 48 85 C9 74 0A E8 ?? ?? ?? ?? 48 85 C0 75 1D 49 8B C7 80 7B 1A 3E "
        "48 0F 44 C3 48 85 C0 74 05 48 8B C3 EB 08 48 8B CB E8 ?? ?? ?? ?? 44 8B C6 48 8B D0 48 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? "
        "84 C0 40 0F 94 C6");
    if (!list || !Pattern("4C 8D 05").Matches(list + 0xA0)) return "the list of a container";
    const uint8_t* name = Rip(list + 0xA3);
    if (!InsideImage(base, name) || strcmp(reinterpret_cast<const char*>(name), "isStealing") != 0) return "the colour of a name";
    uint8_t* owner = Rip(list + 0x5C);
    uint8_t* allowed = Rip(list + 0x6E);
    if (!InsideImage(base, owner) || !Pattern("40 57 48 83 EC 30 48 C7 44 24 20 FE FF FF FF 48 89 5C 24 50 48 89 74 24 58 48 8B F1 "
            "48 83 C1 70 E8 ?? ?? ?? ?? 48 8B F8 33 D2 80 7E 1A 3E").Matches(owner)) return "who owns a container";
    // The answer is yes at once if the owner is the player.
    if (!InsideImage(base, allowed) || !Pattern("40 53 56 41 56 41 57 48 83 EC 28 32 DB 45 8B F8 48 8B F2 4C 8B F1 48 85 D2 0F 84 36 01 00 00 "
            "48 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 3B F0 75 0D B0 01").Matches(allowed) ||
        !Pattern("48 8B 41 40 C3").Matches(Rip(allowed + 0x27))) return "what friends may take";
    // Where a window opens, its kind becomes 1 if the player may not take from the container.
    uint8_t* open = FindCode(base, "89 2D ?? ?? ?? ?? 85 ED 75 37 33 C0 80 7F 1A 3E 48 0F 44 C7 48 85 C0 75 28 45 33 C9 45 0F B6 C6 "
        "48 8B 15 ?? ?? ?? ?? 48 8B CF E8 ?? ?? ?? ?? 8B 0D ?? ?? ?? ?? 84 C0 41 0F 44 CE 89 0D");
    if (!open) return "opening a container";
    uint8_t *player = Rip(list + 0x69), *window = Rip(open + 2);
    if (!InsideImage(base, player) || !InsideImage(base, window) || Rip(open + 0x23) != player || Rip(open + 0x31) != window ||
        Rip(open + 0x3D) != window) return "the kind of window";
    g_game = { reinterpret_cast<decltype(Game::ownerOf)>(owner), reinterpret_cast<const int*>(window), reinterpret_cast<void**>(player) };
    hook = { list + 0x5B, reinterpret_cast<void*>(&HookOwnerOf) };
    return nullptr;
}

bool Install(CallHook& hook) { return hook.Prepare() && hook.Apply(); }

void Start(uint8_t* base) {
    CallHook hook;
    if (const char* missing = FindGame(base, hook)) return Log("DISABLED: not recognised in this game version, or changed by another mod: %s", missing);
    if (!Install(hook)) return Log("DISABLED: could not change the game's code");
    Log("ACTIVE: names are red only where taking the item is stealing");
}

}  // namespace rednamefix
