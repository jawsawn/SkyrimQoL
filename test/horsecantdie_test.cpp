// Runs the game's own "out of health" function from the real SkyrimSE.exe with a fake horse, before and after the
// change, up to where the horse dies or goes down. Only the parts that need a running game are replaced.
// The addresses are for game version 1.7.104.0; the DLL itself does not use them.
#include "image.h"
#include "../src/horsecantdie.h"
using namespace horsecantdie;

struct Actor { uint8_t data[0x1000]; uint8_t base[0x100]; };
static Actor g_player_, g_horse, g_otherHorse;
static void* g_table[0x200];
static uint8_t g_groups[0x100], g_defaults[0x2000];
static int g_newLife;
static volatile bool g_died;
static CONTEXT g_back;

static void LookupHandle(uint32_t* handle, void** out) {
    *out = *handle == 1 ? &g_horse : *handle == 2 ? &g_otherHorse : nullptr;
    if (*out) ++At<int>(*out, 0x28);
}
static void Nothing() {}
static void* Null() { return nullptr; }
static void NoHandle(uint32_t* out, void*) { *out = 0; }
static bool No() { return false; }
static void* Defaults() { return g_defaults; }
static void SetLife(void* actor, int life) { g_newLife = life; At<uint32_t>(actor, 0xC8) = life << 21; }
static void Dies() { g_died = true; RtlRestoreContext(&g_back, nullptr); }  // the game's code after this point is for dying

