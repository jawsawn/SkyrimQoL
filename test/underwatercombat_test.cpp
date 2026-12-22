// Runs underwater combat on the real SkyrimSE.exe code with a fake player.
// Real game code: drawing and putting away weapons, starting and stopping to swim, the checks before each
// action, the "is swimming" condition, and picking an animation. The animation files themselves are
// replaced by a small stand-in with the rules found in the game's data: swimming starts and stops with the
// events SwimStart and SwimStop, attacks need "is not swimming", and nothing else works in the swim state.
// The addresses are for game version 1.7.104.0; the DLL itself does not use them.
#include "image.h"
#include "../src/underwatercombat.h"
using namespace underwatercombat;
#include <string>
#include <thread>

struct Actor {
    uint8_t data[0x1000];
    void* table[0x200];
    bool swimState;
    ULONGLONG busyUntil;
    std::string events;
};
static Actor g_you, g_npc;
static uint8_t g_nord[0x200], g_wolf[0x200], g_crab[0x200], g_forms[0x100][0x40], g_controls[0x400];
static void* g_graphTable[0x40];
static bool g_inWater, g_otherThreadSwims, g_otherActorSwims;
static std::string g_event;

enum : int { kDraw = 0x43, kPutAway = 0x44, kAttack = 0x35, kLand = 0x3A };
static Actor& Of(void* a) { return a == g_npc.data ? g_npc : g_you; }
static bool ConditionSwimming(void* actor) {
    double result = 0;
    Real<bool(void*, void*, void*, double*)>(0x3367A0)(actor, nullptr, nullptr, &result);
    return result != 0;
}

// The stand-in for the animation files.
static void* PickAnimation(void*, void* action) {
    void* actor = At<void*>(action, 8);
    const int kind = static_cast<int>((static_cast<uint8_t*>(At<void*>(action, 0x18)) - g_forms[0]) / sizeof(g_forms[0]));
    const bool swims = ConditionSwimming(actor);
    std::thread([&] { g_otherThreadSwims = ConditionSwimming(actor); }).join();
    g_otherActorSwims = ConditionSwimming(actor == g_you.data ? g_npc.data : g_you.data);
    g_event = kind == kSwimStateChange ? (swims ? "SwimStart" : "SwimStop") : kind == kAttack ? (swims ? "" : "Attack") :
        kind == kLand ? (swims ? "SwimStart" : "JumpLand") : kind == kDraw ? "Draw" : kind == kPutAway ? "PutAway" : "";
    return g_event.empty() ? nullptr : g_forms[0];
}
static bool SendEvent(void*, void* action) {
    Actor& a = Of(At<void*>(action, 8));
    const ULONGLONG now = GetTickCount64();
    bool ok = true;
    if (g_event == "SwimStart") a.swimState = true;
    else if (g_event == "SwimStop") { ok = a.swimState; if (ok) a.busyUntil = now + 200; a.swimState = false; }
    else ok = !a.swimState && now >= a.busyUntil;
    a.events += (a.events.empty() ? "" : " ") + g_event + (ok ? "" : "(ignored)");
    return ok;
}

static bool Yes() { return true; }
static bool No() { return false; }
static void Nothing() {}

static bool Act(void* actor, int kind) {  // what the game does to perform an action
    alignas(16) uint8_t action[0x60] = {};
    Real<void(void*, int, void*, void*, void*)>(0x1F3A20)(action, 2, actor, g_forms[kind], nullptr);
    const bool ok = Real<bool(void*)>(0x78DB80)(action);
    Real<void(void*)>(0x1F3900)(action);
    return ok;
}
static bool DoAction(void* controls, int kind, int) { return controls == g_controls && Act(g_you.data, kind); }

static void* g_drawFunction;  // the game's own
static void Draw(Actor& a, bool draw) {
    void* fn = &a == &g_you ? player::FunctionTable(g_base)[0xA6] : g_drawFunction;
    reinterpret_cast<void(__fastcall*)(void*, bool)>(fn)(a.data, draw);
}
static uint32_t State(Actor& a) { return player::WeaponState(a.data); }
static void SetState(Actor& a, uint32_t s) { At<uint32_t>(a.data, 0xCC) = s << 5; }

