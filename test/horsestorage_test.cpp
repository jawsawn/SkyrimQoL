// Uses a horse with the game's own code from the real SkyrimSE.exe: from the use button to getting on or to the request
// for the inventory window, the prompt, and the two ways in which the game empties the inventory of a horse.
// The addresses are for game version 1.7.104.0; the DLL itself does not use them.
#include "image.h"
#include "../src/horsestorage.h"
#include "../src/lootall.h"
using namespace horsestorage;

static void Nothing() {}
static void* Null() { return nullptr; }
static bool Yes() { return true; }

static uint8_t g_player[0x1000], g_defaults[0x1000], g_settings[0x200], g_strings[0x1000], g_controls[0x200], g_horseWord[0x10], g_process[0x200];
static void* g_playerTable[0x200];

struct Animal {
    uint8_t ref[0x400] = {}, base[0x300] = {};
    bool isHorse;
    Animal(bool horse, bool respawns) : isHorse(horse) {
        At<void*>(ref, 0) = FindFunctionTable(g_base, ".?AVCharacter@@");
        At<void*>(base, 0) = FindFunctionTable(g_base, ".?AVTESNPC@@");
        ref[kType] = kActor;
        base[kType] = 0x2B;
        At<uint32_t>(ref, 0x10) = 0x400;  // always loaded
        At<int>(ref, 0x28) = 5;           // users
        At<void*>(ref, 0x40) = base;
        At<void*>(ref, 0xF8) = g_process;
        At<uint32_t>(base, 0x38) = respawns ? 8 : 0;
    }
};
static bool HasKeyword(void* ref, void* word) { return word == g_horseWord && reinterpret_cast<Animal*>(ref)->isHorse; }
static void* Defaults() { return g_defaults; }

static int g_talked, g_gotOn, g_windows;
static void* g_ridden;
static uint32_t g_opened;
static bool Talk() { ++g_talked; return true; }
static bool GetOn(void* rider, void* horse) { g_gotOn += rider == g_player; g_ridden = horse; return true; }
static uint32_t* HandleOf(void* ref, uint32_t* out) { *out = At<uint32_t>(ref, 0x14); return out; }
static void AskForWindow(void*, void*, uint32_t type, void*) { g_windows += type == 1; g_opened = At<uint32_t>(g_base, 0x3256180); }
static bool NoRef(uint32_t*, void** out) { *out = nullptr; return false; }

static bool g_shift, g_theft, g_tooFar;
static void Use(Animal& animal, bool shift, void* user = g_player) {  // what the use button does
    g_talked = g_gotOn = g_windows = 0;
    g_ridden = nullptr; g_opened = 0; g_shift = shift;
    At<int>(g_base, 0x32560B8) = -1;
    Real<bool __fastcall(void*, void*, uint8_t, void*, int, bool)>(0x2F11B0)(animal.ref, user, 0, nullptr, 1, false);
}
static bool Rode(Animal& animal) { return g_talked == 1 && g_gotOn == 1 && g_ridden == animal.ref && !g_windows; }
static bool Opened(Animal& animal) {
    return !g_talked && !g_gotOn && g_windows == 1 && g_opened == At<uint32_t>(animal.ref, 0x14) && At<int>(g_base, 0x32560B8) == 3;
}

