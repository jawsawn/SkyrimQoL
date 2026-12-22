// Runs the game's own "start a fight" function from the real SkyrimSE.exe with fake characters, up to the point
// where the character gets its fighting behaviour, before and after the change. Also the game's own StopCombat
// script function. Only the parts below them that need a running game are replaced.
// The addresses are for game version 1.7.104.0; the DLL itself does not use them.
#include "image.h"
#include "../src/calmhorse.h"
using namespace calmhorse;

struct Actor { uint8_t data[0x1000]; uint8_t base[0x100]; uint8_t race[0x400]; uint8_t process[0x200]; };
static Actor g_player_, g_horse, g_otherHorse, g_enemy, g_guard;
static void* g_table[0x200];
static uint8_t g_fight[0x100];
static int g_started, g_cleaned;
static bool g_riddenMayFight;
static void* g_lookup;

static void LookupHandle(uint32_t* handle, void** out) {
    *out = *handle == 1 ? &g_horse : *handle == 2 ? &g_otherHorse : nullptr;
    if (*out) ++At<int>(*out, 0x28);
}
static void Nothing() {}
static void* Null() { return nullptr; }
static bool No() { return false; }
static bool Yes() { return true; }
static float One() { return 1; }
static bool InFight(void* actor) { return At<void*>(actor, 0x160) != nullptr; }
static void* GiveFight(void*, void*, void*) { ++g_started; memset(g_fight, 0, sizeof(g_fight)); return g_fight; }
static bool RiddenMayFight(void*, void*) { return g_riddenMayFight; }
static void Clean(void*, void*) { ++g_cleaned; }
static void Update(void*, float) {}

