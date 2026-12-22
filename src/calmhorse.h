// Keeps your horse out of fights. It stays where it is and does not chase, attack or run away.
//
// Every fight of every character starts in one function of the game, which can also refuse, for example when a
// ridden horse may not fight. This makes it refuse for the last horse you rode. Nothing about the horse itself
// is changed, so a horse goes back to normal as soon as you ride another one.
//
// Shadowmere is left alone: that horse is meant to fight.
#pragma once
#include "horse.h"

namespace calmhorse {

constexpr Logger Log{ "CalmHorse" };
constexpr uint32_t kShadowmere = 0x09CCD7;  // Skyrim.esm is always loaded first, so the ID is the same for everyone

bool(__fastcall* g_isRidden)(void* actor) = nullptr;
bool(__fastcall* g_mayFightRidden)(void* actor, void* target) = nullptr;
void(__fastcall* g_stopCombat)(void* scripts, uint32_t stack, void* actor) = nullptr;  // the script function

bool g_active = false;  // only once every part is in place

bool IsCalm(void* actor) {
    if (!g_active) return false;
    void* base = At<void*>(actor, horse::kBase);
    return actor == horse::Last() && base && At<uint32_t>(base, horse::kFormId) != kShadowmere;
}

// The game asks "is it ridden, and if so, may it fight anyway?", and does not start the fight if the answer is yes and no.
bool __fastcall HookIsRidden(void* actor) { return g_isRidden(actor) || IsCalm(actor); }
bool __fastcall HookMayFight(void* actor, void* target) {
    if (!IsCalm(actor)) return g_mayFightRidden(actor, target);
    static void* logged = nullptr;
    if (InterlockedExchangePointer(&logged, actor) != actor) Log("Kept your horse out of a fight (%08X)", At<uint32_t>(actor, horse::kFormId));
    return false;
}

// Ends a fight the horse was already in, for example in a save made before this was installed.
void __fastcall OnUpdate(void*) {
    void* mine = horse::Last();
    if (!mine) return;
    void* combat = At<void*>(mine, horse::kCombat);
    constexpr size_t kStopping = 0x40;
    if (combat && !At<bool>(combat, kStopping) && IsCalm(mine)) g_stopCombat(nullptr, 0, mine);
}

struct Places { CallHook isRidden, mayFight; };

const char* FindGame(uint8_t* base, Places& places) {  // returns null, or what could not be recognised
    if (!horse::Find(base)) return "the last horse you rode";
    uint8_t* start = FindCode(base, "48 8B CF E8 ?? ?? ?? ?? 84 C0 74 12 33 D2 48 8B CF E8 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? 00 00 "
        "48 8B CF E8 ?? ?? ?? ?? 0F 57 C9 0F 2E C1 75 31");
    if (!start || !Pattern("8B 81 04 02 00 00 D1 E8 A8 01").Matches(Rip(start + 4) + 0x14)) return "starting a fight";
    uint8_t* stop = FindCode(base, "40 53 48 83 EC 20 49 8B 80 60 01 00 00 49 8B D8 48 85 C0 74 06 C6 40 40 01 EB 15 48 3B 1D ?? ?? ?? ?? "
        "75 0C 49 8B 00 48 8B CB FF 90 28 07 00 00 48 8D 4B 70 48 8B D3 E8");
    if (!stop) return "ending a fight";
    g_isRidden = reinterpret_cast<decltype(g_isRidden)>(Rip(start + 4));
    g_mayFightRidden = reinterpret_cast<decltype(g_mayFightRidden)>(Rip(start + 18));
    g_stopCombat = reinterpret_cast<decltype(g_stopCombat)>(stop);
    places = { { start + 3, reinterpret_cast<void*>(&HookIsRidden) }, { start + 17, reinterpret_cast<void*>(&HookMayFight) } };
    return nullptr;
}

bool Install(uint8_t* base, Places& p) {
    g_active = p.isRidden.Prepare() && p.mayFight.Prepare() && player::OnUpdate(base, &OnUpdate) && p.isRidden.Apply() && p.mayFight.Apply();
    return g_active;
}

void Start(uint8_t* base) {
    Places places;
    if (const char* missing = FindGame(base, places))
        Log("DISABLED: this game version is not recognised, or another mod changed the same code (%s)", missing);
    else if (!Install(base, places)) Log("DISABLED: could not change the game code");
    else Log("ACTIVE: your horse stays out of fights, except Shadowmere");
}

}  // namespace calmhorse
