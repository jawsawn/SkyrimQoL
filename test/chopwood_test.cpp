// Sends hits through the game's own reporting code and gives firewood with its own "add item" function, from the real
// SkyrimSE.exe. Only looking up records, memory, and the inventory itself are replaced.
// The addresses are for game version 1.7.104.0; the DLL itself does not use them.
#include "image.h"
#include "../src/chopwood.h"
using namespace chopwood;

static uint8_t g_player_[0x1000], g_guard[0x1000], g_object[0x200];
struct Record { void** table; uint8_t rest[0x100]; };
static Record g_axe, g_waraxe, g_pickaxe, g_wood, g_block, g_snowBlock, g_ashBlock, g_barrel;
static void* g_table[0x200];
static bool g_dragonborn = true;

static void* FindFile(void*, const char* name) {
    return !strcmp(name, "Skyrim.esm") ? g_player_ : !strcmp(name, "Dragonborn.esm") && g_dragonborn ? g_guard : nullptr;
}
static bool IsLoaded(void*) { return true; }
static void ToLoadedId(void* file, uint32_t* id) { if (file == g_guard) *id |= 0x02000000; }
static void* FindById(uint32_t id) {
    switch (id) {
        case 0x2F2F4: return &g_axe;
        case 0x1CB64: return &g_waraxe;
        case 0xE3C16: return &g_pickaxe;
        case 0x6F993: return &g_wood;
        case 0x7022E: return &g_block;
        case 0xA91BF: return &g_snowBlock;
        case 0x0203828B: return &g_ashBlock;
    }
    return nullptr;
}

static bool Yes() { return true; }
static int Zero() { return 0; }
static void Nothing() {}
static int g_lists;  // memory in use for lists of items
static bool ListMemory(void* list, uint32_t count, uint32_t size) {
    ++g_lists;
    At<void*>(list, 8) = calloc(count, size);
    At<uint32_t>(list, 0x10) = count;
    return true;
}
static void FreeList(void* list) { --g_lists; free(At<void*>(list, 8)); At<void*>(list, 8) = nullptr; }
static void Update(void*, float) {}

static int g_given, g_calls;
static void* g_to;
static bool g_silent;
static void Receive(void* list, void* to, bool silent) {  // where the game puts the items into the inventory
    ++g_calls;
    g_to = to;
    g_silent = silent;
    uint8_t* items = At<uint8_t*>(list, 8);
    for (uint32_t i = 0; i < At<uint32_t>(list, 0x18); ++i)
        if (At<void*>(items + i * 0x28, 0) == &g_wood) g_given += At<int>(items + i * 0x28, 8);
}

static int g_scripts;  // reports that scripts got
static Hit g_last;
static uint32_t Script(void*, Hit* hit, void*) { ++g_scripts; g_last = *hit; return 0; }