static void Set(Actor& a, uint32_t id) {
    memset(&a, 0, sizeof(a));
    At<void*>(&a, 0) = g_table;
    At<uint32_t>(&a, 0x14) = id;
    At<uint8_t>(&a, 0x1A) = 0x3E;
    At<int>(&a, 0x28) = 5;
    At<void*>(&a, 0x40) = a.base;
}
static void Reset() {
    Set(g_player_, 0x14); Set(g_horse, 0x109E3C); Set(g_otherHorse, 0x68D5A);
    At<uint32_t>(&g_player_, 0x924) = 1;
    At<void*>(g_base, 0x3230778) = At<void*>(g_base, 0x31DF300) = &g_player_;
}
static uint32_t& Flags(Actor& a) { return At<uint32_t>(&a, 0x204); }
static uint32_t& Life(Actor& a) { return At<uint32_t>(&a, 0xC8); }
enum { kNothing, kDied, kWentDown };
static int NoHealth(Actor& a) {  // what the game does when the last health is gone
    g_died = false;
    g_newLife = 0;
    RtlCaptureContext(&g_back);
    if (!g_died) Real<void(void*, void*, float, bool)>(0x6A9E50)(&a, nullptr, 50, false);
    return g_died ? kDied : g_newLife == 7 ? kWentDown : kNothing;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: horsecantdie_test <SkyrimSE.exe>"), 2;
    g_threadData[0] = 0;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    puts("Finding the game code");
    Places places;
    const char* missing = FindGame(g_base, places);
    if (missing) printf("        not found: %s\n", missing);
    Check(!missing && places.onHit.call == g_base + 0x6A9EF9 && places.onUpdate.call == g_base + 0x679FE3 &&
        reinterpret_cast<uint8_t*>(g_refresh) == g_base + 0x673F30, "found, at the expected addresses");
    if (missing) return 1;

    for (uint32_t f : { 0x687CD0, 0x164B80, 0xCC9DD0, 0x1612A0, 0x164B30, 0x161160, 0x164A90, 0x160EE0, 0x687080, 0x17EBE0, 0x1F3A20, 0x23FEA0,
             0x78DB80, 0x7DC630, 0x6D6690, 0x6D6D40, 0x6D6E90, 0x16EAF0, 0x2E6AB0, 0x6C7CB0, 0x1F3900, 0xEB1100, 0xCE3250, 0xCE32D0, 0xCE3510 }) Stub(f, &Nothing);
    for (uint32_t f : { 0x6CC970, 0xCC96E0, 0xCC96A0, 0x6BDF20, 0x550730 }) Stub(f, &No);
    Stub(0x17E840, &Null);  // no extra data, so not part of a quest
    Stub(0x67F5B0, &Null);
    Stub(0x17E4B0, &NoHandle);
    Stub(0x1C8530, &Defaults);
    Stub(0x693200, &SetLife);
    Stub(0x6AA664, &Dies);
    Stub(0x2676C0, &LookupHandle);
    At<void*>(g_base, 0x3254A78) = g_groups;
    g_table[0x4C8 / 8] = g_base + 0x6879A0;  // the game's own "is dead"
    g_table[0x2F0 / 8] = reinterpret_cast<void*>(&No);
    g_table[0x278 / 8] = reinterpret_cast<void*>(&Nothing);
    g_table[0x8A0 / 8] = g_base + 0x76F6F0;  // the game's own "last ridden horse"

    puts("The original game");
    Reset();
    Check(NoHealth(g_horse) == kDied, "your horse dies when its health is gone");
    Reset(); At<uint32_t>(g_horse.base, 0x38) = 2;
    Check(NoHealth(g_horse) == kWentDown, "one that the game calls essential goes down instead");

    puts("With the change");
    Check(Install(places), "installed");
    Reset();
    Check(NoHealth(g_horse) == kWentDown, "your horse goes down instead of dying");
    Check(At<uint32_t>(g_horse.base, 0x38) == 0, "the horse's data is not changed");
    Check(NoHealth(g_horse) == kNothing, "more hits while it is down do nothing");
    Life(g_horse) = 0;
    Check(NoHealth(g_horse) == kWentDown, "the same the next time");
    Reset();
    Check(NoHealth(g_otherHorse) == kDied, "another horse still dies");
    Reset(); At<uint32_t>(&g_player_, 0x924) = 2;
    Check(NoHealth(g_horse) == kDied && NoHealth(g_otherHorse) == kWentDown, "after riding another horse: that one can't die, the first is back to normal");
    Reset(); At<uint32_t>(&g_player_, 0x924) = 0;
    Check(NoHealth(g_horse) == kDied, "never rode a horse: nothing changes");
    Reset(); At<void*>(g_base, 0x3230778) = nullptr;
    Check(NoHealth(g_horse) == kDied, "no player yet: nothing changes");
    Reset(); Flags(g_horse) = horse::kSummoned;
    Check(NoHealth(g_horse) == kDied, "a summoned horse can still go away");

    puts("Every update");
    auto* update = reinterpret_cast<void(__fastcall*)(void*)>(Rip(places.onUpdate.call + 1));  // what the game's call now runs
    Reset(); Flags(g_horse) = 0x5; update(&g_horse);
    Check(Flags(g_horse) == (0x5 | horse::kEssential), "your horse is marked, nothing else changes");
    At<uint32_t>(&g_player_, 0x924) = 2; update(&g_horse);
    Check(Flags(g_horse) == 0x5, "the mark is gone after riding another horse");
    Reset(); update(&g_horse); Life(g_horse) = horse::kDown << 21; At<uint32_t>(&g_player_, 0x924) = 2;
    for (int i = 0; i < 3; ++i) { update(&g_horse); update(&g_otherHorse); }
    Check(Flags(g_horse) & horse::kEssential, "unless the first horse is still down: it is not killed for that");
    Life(g_horse) = 0; update(&g_horse);
    Check(Flags(g_otherHorse) & horse::kEssential, "(the other one is marked meanwhile)");
    Check(!(Flags(g_horse) & horse::kEssential), "and back to normal once it is up");
    bool dead = true;
    for (uint32_t life : { horse::kDying, horse::kDead, horse::kRaised, horse::kRecycled }) {
        Reset(); Life(g_horse) = life << 21; update(&g_horse);
        dead &= !(Flags(g_horse) & horse::kEssential) && Life(g_horse) == life << 21;
    }
    Check(dead, "a horse that is already dead stays dead");
    Reset(); At<uint32_t>(g_otherHorse.base, 0x38) = 0x802; update(&g_otherHorse);
    Check(Flags(g_otherHorse) == 0xC0000, "characters the game protects are marked by the game as before");
    Reset(); update(&g_player_);
    Check(Flags(g_player_) == 0, "not the player");
    Reset(); g_refresh(&g_horse); update(&g_horse); g_refresh(&g_horse);
    Check(Flags(g_horse) == 0, "without the DLL the game removes a mark left in a save by itself");
    Check(At<int>(&g_horse, 0x28) == 5, "nothing is left counted");

    Places again;
    Check(FindGame(g_base, again) != nullptr, "a second time: refused");
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
