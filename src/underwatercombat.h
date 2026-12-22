// Lets the player use weapons and magic while swimming.
//
// Two things stop the player in the original game:
//   1. Drawing a weapon is refused while swimming. (Only creatures such as mudcrabs are exempt.)
//   2. Every attack animation has the condition "is not swimming", and the swim animation ignores attacks.
//
// This mod exempts the player from 1. For 2, the answer to "is the player swimming?" becomes "no", but only
// while the game picks an animation for the player and only while a weapon, spell or fists are out. The body
// then moves as it does on land. Everything else (breath, swimming speed, water effects, quests, cold water
// in Survival Mode) still sees a swimming player. With the weapon put away, the swim animation returns.
//
// Werewolves and vampire lords are left as they are: their animations are separate.
#pragma once
#include "player.h"

namespace underwatercombat {

constexpr Logger Log{ "UnderwaterCombat" };

struct Game {
    void** player;
    void** controls;
    bool(__fastcall* doAction)(void* controls, int action, int priority);
    void*(__fastcall* pickAnimation)(void* animations, void* action);
    bool(__fastcall* hasFlag)(void* actorState, uint32_t flag);
    bool(__fastcall* mayDraw)(void* actor);
    void(__fastcall* drawWeapon)(void* actor, bool draw);
    void** drawSlot;
    CallHook pickCall, conditionCall, mayDrawCall;
} g_game;

constexpr int kSwimStateChange = 0x2B;  // the game action that starts or stops the swim animation
constexpr ULONGLONG kLeaveSwim = 300;   // ms for the swim animation to end before the weapon comes out

bool g_landPose = false;     // the player uses land animations when in water
ULONGLONG g_drawAt = 0;      // when to draw the weapon, 0 = nothing waiting
DWORD g_pickingThread = 0;   // set while the game picks an animation for the player

bool IsPerson(void* actor) {  // has a normal face; false for werewolf and vampire lord
    void* race = At<void*>(actor, player::kRace);
    return race && (At<uint32_t>(race, player::kRaceFlags) & 2);
}

void ChangePose(bool land) {
    g_landPose = land;
    g_game.doAction(*g_game.controls, kSwimStateChange, 2);  // the same call the game makes
}

void* __fastcall HookPickAnimation(void* animations, void* action) {
    if (!g_landPose || At<void*>(action, 8) != *g_game.player) return g_game.pickAnimation(animations, action);
    const DWORD before = g_pickingThread;
    g_pickingThread = GetCurrentThreadId();
    void* picked = g_game.pickAnimation(animations, action);
    g_pickingThread = before;
    return picked;
}

// Called by the game's "is swimming" condition.
bool __fastcall HookConditionFlag(void* actorState, uint32_t flag) {
    if (g_pickingThread == GetCurrentThreadId() && actorState == static_cast<uint8_t*>(*g_game.player) + player::kActorState) return false;
    return g_game.hasFlag(actorState, flag);
}

// Called when a swimming character wants to draw a weapon.
bool __fastcall HookMayDraw(void* actor) { return (actor == *g_game.player && IsPerson(actor)) || g_game.mayDraw(actor); }

void __fastcall HookDrawWeapon(void* actor, bool draw) {
    if (!draw) g_drawAt = 0;
    else if (player::IsSwimming(actor) && !g_landPose && IsPerson(actor)) {
        ChangePose(true);
        g_drawAt = GetTickCount64() + kLeaveSwim;
        return;
    } else if (g_drawAt) return;  // already on its way
    g_game.drawWeapon(actor, draw);
}

void __fastcall OnUpdate(void* actor) {
    if (g_drawAt && (GetTickCount64() >= g_drawAt || !player::IsSwimming(actor))) {
        g_drawAt = 0;
        g_game.drawWeapon(actor, true);
    }
    const bool land = IsPerson(actor) && (g_drawAt || player::WeaponState(actor) != 0);
    if (land == g_landPose) return;
    if (player::IsSwimming(actor)) ChangePose(land);
    else g_landPose = land;  // ready for when the player enters the water
}

// Fills g_game. Returns null, or what could not be recognised.
const char* FindGame(uint8_t* base) {
    Game g{};
    uint8_t* condition = FindCode(base, "40 53 48 83 EC 20 48 8B C1 49 8B D9 33 C9 49 89 09 48 85 C0 74 2F 80 78 1A 3E 48 0F 44 C8 48 85 C9 74 22 "
        "BA 00 04 00 00 48 81 C1 C0 00 00 00 E8 ?? ?? ?? ?? 84 C0 74 0D 48 B8 00 00 00 00 00 00 F0 3F 48 89 03");
    if (!condition) return "the swimming condition";
    uint8_t* pick = FindCode(base, "40 53 48 83 EC 20 48 8B 42 28 48 8B DA 48 85 C0 74 0D 80 38 00 74 08 B0 01 48 83 C4 20 5B C3 "
        "48 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 85 C0 0F 95 C1 48 85 C0 0F B6 C1 75 07 C7 43 38 FF FF FF FF 48 83 C4 20 5B C3");
    if (!pick) return "picking an animation";
    uint8_t* draw = FindCode(base, "48 8B 5E 18 B9 43 00 00 00 E8 ?? ?? ?? ?? 48 3B D8 75 64 BA 00 04 00 00 48 8D 8F C0 00 00 00 E8 ?? ?? ?? ?? "
        "84 C0 74 0C 48 8B CF E8 ?? ?? ?? ?? 84 C0 74 20 F7 87 C8 00 00 00 00 C0 03 00");
    if (!draw) return "the drawing check";
    uint8_t* change = FindCode(base, "48 3B 3D ?? ?? ?? ?? 75 1A BA 2B 00 00 00 44 8D 42 D7 48 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? E9 ?? ?? ?? ??");
    if (!change) return "starting to swim";
    const uint8_t* drawWeapon = FindCode(base, "40 57 48 81 EC A0 00 00 00 48 C7 44 24 30 FE FF FF FF 48 89 9C 24 B0 00 00 00 0F B6 FA 48 8B D9 "
        "84 D2 74 1D E8 ?? ?? ?? ?? 84 C0 0F 85 98 01 00 00 48 8B CB E8 ?? ?? ?? ?? 84 C0 0F 85 88 01 00 00 8B 8B CC 00 00 00 "
        "8B C1 40 84 FF 0F 84 AD 00 00 00 24 E0 3C 40 0F 84 6D 01 00 00 81 E1 E0 00 00 00 80 F9 60 0F 84 5E 01 00 00 B9 43 00 00 00");
    if (!drawWeapon) return "drawing a weapon";
    // The two small functions behind the checks must be the ones we know.
    uint8_t* hasFlag = Rip(condition + 0x30);
    if (hasFlag != Rip(draw + 0x20) || !Pattern("8B 41 08 44 0F B7 C2 41 23 C0 25 FF 3F 00 00 41 3B C0 0F 94 C0 C3").Matches(hasFlag))
        return "the movement flags";
    uint8_t* mayDraw = Rip(draw + 0x2C);
    if (!Pattern("48 8B 81 F8 01 00 00 8B 88 08 01 00 00 8B C1 C1 E8 06 A8 01 75 03 32 C0 C3 C1 E9 0B F6 D1 80 E1 01 0F B6 C1 C3").Matches(mayDraw))
        return "the race's combat in water setting";
    constexpr size_t kDrawWeapon = 0xA6;
    void** table = player::FunctionTable(base);
    if (!table || !player::SlotIs(base, table, kDrawWeapon, drawWeapon)) return "the player's functions";

    g.player = reinterpret_cast<void**>(Rip(change + 0x3));
    g.controls = reinterpret_cast<void**>(Rip(change + 0x15));
    g.doAction = reinterpret_cast<decltype(g.doAction)>(Rip(change + 0x1A));
    g.pickAnimation = reinterpret_cast<decltype(g.pickAnimation)>(Rip(pick + 0x27));
    g.hasFlag = reinterpret_cast<decltype(g.hasFlag)>(hasFlag);
    g.mayDraw = reinterpret_cast<decltype(g.mayDraw)>(mayDraw);
    g.drawWeapon = reinterpret_cast<decltype(g.drawWeapon)>(table[kDrawWeapon]);
    g.drawSlot = &table[kDrawWeapon];
    g.pickCall = { pick + 0x26, reinterpret_cast<void*>(&HookPickAnimation) };
    g.conditionCall = { condition + 0x2F, reinterpret_cast<void*>(&HookConditionFlag) };
    g.mayDrawCall = { draw + 0x2B, reinterpret_cast<void*>(&HookMayDraw) };
    g_game = g;
    return nullptr;
}

// Each change is harmless without the ones after it, so a failure part way leaves the game as it was.
bool Install(uint8_t* base) {
    return g_game.pickCall.Prepare() && g_game.conditionCall.Prepare() && g_game.mayDrawCall.Prepare() &&
        g_game.pickCall.Apply() && g_game.conditionCall.Apply() && player::OnUpdate(base, &OnUpdate) &&
        SwapSlot(g_game.drawSlot, reinterpret_cast<void*>(&HookDrawWeapon)) && g_game.mayDrawCall.Apply();
}

void Start(uint8_t* base) {
    if (const char* missing = FindGame(base))
        Log("DISABLED: this game version is not recognised, or another mod changed the same code (%s)", missing);
    else if (!Install(base)) Log("DISABLED: could not change the game code");
    else Log("ACTIVE: weapons and magic work while swimming");
}

}  // namespace underwatercombat