static void Set(Actor& a, uint32_t id, uint32_t baseId) {
    memset(&a, 0, sizeof(a));
    At<void*>(&a, 0) = g_table;
    At<uint32_t>(&a, 0x14) = id;
    At<uint8_t>(&a, 0x1A) = 0x3E;
    At<int>(&a, 0x28) = 5;
    At<void*>(&a, 0x40) = a.base;
    At<void*>(&a, 0xF8) = a.process;
    At<void*>(&a, 0x1F8) = a.race;
    At<uint32_t>(a.base, 0x14) = baseId;
}
static void Reset(uint32_t horseBase = 0x109E3D) {  // the horse from the Whiterun stables
    Set(g_player_, 0x14, 7);
    Set(g_horse, 0x109E3C, horseBase);
    Set(g_otherHorse, 0x68D5A, 0x68D5B);
    Set(g_enemy, 0x1234, 0x5678);
    Set(g_guard, 0x1235, 0x5679);
    At<uint32_t>(&g_enemy, 0x204) = 0x8000;  // skips a question about crime
    At<uint32_t>(&g_player_, 0x924) = 1;     // the last horse ridden
    At<void*>(g_base, 0x3230778) = At<void*>(g_base, 0x31DF300) = &g_player_;
    At<uint32_t>(g_base, 0x3243C98) = 0;
    g_started = g_cleaned = 0;
    g_riddenMayFight = false;
}
static bool Fight(Actor& who) {
    const int before = g_started;
    const bool said = Real<bool(void*, void*, void*)>(0x6C93B0)(&who, &g_enemy, nullptr);
    const bool did = g_started == before + 1 && At<void*>(&who, 0x160) == g_fight;
    if (said != did) Check(false, "the answer fits what happened");
    At<void*>(&who, 0x160) = nullptr;
    return did;
}
static void Frame() { reinterpret_cast<void(__fastcall*)(void*, float)>(player::FunctionTable(g_base)[0xAD])(&g_player_, 0.016f); }

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: calmhorse_test <SkyrimSE.exe>"), 2;
    g_threadData[0] = 0;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    puts("Finding the game code");
    Places places;
    const char* missing = FindGame(g_base, places);
    if (missing) printf("        not found: %s\n", missing);
    Check(!missing && places.isRidden.call == g_base + 0x6C9495 && places.mayFight.call == g_base + 0x6C94A3 &&
        reinterpret_cast<uint8_t*>(g_stopCombat) == g_base + 0xA03480, "found, at the expected addresses");
    if (missing) return 1;

    Stub(0x2676C0, &LookupHandle);
    Stub(0x1573E0, &Yes);           // someone is sitting on it, if the game asks
    Stub(0xCE3250, &Nothing);
    Stub(0xCE3510, &Nothing);
    Stub(0x6AB990, &RiddenMayFight);
    Stub(0x679D00, &One);
    Stub(0x67EA40, &Null);
    Stub(0x687080, &Nothing);
    Stub(0x687CD0, &Nothing);
    Stub(0x6E9330, &No);
    Stub(0x6FE8B0, &Nothing);
    Stub(0x852060, &GiveFight);
    Stub(0x16EAF0, &Clean);
    g_table[0x4C8 / 8] = g_base + 0x6879A0;  // the game's own "is dead"
    g_table[0x718 / 8] = reinterpret_cast<void*>(&InFight);
    g_table[0x250 / 8] = reinterpret_cast<void*>(&Null);
    g_table[0x8A0 / 8] = g_base + 0x76F6F0;  // the game's own "last ridden horse"

    puts("The original game");
    Reset();
    Check(Fight(g_horse), "your horse starts a fight");
    At<uint32_t>(&g_horse, 0x204) = 2;
    Check(!Fight(g_horse), "it does not while you ride it, unless the game allows that");
    g_riddenMayFight = true;
    Check(Fight(g_horse), "(and does if it is allowed)");
    At<uint32_t>(&g_horse, 0x204) = 0;

    puts("With the change");
    Check(Install(g_base, places), "installed");
    Stub(0x745200, &Update);
    Reset();
    Check(!Fight(g_horse) && !Fight(g_horse), "your horse does not start a fight");
    Check(At<int>(&g_horse, 0x28) == 5 && !At<uint32_t>(g_base, 0x3243C98), "nothing is left locked or counted");
    At<uint32_t>(&g_horse, 0x204) = 2;
    g_riddenMayFight = true;
    Check(!Fight(g_horse), "nor while you ride it");
    Check(Fight(g_otherHorse) && Fight(g_guard), "other horses and characters fight as before");
    At<uint32_t>(&g_otherHorse, 0x204) = 2;
    Check(Fight(g_otherHorse), "also when ridden, if the game allows it");
    g_riddenMayFight = false;
    Check(!Fight(g_otherHorse), "and not if it does not");
    Reset(); At<uint32_t>(&g_player_, 0x924) = 2;
    Check(Fight(g_horse) && !Fight(g_otherHorse), "after riding another horse: that one is calm, the first is back to normal");
    Reset(); At<uint32_t>(&g_player_, 0x924) = 0;
    Check(Fight(g_horse), "never rode a horse: nothing changes");
    Reset(); At<void*>(g_base, 0x3230778) = nullptr;
    Check(Fight(g_horse), "no player yet: nothing changes");
    Reset(kShadowmere);
    Check(Fight(g_horse), "Shadowmere still fights");
    Reset(); At<uint32_t>(&g_horse, 0xC8) = horse::kDead << 21;
    Check(!Fight(g_horse), "a dead horse does not");

    puts("Already in a fight, for example in an old save");
    Reset(); memset(g_fight, 0, sizeof(g_fight));
    At<void*>(&g_horse, 0x160) = g_fight;
    Frame(); Frame();
    Check(g_fight[0x40] == 1 && g_cleaned == 1, "the game is told once to end it");
    Reset(kShadowmere); memset(g_fight, 0, sizeof(g_fight));
    At<void*>(&g_horse, 0x160) = g_fight;
    Frame();
    Check(g_fight[0x40] == 0 && g_cleaned == 0, "not for Shadowmere");
    Reset(); Frame();
    At<uint32_t>(&g_player_, 0x924) = 0; Frame();
    Check(g_cleaned == 0, "nothing happens without a fight or a horse");

    Places again;
    Check(FindGame(g_base, again) != nullptr, "a second time: refused");
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