static void Swing(void* attacker, void* target, uint32_t weapon) {  // through the game's own call
    static void* table[2] = { nullptr, reinterpret_cast<void*>(&Script) };
    static void** script = table;
    static void* list[1] = { &script };
    static uint8_t receivers[0x60];
    At<void*>(receivers, 0) = list;
    At<uint32_t>(receivers, 8) = At<uint32_t>(receivers, 0x10) = 1;
    At<void*>(g_object, 0x40) = target;
    Hit hit{ g_object, attacker, weapon, 0, 0 };
    uint8_t* call = g_base + 0x6CDFED;
    reinterpret_cast<void(__fastcall*)(void*, Hit*)>(call + 5 + At<int32_t>(call, 1))(receivers, &hit);
}
static int Frame() {
    g_given = g_calls = 0;
    static void** table = player::FunctionTable(g_base);
    At<void(__fastcall*)(void*, float)>(table, 0xAD * 8)(g_player_, 0.01f);
    return g_given;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: chopwood_test <SkyrimSE.exe>"), 2;
    g_threadData[0] = 0;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    puts("Finding the game code");
    CallHook report;
    const char* missing = FindGame(g_base, report);
    if (missing) printf("        not found: %s\n", missing);
    Check(!missing && report.call == g_base + 0x6CDFED && reinterpret_cast<uint8_t*>(g_report) == g_base + 0x6D1330 &&
        reinterpret_cast<uint8_t*>(g_addItem) == g_base + 0xA56220, "found, at the expected addresses");
    if (missing) return 1;

    for (void*& f : g_table) f = reinterpret_cast<void*>(&Yes);  // "can the player have this?"
    for (Record* r : { &g_axe, &g_waraxe, &g_pickaxe, &g_wood, &g_block, &g_snowBlock, &g_ashBlock, &g_barrel }) r->table = g_table;
    At<uint8_t>(&g_wood, 0x1A) = 0x20;
    At<uint8_t>(g_player_, 0x1A) = 0x3E;
    static uint8_t* recordsPointer = g_player_;
    records::g_records = &recordsPointer;
    records::g_findFile = &FindFile; records::g_isLoaded = &IsLoaded; records::g_toLoadedId = &ToLoadedId; records::g_findRecord = &FindById;
    void* player = g_player_;
    horse::g_player = &player;
    At<void*>(g_base, 0x31DF300) = g_player_;
    At<void*>(g_base, 0x17C8440) = reinterpret_cast<void*>(&GetCurrentThreadId);
    Stub(0x300B90, &Zero);     // the player's level
    Stub(0xCE1010, &ListMemory);
    Stub(0xCE11F0, &FreeList);
    Stub(0x23BEE0, &Receive);
    Stub(0x98DEA0, &Nothing);  // the inventory screen

    puts("The original game");
    Swing(g_player_, &g_block, 0x2F2F4);
    Check(g_scripts == 1, "reports a swing at a chopping block, although nothing listens there");
    Check(g_swings == 0, "and nothing else happens");

    puts("With the change, at 100%");
    Check(g_chance == 33, "the chance is 33% unless changed");
    g_chance = 100;
    Check(Install(g_base, report), "installed");
    player::g_update = &Update;
    Check(Frame() == 0 && g_calls == 0, "no swing, no firewood");
    g_scripts = 0;
    Swing(g_player_, &g_block, 0x2F2F4);
    Check(g_given == 0 && Frame() == 1 && g_calls == 1 && g_to == g_player_, "one swing gives the player 1 firewood");
    Check(!g_silent, "with the usual message");
    Check(Frame() == 0, "only once");
    Check(g_scripts == 1 && g_last.target == g_object && g_last.attacker == g_player_ && g_last.weapon == 0x2F2F4, "scripts still get the unchanged report, once");
    Swing(g_player_, &g_snowBlock, 0x2F2F4);
    Check(Frame() == 1, "snowy chopping blocks");
    Swing(g_player_, &g_ashBlock, 0x2F2F4);
    Check(Frame() == 1, "Solstheim's chopping blocks");
    int total = 0;
    for (int i = 0; i < 500; ++i) { Swing(g_player_, &g_block, 0x2F2F4); total += Frame(); }
    Check(total == 500, "never runs out");
    Swing(g_player_, &g_block, 0x2F2F4);
    Swing(g_player_, &g_block, 0x2F2F4);
    Check(Frame() == 2, "two hits before the next frame both count");
    g_amount = 3;
    Swing(g_player_, &g_block, 0x2F2F4);
    Check(Frame() == 3, "Amount=3 gives 3");
    g_amount = 1;

    puts("With a chance");
    for (int chance : { 33, 1, 60 }) {
        g_chance = chance;
        int wood = 0, silent = 0;
        for (int i = 0; i < 20000; ++i) { Swing(g_player_, &g_block, 0x2F2F4); const int n = Frame(); wood += n; silent += g_calls == 0; }
        printf("        %d%%: firewood from %.1f%% of 20000 hits\n", chance, wood / 200.0);
        Check(abs(wood - 200 * chance) < 400 && wood > 0 && wood + silent == 20000, "about as often as set, and no message for the others");
    }
    g_chance = 100;

    puts("What must not give firewood");
    g_scripts = 0;
    Swing(g_player_, &g_block, 0x1CB64);
    Check(Frame() == 0, "a war axe");
    Swing(g_player_, &g_block, 0xE3C16);
    Check(Frame() == 0, "a pickaxe");
    Swing(g_player_, &g_block, 0);
    Check(Frame() == 0, "bare hands");
    Swing(g_player_, &g_barrel, 0x2F2F4);
    Swing(g_player_, nullptr, 0x2F2F4);
    Check(Frame() == 0, "hitting something else");
    Swing(g_guard, &g_block, 0x2F2F4);
    Swing(nullptr, &g_block, 0x2F2F4);
    Check(Frame() == 0, "someone else's swing");
    Check(g_scripts == 7, "all of these are still reported to scripts");
    g_dragonborn = false;
    Swing(g_player_, nullptr, 0x2F2F4);
    Swing(g_player_, &g_block, 0x2F2F4);
    Check(Frame() == 1, "works without Dragonborn");
    Check(g_lists == 0, "the game's memory was given back every time");

    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
