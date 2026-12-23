// Opens containers with the game's own code from the real SkyrimSE.exe and looks at which names it makes red: with and
// without the fix. The addresses are for game version 1.7.104.0; the DLL itself does not use them.
#include "image.h"
#include "../src/rednamefix.h"
#include <map>
#include <string>
using namespace rednamefix;

static void* Null() { return nullptr; }
constexpr size_t kType = 0x1A;
constexpr uint8_t kPerson = 0x2B, kFaction = 0x0B, kChest = 0x1C, kActor = 0x3E;

struct Form {
    alignas(8) uint8_t at[0x400] = {};
    Form(uint8_t type, uint32_t id) { at[kType] = type; At<uint32_t>(at, 0x14) = id; }
};

static uint8_t g_player[0x1000], g_strings[0x1000];
static void *g_playerTable[0x200], *g_otherTable[0x200];
static std::map<void*, void*> g_owners;  // by list of extra data
static void* OwnExtra(void* extras) { const auto it = g_owners.find(extras); return it == g_owners.end() ? nullptr : it->second; }
static bool g_member;
static bool IsMember(void*, void*) { return g_member; }

// One container window with things in it.
struct Extras { void* first; void* next; };
struct Stack { void* object; Extras* extras; int price; };
struct Row { void* unused; Stack* stack; };
static void* g_container;
static std::vector<bool> g_red;
static bool Lookup(uint32_t*, void** out) { *out = g_container; At<int>(g_container, 0x28) = 5; return g_container != nullptr; }
static int PriceOf(Stack* s) { return s->price; }
static int AnyItem(void*) { return 0x3FF00; }
static bool SetMember(void*, void*, const char* name, void* value, bool) {
    if (strcmp(name, "isStealing") == 0) g_red.push_back(At<bool>(value, 0x10));
    return true;
}
static uint32_t* HandleOf(void*, uint32_t* out) { *out = 1; return out; }

static int Window() { return At<int>(g_base, 0x32560B8); }

