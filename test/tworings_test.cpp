// Puts on rings and other armor with the game's own code from the real SkyrimSE.exe: looking for what is in the way,
// finding what is worn, and ending enchantments. Memory, drawing, and changing the inventory itself are replaced.
// The addresses are for game version 1.7.104.0; the DLL itself does not use them.
#include "image.h"
#include "../src/tworings.h"
using namespace tworings;

struct Item { void* table; uint8_t rest[0x300]; };
struct ExtraData { void* table; void* list; uint8_t* present; uint8_t lock[0x20]; uint8_t bits[0x18]; };
struct Owned { Item* item; ExtraData extra; Extras node; Stack stack; Stacks link; };
static uint8_t g_player_[0x1000], g_guard[0x1000];
static void* g_table[0x200];
static Item g_gold, g_silver, g_jade, g_cursed, g_gloves, g_boots, g_modGloves;
static Owned g_owned[8];
static int g_count_;
static uint8_t g_body[0x10 + 42 * 0x78];
static void* g_bodyPointer = g_body;
static Stacks* g_first;
static std::vector<Owned*> g_takenOff;

static bool IsOn(int i) { return (g_owned[i].extra.bits[2] & 0x40) != 0; }
static void Own(Item& item, bool locked = false) {
    Owned& o = g_owned[g_count_];
    memset(&o, 0, sizeof(o));
    o.item = &item;
    o.extra.present = o.extra.bits;
    if (locked) o.extra.bits[7] |= 0x20;
    o.node = { reinterpret_cast<Extra*>(&o.extra), nullptr };
    o.stack = { &item, &o.node, 1 };
    o.link = { &o.stack, nullptr };
    if (g_count_) g_owned[g_count_ - 1].link.next = &o.link;
    g_first = &g_owned[0].link;
    ++g_count_;
}
static void Reset() { g_count_ = 0; g_first = nullptr; memset(g_body + 8, 0, sizeof(g_body) - 8); g_takenOff.clear(); g_newest = nullptr; }

// Stand-ins for the parts that need a running game.
static void** Body(void*, bool) { return &g_bodyPointer; }
static void Draw(void*, void* item) {
    for (int part = 0; part < 32; ++part)
        if (At<uint32_t>(item, 0x1B8) >> part & 1) At<void*>(g_body, 0x10 + part * 0x78) = item;
}
static void MarkWorn(void*, void*, uint32_t, void*, ExtraData* extra) { extra->bits[2] |= 0x40; }
static bool TakeOff(void* manager, void*, void* item, ExtraData* extra, uint32_t count, void*, bool, bool, bool, bool, void*) {
    if (manager != g_table || count != 1) Check(false, "taken off in the usual way");
    if (extra->bits[7] & 0x20) return false;
    for (int i = 0; i < g_count_; ++i) if (&g_owned[i].extra == extra) g_takenOff.push_back(&g_owned[i]);
    extra->bits[2] &= ~0x40;
    for (int part = 0; part < 32; ++part) if (At<void*>(g_body, 0x10 + part * 0x78) == item) At<void*>(g_body, 0x10 + part * 0x78) = nullptr;
    return true;
}
static void* Cast(void* item) { return item ? static_cast<uint8_t*>(item) + 0x1B0 : nullptr; }
static void* Inventory(void*) { return &g_first; }
static void* Alloc(void*, size_t size) { return calloc(1, size); }
static void Nothing() {}
static void* Null() { return nullptr; }
static bool No() { return false; }

static bool Wear(int i, void* actor = g_player_) {  // through the game's own call
    g_takenOff.clear();
    uint8_t* call = g_base + 0x6B28CB;
    return reinterpret_cast<WearFn>(call + 5 + At<int32_t>(call, 1))(actor, g_owned[i].item, 1, reinterpret_cast<Extra*>(&g_owned[i].extra), false, false, false);
}
static bool On(std::initializer_list<int> which) {  // exactly these are worn
    for (int i = 0; i < g_count_; ++i) if (IsOn(i) != (std::find(which.begin(), which.end(), i) != which.end())) return false;
    return true;
}
static void Make(Item& item, uint32_t id, uint32_t parts) {
    At<uint32_t>(&item, 0x14) = id;
    At<uint8_t>(&item, 0x1A) = 0x1A;
    At<uint32_t>(&item, 0x1B8) = parts;
}