struct Reset { void* actor; bool emptied; };
static std::vector<Reset> g_resets;
static void Resurrect(void* actor, bool resetInventory, bool) { g_resets.push_back({ actor, resetInventory }); }
static void ResetInventory(void* actor, bool onlyLeveled) { g_resets.push_back({ actor, !onlyLeveled }); }
static bool Emptied(Animal& a) { bool e = false; for (const Reset& r : g_resets) e |= r.actor == a.ref && r.emptied; return e; }
static void LongAway(Animal& a) {  // the place is put back after some days
    g_resets.clear();
    Real<void __fastcall(void*)>(0x676210)(a.ref);
}
static void FirstVisit(Animal& a) {
    g_resets.clear();
    struct { void* ref; void* next; } entry{ a.ref, reinterpret_cast<void*>(1) };
    uint8_t set[0x40] = {};
    At<uint32_t>(set, 4) = 1;
    At<void*>(set, 0x20) = &entry;
    uint32_t now = 100, *nowAt = &now;
    uint32_t** to = &nowAt;
    Real<int __fastcall(void*, void*)>(0x2CF9D0)(set, &to);
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: horsestorage_test <SkyrimSE.exe>"), 2;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);

    puts("Finding the game code");
    const char* missing = FindGame(g_base);
    if (missing) printf("        not found: %s\n", missing);
    Check(!missing, "everything recognised");
    if (missing) return 1;
    const auto is = [](auto* p, uint32_t rva) { return reinterpret_cast<uint8_t*>(p) == g_base + rva; };
    Check(is(g_game.use, 0x3C05C0) && is(g_game.getText, 0x3C1000) && is(g_game.resetInventory, 0x678950) && is(g_game.resurrect, 0x678560) &&
        is(g_game.updateMount, 0x6ACD20) && is(g_game.canRide, 0x6D3720) && is(g_game.wouldSteal, 0x2F4A50) && is(g_game.setText, 0x10D710) &&
        is(g_game.openWindow, 0x911FB0) && is(g_game.ride, 0x20AEDF8) && is(static_cast<uint8_t*>(g_game.firstVisit), 0x2CFB1B), "at the expected addresses");
    Check(strcmp(*g_game.ride, "Ride") == 0, "the game's word is \"Ride\"");
    bool rejected = true;
    for (uint32_t at : { 0x3C05F8u, 0x3C1029u, 0x3C12A7u, 0x3C12B9u, 0x2F1872u, 0x2F186Bu, 0x6D3724u, 0x6ACD25u, 0x10D712u, 0x911FCEu, 0x678587u, 0x67896Du, 0x2CFB16u }) {
        g_base[at] ^= 1;
        if (!FindGame(g_base)) { printf("        a change at %X was not noticed\n", at); rejected = false; }
        g_base[at] ^= 1;
    }
    const char*& name = At<const char*>(g_base, 0x20AEE00);
    const char* const correct = name;
    name = "sOther";
    rejected &= FindGame(g_base) != nullptr;
    name = correct;
    Check(rejected && !FindGame(g_base), "any changed function is rejected, the restored code is accepted");

    // The world around it.
    At<void*>(g_base, 0x3230778) = At<void*>(g_base, 0x31DF300) = g_player;
    At<void*>(g_base, 0x31DF408) = g_settings;
    At<void*>(g_base, 0x21A05C8) = g_strings;
    At<void*>(g_base, 0x31A5478) = g_controls;
    g_controls[0xE8] = 1;
    At<void*>(g_base, 0x17C8440) = reinterpret_cast<void*>(&GetCurrentThreadId);
    At<void*>(g_base, 0x17C8448) = reinterpret_cast<void*>(&Sleep);
    for (void*& f : g_playerTable) f = reinterpret_cast<void*>(&Null);
    At<void*>(g_player, 0) = g_playerTable;
    g_player[kType] = kActor;
    g_defaults[0xC5B] = 1;
    At<void*>(g_defaults, 0x4F8) = g_horseWord;
    void** characters = FindFunctionTable(g_base, ".?AVCharacter@@");
    characters[0x240 / 8] = reinterpret_cast<void*>(&HasKeyword);
    characters[0x118 / 8] = reinterpret_cast<void*>(&Nothing);  // used by the reset
    Stub(0x1C8530, &Defaults);
    for (uint32_t no : { 0x172810u, 0x6FE000u, 0x75ADF0u, 0x1689B0u, 0x285A30u, 0x6BE200u, 0x6747F0u, 0x677C40u, 0x11696E0u, 0x116E0D0u, 0x169670u, 0x2E5B20u,
            0x1E6010u, 0x69C120u, 0x3CCAA0u, 0x301580u, 0x180C10u }) Stub(no, &Null);
    for (uint32_t unused : { 0x2FA990u, 0x1719A0u, 0xCE32D0u, 0xCE3520u, 0x157020u, 0x302BF0u, 0x6D9880u, 0x2FA750u, 0x74AD20u, 0x668170u, 0x618240u, 0x17F8B0u,
            0x6C57F0u, 0x2F3980u, 0x676610u, 0x678A50u, 0x2F2840u }) Stub(unused, &Nothing);
    Stub(0x170940, &Yes);
    Stub(0x1E8460, static_cast<const char*(*)()>([] { return "Horse"; }));
    Stub(0x2F08D0, static_cast<const char*(*)()>([] { return "Allie"; }));
    Stub(0x17ED00, &NoRef);
    Stub(0x17EBE0, &NoRef);
    Stub(0x1672A0, static_cast<uint32_t*(*)(void*, uint32_t*)>([](void*, uint32_t* out) { *out = 0; return out; }));
    Stub(0x1DA8F0, &Defaults);
    Stub(0x2FB8F0, &Defaults);
    Stub(0x2F41E0, static_cast<float(*)()>([] { return g_tooFar ? 1e9f : 0.0f; }));
    Stub(0x2F4A50, static_cast<bool(*)()>([] { return g_theft; }));
    Stub(0x2F60C0, &HandleOf);
    Stub(0x1B47F0, &AskForWindow);
    Stub(0x6ABE40, &GetOn);
    Stub(0x2676C0, static_cast<void(*)(void*, void**)>([](void*, void** out) { *out = nullptr; }));  // no rider
    for (uint32_t held : { 0x1665F0u, 0x1667D0u }) Stub(held, static_cast<void(*)(void*, void**)>([](void*, void** out) { *out = nullptr; }));
    static std::string shown;
    Stub(0x127190, static_cast<void(*)(GameText*, const char*, const char*, const char*)>([](GameText* out, const char* format, const char* a, const char* b) {
        char text[300];
        sprintf_s(text, format, a, b);
        shown = text;
        out->text = shown.c_str();
    }));

    static Animal horse(true, true), older(true, true), man(false, true);
    At<uint32_t>(horse.ref, 0x14) = 0xA1; At<uint32_t>(older.ref, 0x14) = 0xA2; At<uint32_t>(man.ref, 0x14) = 0xA3;
    static uint8_t race[0x200];
    At<uint32_t>(race, 0x108) = 1 << 21;  // can be talked to
    At<void*>(man.ref, player::kRace) = race;
    horse::g_last = [] { return static_cast<void*>(horse.ref); };
    g_shiftDown = [] { return g_shift; };
    const auto prompt = [&](Animal& a, bool shift) {
        g_shift = shift;
        shown.clear();
        GameText out{};
        const bool any = reinterpret_cast<bool(__fastcall*)(void*, void*, GameText*, uint64_t)>(At<void**>(a.base, 0)[kGetText])(a.base, a.ref, &out, 0);
        std::string text = any && out.text ? out.text : "";
        for (char& c : text) if (c == '\n') c = '|';
        return text;
    };

    puts("The original game");
    Check(prompt(horse, true) == "Ride|Allie", "the prompt says \"Ride\", with Shift too");
    Stub(0x3C05C0, &Talk);
    Stub(0x678560, &Resurrect);
    Stub(0x678950, &ResetInventory);
    Use(horse, true);
    Check(Rode(horse), "using a horse gets on it, with Shift too");
    LongAway(horse);
    Check(Emptied(horse), "a horse like all that are for sale is emptied some days later");
    FirstVisit(horse);
    Check(Emptied(horse), "and in a place you enter for the first time");

    puts("With the horse storage");
    Check(Install(g_base), "installed");
    g_game.setText = [](GameText* out, const char* text, uint32_t) { shown = std::string(text); out->text = shown.c_str(); };
    Use(horse, false);
    Check(Rode(horse), "without Shift you get on as always");
    Use(horse, true);
    Check(Opened(horse), "with Shift its inventory is asked for, as for trading, and you do not get on");
    Use(older, true);
    Check(Opened(older), "the same for a horse you have not ridden last");
    Use(man, true);
    Check(g_talked == 1 && !g_windows && !g_gotOn, "a person: as always");
    Use(horse, true, man.ref);
    Check(!g_windows, "someone else using the horse: no window");
    g_theft = true;
    Use(horse, true);
    Check(Rode(horse), "someone else's horse: as always");
    g_theft = false;
    g_tooFar = true;
    Use(horse, true);
    Check(!g_windows && g_talked == 1, "a horse you could not get on: as always");
    g_tooFar = false;
    At<uint32_t>(horse.ref, horse::kFlags) |= horse::kSummoned;
    Use(horse, true);
    Check(Rode(horse) && prompt(horse, true) == "Ride|Allie", "a summoned horse: as always, with the prompt \"Ride\"");
    At<uint32_t>(horse.ref, horse::kFlags) &= ~horse::kSummoned;
    At<uint32_t>(horse.ref, horse::kLifeState) = horse::kDead << 21;
    Use(horse, true);
    Check(!g_windows && g_talked == 1, "a dead horse: as always");
    At<uint32_t>(horse.ref, horse::kLifeState) = 0;

    puts("The prompt");
    Check(prompt(horse, false) == "Ride|Allie" && prompt(horse, true) == "Store|Allie", "\"Store\" while Shift is held");
    g_theft = true;
    Check(prompt(horse, true) == "Steal|Allie", "\"Steal\" stays");
    g_theft = false;
    Check(prompt(man, true) == "Talk|Allie", "a person's prompt stays");
    const char*& ride = At<const char*>(g_base, 0x20AEDF8);
    const char* const english = ride;
    ride = "Reiten";
    Check(prompt(horse, false) == "Reiten|Allie" && prompt(horse, true) == "Store|Allie", "another language");
    ride = english;
    const auto refreshed = [&](bool shift) {
        At<uint8_t>(g_player, player::kPlayerFlags) = 0;
        g_shift = shift;
        OnUpdate(g_player);
        return (At<uint8_t>(g_player, player::kPlayerFlags) & player::kUpdateCrosshair) != 0;
    };
    refreshed(false); prompt(horse, false);
    Check(!refreshed(false) && refreshed(true) && !refreshed(true) && refreshed(false), "it changes when Shift goes down or up, not all the time");
    prompt(man, false);
    Check(!refreshed(true) && !refreshed(false), "nothing to refresh for a person");

    puts("Keeping what is stored");
    LongAway(horse);
    Check(g_resets.size() == 1 && !Emptied(horse), "some days later: the horse is put back, its things stay");
    LongAway(older);
    Check(!Emptied(older), "the same for a horse you left behind");
    At<uint32_t>(older.ref, horse::kFlags) &= ~kMount;  // not looked at since the game was loaded
    LongAway(older);
    Check(!Emptied(older), "even if the game has not noted yet that it is a horse");
    LongAway(man);
    Check(Emptied(man), "a person: as always");
    FirstVisit(horse);
    Check(!Emptied(horse), "in a place you enter for the first time your horse keeps its things");
    FirstVisit(older);
    Check(Emptied(older), "a horse that was there already gets its own things as always");
    g_resets.clear();
    reinterpret_cast<void(__fastcall*)(void*, bool)>(characters[kResetInventory])(horse.ref, false);
    Check(Emptied(horse), "other resets, as for loading a save, still happen");
    At<uint32_t>(horse.ref, horse::kLifeState) = horse::kDead << 21;
    g_resets.clear();
    reinterpret_cast<void(__fastcall*)(void*, bool, bool)>(characters[kResurrect])(horse.ref, true, false);
    Check(Emptied(horse), "a horse that has died starts anew");
    At<uint32_t>(horse.ref, horse::kLifeState) = 0;

    puts("Together with Shift for \"Take All\"");
    CallHook ask;
    Check(!lootall::FindGame(g_base, ask) && lootall::Install(g_base, ask) && lootall::FindPrompt(g_base) && lootall::InstallPrompt(), "both installed");
    lootall::g_shiftDown = g_shiftDown;
    Use(horse, true);
    Check(Opened(horse) && lootall::g_wanted == 0, "the horse's inventory opens and is not emptied");
    Check(prompt(horse, true) == "Store|Allie" && prompt(horse, false) == "Ride|Allie", "the prompt is right");

    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