// The parts of the game's own player update that matter here.
static void Update(void* self, float) {
    Real<bool(void*, bool)>(0x6AE890)(self, g_inWater);
    if (const uint32_t s = player::WeaponState(self); s == 1 || s == 4) Draw(g_you, s == 1);
}
static void** g_slots;
static void Frame() { reinterpret_cast<void(__fastcall*)(void*, float)>(g_slots[0xAD])(g_you.data, 0.016f); }

static void Reset(uint8_t* race) {
    for (Actor* a : { &g_you, &g_npc }) {
        memset(a->data, 0, sizeof(a->data));
        for (void*& f : a->table) f = reinterpret_cast<void*>(&No);
        At<void*>(a->data, 0) = a->table;
        At<uint8_t>(a->data, 0x1A) = 0x3E;
        At<int>(a->data, 0x28) = 100;
        At<void*>(a->data, 0x38) = g_graphTable;
        At<void*>(a->data, 0x1F8) = a == &g_you ? race : g_nord;
        a->swimState = false;
        a->busyUntil = 0;
        a->events.clear();
    }
    g_inWater = false;
    Frame(); Frame();
    g_you.events.clear();
}
static std::string Events() { std::string e = g_you.events; g_you.events.clear(); return e; }

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: underwatercombat_test <SkyrimSE.exe>"), 2;
    g_threadData[0] = 0;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    At<uint32_t>(g_nord, 0x108) = 0x50A08943;  // race flags from the game's data files
    At<uint32_t>(g_wolf, 0x108) = 0x08288940;
    At<uint32_t>(g_crab, 0x108) = 0x00100158;
    for (void*& f : g_graphTable) f = reinterpret_cast<void*>(&No);
    for (int i = 0; i < 0x80; ++i) {
        At<void*>(g_base, 0x219D180 + 0x20 + 8 * i) = g_forms[i];
        g_base[0x219D180 + 0xBC0 + i] = 1;
    }
    At<void*>(g_base, 0x3230778) = At<void*>(g_base, 0x31DF300) = g_you.data;
    At<void*>(g_base, 0x31A5698) = g_controls;
    g_slots = player::FunctionTable(g_base);
    g_drawFunction = g_slots[0xA6];

    puts("Finding the game code");
    const char* missing = FindGame(g_base);
    if (missing) return printf("        not found: %s\nFAILED\n", missing), 1;
    Check(reinterpret_cast<uint8_t*>(g_game.doAction) == g_base + 0x7AE440 && reinterpret_cast<uint8_t*>(g_game.pickAnimation) == g_base + 0x3B9040 &&
        reinterpret_cast<uint8_t*>(g_game.controls) == g_base + 0x31A5698 && reinterpret_cast<uint8_t*>(g_game.player) == g_base + 0x31DF300, "at the expected addresses");
    void* const update = g_slots[0xAD];

    Stub(0x3B9040, &PickAnimation);
    Stub(0x54FAC0, &SendEvent);
    Stub(0x7AE440, &DoAction);
    Stub(0x687C20, &No);
    Stub(0x552EB0, &Yes);
    Stub(0x54F980, &Nothing);
    Stub(0x7D7AC0, &Yes);
    Stub(0x6E2110, &Yes);
    Stub(0x6E2250, &Nothing);
    Stub(0x1F3B80, &No);

    puts("The game without the mod (so the test shows the real problem)");
    g_slots[0xAD] = reinterpret_cast<void*>(&Update);
    Reset(g_nord);
    Check(Act(g_you.data, kAttack) && (Draw(g_you, true), State(g_you) == 2) && Events() == "Attack Draw", "on land: attacks and drawing work");
    Reset(g_nord); g_inWater = true; Frame();
    Check(Events() == "SwimStart" && ConditionSwimming(g_you.data), "in water: swim animation");
    Draw(g_you, true);
    Check(State(g_you) == 0 && Events().empty(), "in water: drawing is refused");
    Check(!Act(g_you.data, kAttack) && Events().empty(), "in water: attacking is refused");
    g_slots[0xAD] = update;

    puts("With the mod");
    Check(Install(g_base), "installed");
    Stub(0x745200, &Update);  // only now, because the mod recognises the original
    Reset(g_nord);
    Check(Act(g_you.data, kAttack) && (Draw(g_you, true), State(g_you) == 2) && Events() == "Attack Draw", "on land: unchanged");

    Reset(g_nord); g_inWater = true; Frame(); Frame();
    Check(Events() == "SwimStart" && State(g_you) == 0, "into the water with the weapon away: normal swimming");
    Draw(g_you, true); Draw(g_you, true); Frame();
    Check(Events() == "SwimStop" && State(g_you) == 0, "ready weapon: the swim animation ends first");
    Sleep(kLeaveSwim + 30); Frame(); Frame();
    Check(Events() == "Draw" && State(g_you) == 2, "then the weapon comes out, once");
    SetState(g_you, 3); Frame();
    Check(Act(g_you.data, kAttack) && Events() == "Attack", "attacking works in the water");
    Check(ConditionSwimming(g_you.data), "quests and effects still see a swimming player");
    Act(g_you.data, kAttack);
    Check(g_otherThreadSwims, "even at the moment an animation is picked, on another thread");
    Events();
    Draw(g_you, false);
    Check(State(g_you) == 5 && Events() == "PutAway", "putting the weapon away works too");
    Frame();
    Check(Events().empty(), "no swim animation while it is being put away");
    SetState(g_you, 0); Frame(); Frame();
    Check(Events() == "SwimStart", "then the swim animation returns");
    g_inWater = false; Frame(); Frame();
    Check(Events() == "SwimStop" && !ConditionSwimming(g_you.data), "out of the water: normal again");

    Reset(g_nord); SetState(g_you, 3); Frame(); g_inWater = true; Frame(); Frame();
    Check(Events().find("SwimStart") == std::string::npos && Act(g_you.data, kAttack) && Events() == "Attack", "walking in with the weapon out: you can go on fighting");
    Act(g_you.data, kLand);
    Check(Events() == "JumpLand", "jumping in with the weapon out: also no swim animation");
    g_inWater = false; Frame(); Frame();
    Check(Act(g_you.data, kAttack) && !g_you.swimState, "and out again");

    puts("Special moments");
    Reset(g_nord); g_inWater = true; Frame(); Draw(g_you, true); Draw(g_you, false); Frame(); Sleep(kLeaveSwim + 30); Frame(); Frame();
    Check(State(g_you) == 0 && g_you.swimState, "changing your mind right away: back to swimming, nothing drawn");
    Reset(g_nord); g_inWater = true; Frame(); Draw(g_you, true); g_you.busyUntil = 0; g_inWater = false; Frame();
    Check(State(g_you) == 2, "leaving the water right after pressing ready: drawn at once");
    Reset(g_nord); g_inWater = true; Frame(); SetState(g_you, 1); Frame(); Sleep(kLeaveSwim + 30); Frame();
    Check(State(g_you) == 2, "drawn by the game itself, for example by a script");
    Reset(g_nord); g_inWater = true; Frame(); Draw(g_you, true); g_you.busyUntil = GetTickCount64() + 5000; Sleep(kLeaveSwim + 30); Frame(); Frame();
    Check(State(g_you) == 0 && Events().find("SwimStart", 10) != std::string::npos, "if drawing fails anyway: back to swimming, not stuck");

    puts("Everyone else");
    Reset(g_wolf); g_inWater = true; Frame(); Events(); Draw(g_you, true); SetState(g_you, 3); Frame(); Frame();
    Check(!Act(g_you.data, kAttack) && Events().empty() && g_you.swimState, "werewolf: as in the original game");
    Reset(g_nord); SetState(g_you, 3); Frame(); g_inWater = true; Frame();
    At<uint32_t>(g_npc.data, 0xC8) = 0x400;
    Draw(g_npc, true);
    Check(State(g_npc) == 0 && !Act(g_npc.data, kAttack), "other people: as in the original game");
    Act(g_you.data, kAttack);
    Check(g_otherActorSwims, "others still count as swimming while you attack");
    At<void*>(g_npc.data, 0x1F8) = g_crab;
    Draw(g_npc, true);
    Check(State(g_npc) == 2, "mudcrabs can still fight in water");
    Check(At<int>(g_you.data, 0x28) == 100 && At<int>(g_npc.data, 0x28) == 100, "no references left behind");
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