// Which names are red, one letter for each: R or -.
static std::string Open(Form& container, std::vector<Stack> things, int kind = 0) {
    g_container = container.at;
    Real<void __fastcall(void*, int)>(0x911FB0)(container.at, kind);  // the game decides whether it is stealing
    std::vector<Row> rows;
    for (Stack& s : things) rows.push_back({ nullptr, &s });
    // What the list reads of a row, the rest is left to the stubs.
    std::vector<std::vector<uint8_t>> memory(rows.size(), std::vector<uint8_t>(0x40));
    std::vector<void*> list;
    for (size_t i = 0; i < rows.size(); ++i) { At<void*>(memory[i].data(), 8) = rows[i].stack; list.push_back(memory[i].data()); }
    struct { void** rows; void* unused; uint32_t count; } array{ list.data(), nullptr, static_cast<uint32_t>(list.size()) };
    struct { uint32_t handle; bool trade; } from{ 1, Window() == 3 };
    g_red.clear();
    Real<int __fastcall(void*, void*)>(0x9143F0)(&array, &from);
    std::string s;
    for (bool red : g_red) s += red ? 'R' : '-';
    return s;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: rednamefix_test <SkyrimSE.exe>"), 2;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);

    puts("Finding the game code");
    CallHook hook;
    const char* missing = FindGame(g_base, hook);
    if (missing) printf("        not found: %s\n", missing);
    Check(!missing, "everything recognised");
    if (missing) return 1;
    const auto is = [](const void* p, uint32_t rva) { return p == g_base + rva; };
    Check(is(hook.call, 0x914513) && is(reinterpret_cast<void*>(g_game.ownerOf), 0x300440) && is(g_game.window, 0x32560B8) && is(g_game.player, 0x3230778),
        "at the expected addresses");
    bool rejected = true;
    for (uint32_t at : { 0x9144C9u, 0x914507u, 0x91452Cu, 0x914558u, 0x1971BA0u, 0x300444u, 0x75B15Bu, 0x69DCD3u, 0x912052u, 0x912083u, 0x912089u, 0x912072u }) {
        g_base[at] ^= 1;
        CallHook other;
        if (!FindGame(g_base, other)) { printf("        a change at %X was not noticed\n", at); rejected = false; }
        g_base[at] ^= 1;
    }
    Check(rejected && !FindGame(g_base, hook), "any changed function is rejected, the restored code is accepted");

    // The world around it.
    for (void*& f : g_playerTable) f = reinterpret_cast<void*>(&Null);
    for (void*& f : g_otherTable) f = reinterpret_cast<void*>(&Null);
    g_playerTable[0x7C8 / 8] = reinterpret_cast<void*>(&IsMember);
    Form you(kPerson, 7);
    At<void*>(g_player, 0) = g_playerTable;
    g_player[kType] = kActor;
    At<void*>(g_player, kBase) = you.at;
    At<void*>(g_base, 0x3230778) = At<void*>(g_base, 0x31DF300) = g_player;
    At<void*>(g_base, 0x21A05C8) = g_strings;
    for (uint32_t no : { 0x11696E0u, 0x116E0D0u, 0x1B47F0u, 0x1644B0u, 0x300AB0u, 0x164600u, 0x69D3C0u, 0x1F3560u }) Stub(no, &Null);  // a container costs nothing
    Stub(0x164570, &OwnExtra);
    Stub(0x2F60C0, &HandleOf);
    Stub(0x17ED00, &Lookup);
    Stub(0x2289C0, &PriceOf);
    Stub(0x915090, &AnyItem);
    Stub(0xCF8350, &SetMember);
    // What friends may take: 25 gold.
    static struct { void* unused; int value; } friendsLimit{ nullptr, 25 }, strangersLimit{ nullptr, 0 };
    for (int i = 0; i < 4; ++i) At<void*>(g_base, 0x209A600 + i * 8) = nullptr;
    At<void*>(g_base, 0x209A600) = &friendsLimit;
    At<void*>(g_base, 0x209A620) = &strangersLimit;

    // Two households. You have a friend in the first.
    static Form friends(kFaction, 0x100), strangers(kFaction, 0x101), person(kPerson, 0x102);
    At<uint32_t>(friends.at, 0x58) = At<uint32_t>(strangers.at, 0x58) = 1 << 15;
    static uint64_t end;
    static struct { void* who; uint16_t friends[4]; void* next; } known{ friends.at, { 1, 0, 0, 0 }, &end };
    At<uint32_t>(g_player, 0x464) = 1;
    At<void*>(g_player, 0x470) = &end;
    At<void*>(g_player, 0x480) = &known;

    static Form chestBase(kChest, 0x200), chest(0x3D, 0x201);
    At<void*>(chest.at, 0) = g_otherTable;
    At<void*>(chest.at, kBase) = chestBase.at;
    void* const chestOwner = chest.at + 0x70;
    // Cheap, dear, dear and someone's own, dear and your own.
    static Form theirs(0, 0), yours(0, 0);
    g_owners[theirs.at] = person.at;
    g_owners[yours.at] = you.at;
    static Extras theirsList{ theirs.at, nullptr }, yoursList{ yours.at, nullptr };
    const std::vector<Stack> things{ { nullptr, nullptr, 10 }, { nullptr, nullptr, 500 }, { nullptr, &theirsList, 500 }, { nullptr, &yoursList, 500 } };

    puts("The game without the fix");
    g_owners[chestOwner] = friends.at;
    std::string s = Open(chest, things);
    printf("        a friend's chest: kind %d, %s\n", Window(), s.c_str());
    Check(Window() == 0 && s == "-RR-", "a friend's chest is free to take from, but dear things are red: the bug");
    g_owners.erase(chestOwner);
    s = Open(chest, things);
    Check(Window() == 0 && s == "----", "in a chest without an owner nothing is ever red");
    g_owners[chestOwner] = friends.at;

    puts("With the fix");
    Check(Install(hook), "installed");
    CallHook second;
    Check(FindGame(g_base, second) != nullptr, "code that is already changed is left alone");
    s = Open(chest, things);
    Check(Window() == 0 && s == "--R-", "a friend's chest: only what belongs to someone else is red");
    At<void*>(chest.at, 0) = g_otherTable;
    g_owners[chestOwner] = strangers.at;
    s = Open(chest, things);
    Check(Window() == 1 && s == "RRR-", "a stranger's chest (\"Steal from\"): as before, all but your own is red");
    g_owners[chestOwner] = person.at;
    s = Open(chest, things);
    Check(Window() == 1 && s == "RRR-", "a chest that belongs to one person: as before");
    g_owners[chestOwner] = friends.at;
    Check(Open(chest, things) == "--R-", "and a friend's chest after it");
    g_owners[chestOwner] = strangers.at;
    g_member = true;
    s = Open(chest, things);
    Check(Window() == 0 && s == "--R-", "a chest of a group you belong to: not red");
    g_member = false;
    g_owners.erase(chestOwner);
    s = Open(chest, things);
    Check(Window() == 0 && s == "----", "a chest without an owner: never red, as before");
    g_owners[chestOwner] = you.at;
    Check(Open(chest, things) == "--R-", "your own chest: the same");

    static Form man(kActor, 0x300);
    At<void*>(man.at, 0) = g_otherTable;
    At<void*>(man.at, kBase) = person.at;
    s = Open(man, things, 2);
    Check(Window() == 2 && s == "RRR-", "pickpocketing: as before");
    s = Open(man, things, 3);
    Check(Window() == 3 && s == "----", "trading with a follower: never red, as before");
    g_otherTable[0x4C8 / 8] = reinterpret_cast<void*>(static_cast<bool(*)()>([] { return true; }));
    s = Open(man, things);
    Check(Window() == 0 && s == "----", "a dead body: never red, as before");

    At<void*>(g_base, 0x3230778) = nullptr;
    At<int>(g_base, 0x32560B8) = 0;
    g_owners[chestOwner] = strangers.at;
    Check(HookOwnerOf(chest.at) == strangers.at, "without a player the game's own answer is used");
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