// Enchantments that are working on the player.
struct Effect { uint8_t data[0x90]; bool ended; };
static Extras g_effectList[2];
static void* Effects(void*) { return g_effectList; }
static void End(Effect* e, bool) { e->ended = true; }

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: tworings_test <SkyrimSE.exe>"), 2;
    g_threadData[0] = 0;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    puts("Finding the game code");
    Places places;
    const char* missing = FindGame(g_base, places);
    if (missing) printf("        not found: %s\n", missing);
    const auto is = [](auto p, uint32_t rva) { return reinterpret_cast<uint8_t*>(p) == g_base + rva; };
    Check(!missing && places.wear.call == g_base + 0x6B28CB && places.covers.call == g_base + 0x6B36E7 && is(g_wear, 0x6B3650) && is(g_covers, 0x1D2170) &&
        is(g_inventory, 0x22B2E0) && is(g_isWorn, 0x164630) && is(g_isLocked, 0x1647C0) && is(g_manager, 0x31A42F8) && is(g_takeOff, 0x6DCB00), "found, at the expected addresses");
    if (missing) return 1;

    Make(g_gold, 0x1CF2B, 0x40); Make(g_silver, 0x3B97C, 0x40); Make(g_jade, 0x1234, 0x40); Make(g_cursed, 0xF82FE, 0x40);
    Make(g_gloves, 0x2345, 0x8); Make(g_boots, 0x3456, 0x80); Make(g_modGloves, 0x4567, 0x48);
    for (void*& f : g_table) f = reinterpret_cast<void*>(&Nothing);
    g_table[0x3F0 / 8] = reinterpret_cast<void*>(&Body);
    g_table[0x908 / 8] = reinterpret_cast<void*>(&Draw);
    g_table[0x38 / 8] = reinterpret_cast<void*>(&Effects);
    for (uint8_t* actor : { g_player_, g_guard }) { At<void*>(actor, 0) = g_table; At<uint8_t>(actor, 0x1A) = 0x3E; }
    void* player = g_player_;
    horse::g_player = &player;
    At<void*>(g_base, 0x31A42F8) = g_table;
    At<uint32_t>(g_base, 0x369AC98) = 2;
    At<uint8_t>(g_base, 0x31DF320) = 0;
    Stub(0x3BF580, &Null);      // the race's skin
    Stub(0x22B2E0, &Inventory);
    Stub(0x164C20, &Inventory);
    Stub(0x15A97DA, &Cast);
    Stub(0x6DD5B0, &No);
    Stub(0x6DCB00, &TakeOff);
    Stub(0x231280, &MarkWorn);
    Stub(0x2184D0, &Nothing);
    Stub(0x228110, &Nothing);
    Stub(0x15A743C, &Nothing);
    Stub(0x1E1FD0, &Null);
    Stub(0x6D4620, &No);
    Stub(0xCDE250, &Alloc);
    Stub(0xCE3250, &Nothing);   // lock and unlock
    Stub(0xCE3510, &Nothing);
    Stub(0x5BB3B0, &End);

    puts("The original game");
    Reset(); Own(g_gold); Own(g_silver); Own(g_gloves);
    Check(Wear(0) && Wear(2) && On({ 0, 2 }), "a ring and gloves");
    Check(Wear(1) && On({ 1, 2 }) && g_takenOff.size() == 1, "a second ring takes the first one off");

    puts("With the change");
    Check(Install(places), "installed");
    Reset(); Own(g_gold); Own(g_silver); Own(g_jade); Own(g_gloves); Own(g_boots);
    Check(Wear(3) && Wear(4) && Wear(0) && On({ 0, 3, 4 }), "one ring, gloves and boots");
    Check(Wear(1) && On({ 0, 1, 3, 4 }) && g_takenOff.empty(), "a second ring goes on, nothing comes off");
    Check(Wear(2) && On({ 1, 2, 3, 4 }) && g_takenOff.size() == 1, "a third ring replaces the older of the two");
    Check(Wear(0) && On({ 0, 2, 3, 4 }), "and again");
    TakeOff(g_table, nullptr, &g_gold, &g_owned[0].extra, 1, nullptr, false, false, false, false, nullptr);
    Check(On({ 2, 3, 4 }) && Wear(1) && On({ 1, 2, 3, 4 }), "take one off, put another on: still two");
    Own(g_gloves);
    Check(Wear(5) && On({ 1, 2, 4, 5 }), "new gloves still replace the old ones, with two rings on");

    puts("Two of the same kind");
    Reset(); Own(g_gold); Own(g_gold); Own(g_silver);
    Check(Wear(0) && Wear(1) && On({ 1 }), "a second gold ring replaces the first");
    Check(Wear(2) && On({ 1, 2 }), "a silver ring joins it");
    Check(Wear(0) && On({ 0, 2 }), "the other gold ring replaces the gold one, not the silver one");
    Check(Wear(2) && On({ 0, 2 }), "putting on a ring that is already worn keeps two");

    puts("After loading a game with two rings on");
    Reset(); Own(g_gold); Own(g_silver); Own(g_jade);
    g_owned[0].extra.bits[2] |= 0x40; g_owned[1].extra.bits[2] |= 0x40; Draw(nullptr, &g_silver);
    Check(Wear(2) && g_takenOff.size() == 1 && IsOn(2) && IsOn(0) != IsOn(1), "a third ring takes off exactly one");

    puts("A ring that cannot be taken off");
    Reset(); Own(g_cursed, true); Own(g_gold); Own(g_silver); Own(g_cursed);
    Check(Wear(0) && Wear(1) && On({ 0, 1 }), "another ring can join it");
    Check(Wear(2) && On({ 0, 2 }), "a third ring replaces the other one");
    Check(!Wear(3) && On({ 0, 2 }), "one of the same kind is refused");

    puts("What must not change");
    Reset(); Own(g_modGloves); Own(g_gold); Own(g_silver);
    Check(Wear(0) && Wear(1), "clothes that also cover the ring finger");
    Check(Wear(0) && !IsOn(1), "take the ring off when put on");
    Reset(); Own(g_gold); Own(g_silver);
    Check(Wear(0, g_guard) && Wear(1, g_guard) && On({ 1 }), "other characters wear one ring");
    Check(!g_alongside, "and the exception is over");

    puts("Enchantments, with the game's own code for ending them");
    static Effect fromGold, fromSilver;
    At<void*>(&fromGold, 0x58) = &g_gold; At<void*>(&fromSilver, 0x58) = &g_silver;
    g_effectList[0] = { reinterpret_cast<Extra*>(&fromGold), &g_effectList[1] };
    g_effectList[1] = { reinterpret_cast<Extra*>(&fromSilver), nullptr };
    static void* target = g_table;
    Real<void(void*, void*, bool)>(0x5D0DB0)(&target, &g_gold, true);
    Check(fromGold.ended && !fromSilver.ended, "taking off the gold ring keeps the silver ring's enchantment");
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
