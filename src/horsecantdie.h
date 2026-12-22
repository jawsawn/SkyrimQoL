// Your horse can't die: at zero health it goes down and gets up again, like the characters a quest needs.
//
// The game calls those "essential". It works out again and again, on every update and before every hit that
// could kill, whether a character is, from the game's data files and quests. This adds "yes" to that answer for
// the last horse you rode. The horse's data is not changed, and the game overwrites the answer the next time it
// asks, so a horse goes back to normal when you ride another one or remove the DLL.
#pragma once
#include "horse.h"

namespace horsecantdie {

constexpr Logger Log{ "HorseCantDie" };

void(__fastcall* g_refresh)(void* actor) = nullptr;

void __fastcall HookRefresh(void* actor) {
    g_refresh(actor);
    static void *volatile current = nullptr, *volatile previous = nullptr;  // the horses this was done for
    const uint32_t life = horse::Life(actor);
    // Not for a horse that is dead or raised from the dead. A summoned one must be able to go away.
    if (life == horse::kDying || life == horse::kDead || life == horse::kRaised || life == horse::kRecycled) return;
    if (At<uint32_t>(actor, horse::kFlags) & (horse::kEssential | horse::kSummoned)) return;
    if (actor == horse::Last()) {
        if (current != actor) {
            Log("Your horse can't die (%08X)", At<uint32_t>(actor, horse::kFormId));
            previous = current;
            current = actor;
        }
    } else if ((actor != current && actor != previous) || life != horse::kDown) {
        return;  // but riding another horse must not kill one that is still down
    }
    At<uint32_t>(actor, horse::kFlags) |= horse::kEssential;
}

struct Places { CallHook onHit, onUpdate; };

const char* FindGame(uint8_t* base, Places& places) {  // returns null, or what could not be recognised
    if (!horse::Find(base)) return "the last horse you rode";
    uint8_t* hit = FindCode(base, "4C 3B 3D ?? ?? ?? ?? 0F 85 ?? ?? 00 00 49 8B CF E8 ?? ?? ?? ?? "
        "41 81 A7 04 02 00 00 FF BF FF FF 41 81 A7 CC 00 00 00 FF DF FF FF");
    uint8_t* update = FindCode(base, "44 38 B8 37 01 00 00 75 ?? 48 8B CF E8 ?? ?? ?? ?? 48 8B 8F F8 00 00 00 E8 ?? ?? ?? ?? 48 85 C0 74 26");
    if (!hit || !update) return "losing health";
    uint8_t* refresh = Rip(hit + 0x11);
    if (refresh != Rip(update + 0xD) || !Pattern("48 89 5C 24 10 48 89 6C 24 18 57 48 83 EC 20 8B 81 C8 00 00 00").Matches(refresh) ||
        !Pattern("8B 95 04 02 00 00 8B CA 0F BA EA 12 0F BA F1 12").Matches(refresh + 0x85)) return "who can die";
    // The game's "is summoned" and "is essential" conditions confirm the two flags used above.
    if (!FindCode(base, "48 85 C0 74 1E F6 80 06 02 00 00 01 74 15") ||
        !FindCode(base, "8B 81 04 02 00 00 8B C8 C1 E9 12 80 E1 01 75 0A 84 D2 74 06 C1 E8 13 24 01 C3 0F B6 C1 C3")) return "the flags of a character";
    g_refresh = reinterpret_cast<decltype(g_refresh)>(refresh);
    places = { { hit + 0x10, reinterpret_cast<void*>(&HookRefresh) }, { update + 0xC, reinterpret_cast<void*>(&HookRefresh) } };
    return nullptr;
}

bool Install(Places& p) { return p.onHit.Prepare() && p.onUpdate.Prepare() && p.onHit.Apply() && p.onUpdate.Apply(); }

void Start(uint8_t* base) {
    Places places;
    if (const char* missing = FindGame(base, places))
        Log("DISABLED: this game version is not recognised, or another mod changed the same code (%s)", missing);
    else if (!Install(places)) Log("DISABLED: could not change the game code");
    else Log("ACTIVE: your horse goes down instead of dying");
}

}  // namespace horsecantdie
