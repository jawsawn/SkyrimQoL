// Uses chests and bodies with the game's own code from the real SkyrimSE.exe: from the use button, through the lock and
// ownership questions and the request for the container window, to the list of items and the function that moves each of
// them. Only the world around it is replaced: who owns what, lids, sounds, and the final "take it out of there".
// The addresses are for game version 1.7.104.0; the DLL itself does not use them.
#include "image.h"
#include "../src/lootall.h"
#include <string>
using namespace lootall;

static void Nothing() {}
static void* Null() { return nullptr; }
static float Weightless(void*) { return 0; }
static void* Allocate(void*, size_t size) { return calloc(1, size + 16); }
static void* AllocatePlain(size_t size) { return calloc(1, size + 16); }
static void Free(void*, void* p) { free(p); }
static int g_lists;  // memory in use for lists
static bool ListMemory(void* list, uint32_t count, uint32_t size) {
    ++g_lists;
    At<void*>(list, 8) = calloc(count, size);
    At<uint32_t>(list, 0x10) = count;
    return true;
}
static void FreeList(void* list) { --g_lists; free(At<void*>(list, 8)); At<void*>(list, 8) = nullptr; }

struct Item {
    uint8_t bytes[0x300] = {};
    std::string name;
    bool playable = true;
    static bool IsPlayable(void* self) { return reinterpret_cast<Item*>(self)->playable; }
    Item(const char* n, uint32_t id, uint8_t type = 0x20, bool canPlay = true) : name(n), playable(canPlay) {
        static void* table[0x100];
        for (void*& f : table) f = reinterpret_cast<void*>(&Null);
        table[0xC8 / 8] = reinterpret_cast<void*>(&IsPlayable);
        At<void*>(bytes, 0) = table;
        bytes[kType] = type;
        At<uint32_t>(bytes, kFormId) = id;
        if (type == 0x2A) At<void*>(bytes, 0xF8) = table;  // asked for "bound arrow"
    }
};
static Item g_gold("gold", 0xF), g_sword("sword", 0x100, 0x29), g_potion("potion", 0x101), g_arrow("arrow", 0x102, 0x2A), g_hidden("hidden", 0x103, 0x20, false),
    g_random("random loot", 0x104, 0x35), g_ruby("ruby", 0x105);
static Item* const g_items[] = { &g_gold, &g_sword, &g_potion, &g_arrow, &g_hidden, &g_random, &g_ruby };

struct Stack { void* item; void* extras; int32_t count; };
struct Stacks { Stack* stack; Stacks* next; };
struct Given { int32_t count; void* item; uint64_t unused; };
struct Moved { void* item; int32_t count, reason; void* to; };
static std::vector<Moved> g_moved;
static std::vector<int> g_batch;
static bool g_dead;

struct Thing {
    uint8_t ref[0x400] = {}, base[0x300] = {}, lock[0x20] = {};
    std::vector<Given> given;
    std::vector<Given*> pointers;
    std::vector<Stack> stacks;
    std::vector<Stacks> links;
    struct { Stacks* first; void* owner; float weight, armor; } inventory{};
    static bool IsDead(void*, bool) { return g_dead; }
    static void* Remove(void* self, void* handle, void* item, int32_t count, int32_t reason, void*, void* to, void*, void*) {
        for (Stack& s : reinterpret_cast<Thing*>(self)->stacks) if (s.item == item) s.count -= count;
        g_moved.push_back({ item, count, reason, to });
        g_batch.push_back(*g_game.batchMove);
        return handle;
    }
    Thing(bool person, std::vector<Given> put, std::vector<Stack> changes = {}) : given(put), stacks(changes) {
        static void* table[0x200];
        for (void*& f : table) f = reinterpret_cast<void*>(&Null);
        table[0x4C8 / 8] = reinterpret_cast<void*>(&IsDead);
        table[0x2B0 / 8] = reinterpret_cast<void*>(&Remove);
        At<void*>(ref, 0) = table;
        ref[kType] = person ? kActor : 0x3D;
        At<int>(ref, 0x28) = 1000;
        At<void*>(ref, 0x40) = base;
        At<void*>(base, 0) = FindFunctionTable(g_base, person ? ".?AVTESNPC@@" : ".?AVTESObjectCONT@@");
        At<void*>(base, 0xB0) = g_base + 0x18178E8;  // what happens when it has been opened
        base[kType] = person ? 0x2B : 0x1C;
        for (const Given& g : given) {  // every item has a line of its own, so that it can be taken out
            bool known = false;
            for (const Stack& s : stacks) known = known || s.item == g.item;
            if (!known && static_cast<Item*>(g.item) != &g_random) stacks.push_back({ g.item, nullptr, 0 });
        }
        for (Given& g : given) pointers.push_back(&g);
        const size_t contents = person ? 0x88 : 0x30;
        At<void*>(base, contents + 8) = pointers.data();
        At<uint32_t>(base, contents + 0x10) = static_cast<uint32_t>(pointers.size());
        links.resize(stacks.size());
        for (size_t i = 0; i < stacks.size(); ++i) links[i] = { &stacks[i], i + 1 < stacks.size() ? &links[i + 1] : nullptr };
        inventory.first = links.empty() ? nullptr : links.data();
        inventory.owner = ref;
    }
    Thing(const Thing&) = delete;
};

static uint8_t g_player[0x1000];
static void* g_playerTable[0x200];
static Thing* g_things[2];
static uint32_t* HandleOf(void* ref, uint32_t* out) { *out = ref == g_things[0]->ref ? 0x100001 : ref == g_things[1]->ref ? 0x100002 : 0; return out; }
static bool Lookup(uint32_t* handle, void** out) {
    Thing* t = *handle == 0x100001 ? g_things[0] : *handle == 0x100002 ? g_things[1] : nullptr;
    *out = t ? t->ref : nullptr;
    if (t) ++At<int>(t->ref, 0x28);
    return t != nullptr;
}
static void* Changes(void* list) { return &reinterpret_cast<Thing*>(static_cast<uint8_t*>(list) - 0x70)->inventory; }
static int NameLength(void* item) { return static_cast<int>(reinterpret_cast<Item*>(item)->name.size()); }
static void* FindForm(uint32_t id) { for (Item* i : g_items) if (At<uint32_t>(i->bytes, kFormId) == id) return i; return nullptr; }

static bool g_mine = true, g_menuOpen, g_shift, g_hasLock;
static bool IsMine() { return g_mine; }
static bool IsMenuOpen() { return g_menuOpen; }
static void* LockOf(void* ref) { return g_hasLock ? reinterpret_cast<Thing*>(ref)->lock : nullptr; }
static int g_windows, g_lockpicking, g_lids, g_alarms;
static uint32_t g_lid = 1;
static void AskForWindow(void*, void*, uint32_t type, void*) { g_windows += type == 1; }
static void Lockpicking() { ++g_lockpicking; }
static uint32_t LidState() { return g_lid; }
static void MoveLid(void* ref, void* user) { ++g_lids; g_lid = 3; if (user != g_player || !ref) g_lids += 100; }
static void Alarm() { ++g_alarms; }
static std::string g_said;
static void Notify(const char* text, const char*, bool) { g_said += std::string(g_said.empty() ? "" : "|") + text; }

static void Reset() {
    g_moved.clear(); g_batch.clear(); g_said.clear();
    g_windows = g_lockpicking = g_lids = g_alarms = 0;
    g_lid = 1;
    At<uint8_t>(g_player, kPlayerFlags) = 0;
}
static void Update(void*, float) {}
static void Frame() {
    static void** table = player::FunctionTable(g_base);
    At<void(__fastcall*)(void*, float)>(table, 0xAD * 8)(g_player, 0.01f);
}
static void Press(Thing& chest, bool shift, void* user = g_player) {  // the use button, on a container
    Reset();
    g_shift = shift;
    void** table = At<void**>(chest.base, 0);
    reinterpret_cast<bool(__fastcall*)(void*, void*, void*, uint8_t, void*, int32_t)>(table[0x37])(chest.base, chest.ref, user, 0, nullptr, 1);
}
static void OpenBody(Thing& body, bool shift, int mode = 0) {  // where using a body ends up
    Reset();
    g_shift = shift;
    Real<void __fastcall(void*, int)>(0x911FB0)(body.ref, mode);
}
static std::string Took() {
    std::string s;
    for (const Moved& m : g_moved) s += (s.empty() ? "" : ", ") + std::to_string(m.count) + " " + static_cast<Item*>(m.item)->name;
    return s;
}
static bool Untouched() { Frame(); return g_moved.empty() && g_said.empty() && g_lids == 0; }

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: lootall_test <SkyrimSE.exe>"), 2;
    g_threadData[0] = 0;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);

    puts("Finding the game code");
    CallHook ask;
    const char* missing = FindGame(g_base, ask);
    if (missing) printf("        not found: %s\n", missing);
    Check(!missing, "everything recognised");
    if (missing) return 1;
    const auto is = [](auto* p, uint32_t rva) { return reinterpret_cast<uint8_t*>(p) == g_base + rva; };
    Check(is(ask.call, 0x9120A8) && is(g_game.askForWindow, 0x1B47F0) && is(g_game.use, 0x281C10) && is(g_game.lookup, 0x17EBE0) && is(g_game.inventory, 0x22B2E0) &&
        is(g_game.contents, 0x2E8660) && is(g_game.prepareBody, 0x941130) && is(g_game.entryAt, 0x238940) && is(g_game.isListed, 0x914AF0) &&
        is(g_game.clearEntry, 0x228110) && is(g_game.freeEntry, 0x15A743C) && is(g_game.getCount, 0x228E80) && is(g_game.moveItem, 0x9120D0) &&
        is(g_game.lidState, 0x1DA110) && is(g_game.moveLid, 0x1D9590), "functions are the expected ones");
    Check(is(g_game.handle, 0x3256180) && is(g_game.noHandle, 0x219E55C) && is(g_game.mode, 0x32560B8) && is(g_game.player, 0x3230778) && is(g_game.batchMove, 0x3258AC8),
        "data addresses are the expected ones");
    bool rejected = true;
    for (uint32_t at : { 0x91205Au, 0x90FE41u, 0x9130BCu, 0x913F56u - 3, 0x914B0Bu, 0x913DE6u, 0x9120D0u, 0x746401u, 0x281C2Fu, 0x1E0A00u }) {
        g_base[at] ^= 1;
        CallHook other;
        if (!FindGame(g_base, other)) { printf("        a change at %X was not noticed\n", at); rejected = false; }
        g_base[at] ^= 1;
    }
    Check(rejected && !FindGame(g_base, ask), "any changed function is rejected, the restored code is accepted");

    At<void*>(g_base, 0x3230778) = At<void*>(g_base, 0x31DF300) = g_player;
    static uint8_t strings[0x1000];
    At<void*>(g_base, 0x21A05C8) = strings;
    for (void*& f : g_playerTable) f = reinterpret_cast<void*>(&Null);
    At<void*>(g_player, 0) = g_playerTable;
    g_player[kType] = kActor;
    Stub(0xCDE810, &Nothing);
    Stub(0xCDE250, &Allocate);
    Stub(0xCDE6A0, &Free);
    Stub(0x10B9F0, &AllocatePlain);
    Stub(0x15A743C, static_cast<void(*)(void*)>(&free));
    Stub(0xCE1010, &ListMemory);
    Stub(0xCE11F0, &FreeList);
    Stub(0x2F60C0, &HandleOf);
    Stub(0x17EBE0, &Lookup);
    Stub(0x164C20, &Changes);
    Stub(0x300CF0, &IsMine);
    Stub(0x11696E0, &Null);
    Stub(0x116E0D0, &IsMenuOpen);
    Stub(0x1B47F0, &AskForWindow);
    Stub(0x301360, &LockOf);
    Stub(0x94DC60, &Lockpicking);
    Stub(0x68BE80, &Null);       // is there a key?
    Stub(0x282480, &Nothing);    // the opening sound
    Stub(0x1DA110, &LidState);
    Stub(0x1D9590, &MoveLid);
    Stub(0x681DE0, &Alarm);
    Stub(0x1E5860, &FindForm);
    Stub(0x1E8420, &NameLength);
    Stub(0x154440, &Null);
    Stub(0x300440, &Null);       // its owner, for taking sounds
    Stub(0x747350, &Nothing);    // sounds
    Stub(0x915620, &Null);
    Stub(0x9151A0, &Nothing);
    Stub(0x941290, &Null);
    Stub(0x15A97DA, &Null);
    Stub(0x6D9400, &Nothing);
    Stub(0x1F37B0, &Weightless);
    g_shiftDown = [] { return g_shift; };

    const auto chestWith = [](std::vector<Given> put, std::vector<Stack> changes = {}) { return new Thing(false, put, changes); };
    g_things[1] = new Thing(true, { { 1, &g_sword, 0 }, { 14, &g_gold, 0 } });
    // 5 potions are placed in the chest, 2 were taken before; the arrows were added; random loot has become a ruby.
    const auto newChest = [&] { return g_things[0] = chestWith({ { 5, &g_potion, 0 }, { 1, &g_sword, 0 }, { 1, &g_random, 0 }, { 1, &g_hidden, 0 }, { 30, &g_gold, 0 } },
        { { &g_potion, nullptr, -2 }, { &g_arrow, nullptr, 12 }, { &g_ruby, nullptr, 1 } }); };
    Thing* chest = newChest();

    puts("The original game");
    Press(*chest, true);
    Check(g_windows == 1 && *g_game.mode == 0 && *g_game.handle == 0x100001, "using a chest asks for its window");
    const std::vector<uint8_t> before(g_base + 0x1000, g_base + 0x17C0000);
    Check(Install(g_base, ask), "the change is installed");
    size_t changed = 0;
    for (size_t i = 0; i < before.size(); ++i) changed += before[i] != g_base[0x1000 + i] && (0x1000 + i < 0x9120A9 || 0x1000 + i > 0x9120AC);
    Check(changed == 0, "only the one call has changed");
    CallHook again;
    Check(FindGame(g_base, again) != nullptr, "a second mod doing the same is noticed");
    player::g_update = &Update;
    hotkey::g_notify = &Notify;

    puts("The prompt");
    static std::string shown;
    static const char* itemName = "Barrel";
    static bool byTheftOnly;
    At<int(*)(char*, size_t, const char*)>(g_base, 0x17C91D8) = [](char* to, size_t size, const char* text) { return strcat_s(to, size, text); };
    At<int(*)(char*, size_t, const char*)>(g_base, 0x17C91F0) = [](char* to, size_t size, const char* text) { return strcpy_s(to, size, text); };
    At<const char*>(strings, 0x278) = "";
    Stub(0x15A97F8, &memset);
    Stub(0x2F08D0, static_cast<const char*(*)(void*)>([](void*) { return itemName; }));
    Stub(0x2F4A50, static_cast<bool(*)(void*)>([](void*) { return byTheftOnly; }));
    Stub(0x301580, &Null);
    Stub(0x180C10, &Null);
    Stub(0x75ADF0, &Null);
    Stub(0x69C120, &Null);
    static uint8_t settings[0x200];
    At<void*>(g_base, 0x31DF408) = settings;
    Stub(0x2676C0, static_cast<void(*)(void*, void**)>([](void*, void** out) { *out = nullptr; }));  // no rider
    for (uint32_t held : { 0x1665F0, 0x1667D0 }) Stub(held, static_cast<void(*)(void*, void**)>([](void*, void** out) { *out = nullptr; }));
    for (uint32_t unused : { 0x6AB8E0, 0x6ACD20, 0x6D3720, 0x3CCAA0 }) Stub(unused, &Null);
    Stub(0x127190, static_cast<void(*)(GameText*, const char*, const char*, const char*, const char*, const char*)>(
        [](GameText* out, const char* format, const char* a, const char* b, const char* c, const char* d) {
            char text[300];
            sprintf_s(text, format, a, b, c, d);
            shown = text;
            out->text = shown.c_str();
        }));
    Stub(0x2E8520, static_cast<int(*)(void*, bool, bool)>([](void* ref, bool, bool) { return static_cast<int>(reinterpret_cast<Thing*>(ref)->given.size()); }));
    const auto prompt = [&](Thing& t, bool shift) {
        g_shift = shift;
        shown.clear();
        GameText out{};
        reinterpret_cast<GetText_t>(At<void**>(t.base, 0)[0x260 / 8])(t.base, t.ref, &out, 0);
        std::string text = out.text ? out.text : "";
        for (char& ch : text) if (ch == '\n') ch = '|';
        return text;
    };
    g_dead = true;
    Check(prompt(*chest, true) == "Search|Barrel" && prompt(*g_things[1], true).rfind("Search|", 0) == 0, "the original game: \"Search\", with Shift too");
    Check(FindPrompt(g_base), "the prompt's code and words are found");
    Check(is(g_prompt.search, 0x20AD298) && is(g_prompt.takeAll, 0x20AD508) && is(g_prompt.empty, 0x20ADA48) && is(g_prompt.setText, 0x10D710) &&
        is(g_prompt.container, 0x281ED0) && is(g_prompt.person, 0x3C1000), "at the expected addresses");
    g_prompt.setText = [](GameText* out, const char* text, uint32_t) { shown = std::string(text); out->text = shown.c_str(); };
    Check(InstallPrompt(), "installed");
    Check(prompt(*chest, false) == "Search|Barrel" && prompt(*chest, true) == "Take All|Barrel", "a container: \"Take All\" while Shift is held");
    Check(prompt(*g_things[1], false).rfind("Search|", 0) == 0 && prompt(*g_things[1], true).rfind("Take All|Barrel", 0) == 0, "a dead body: the same");
    g_shift = false; Frame(); Reset(); Frame();
    const bool quiet = !(At<uint8_t>(g_player, kPlayerFlags) & 2);
    prompt(*chest, false); g_shift = true; Frame();
    const bool pressed = (At<uint8_t>(g_player, kPlayerFlags) & 2) != 0;
    Reset(); Frame();
    const bool held = !(At<uint8_t>(g_player, kPlayerFlags) & 2);
    g_shift = false; Frame();
    Check(quiet && pressed && held && (At<uint8_t>(g_player, kPlayerFlags) & 2), "it changes when Shift goes down or up, not all the time");
    byTheftOnly = true;
    Check(prompt(*chest, true) == "Steal from|Barrel", "\"Steal from\" stays");
    Reset(); g_shift = false; Frame(); 
    Check(!(At<uint8_t>(g_player, kPlayerFlags) & 2), "and needs no refreshing");
    byTheftOnly = false;
    g_hasLock = true; chest->lock[0x10] = 1;
    Check(prompt(*chest, true).rfind("Unlock|Barrel", 0) == 0, "\"Unlock\" stays");
    g_hasLock = false; chest->lock[0x10] = 0;
    Thing* const nothing = chestWith({});
    Check(prompt(*nothing, true) == "Search|Barrel|Empty", "an empty one stays as it is");
    {
        const auto given = g_things[1]->given;
        g_things[1]->given.clear();
        Check(prompt(*g_things[1], true) == "Search|Barrel|Empty", "nor does an empty body");
        g_things[1]->given = given;
    }
    itemName = "Search";
    Check(prompt(*chest, true) == "Take All|Search", "only the word itself is replaced, not the name");
    itemName = "Barrel";
    At<const char*>(g_base, 0x20AD298) = "Durchsuchen"; At<const char*>(g_base, 0x20AD508) = "Alles nehmen";
    Check(prompt(*chest, false) == "Durchsuchen|Barrel" && prompt(*chest, true) == "Alles nehmen|Barrel", "another language: its own words");
    At<const char*>(g_base, 0x20AD298) = "Search"; At<const char*>(g_base, 0x20AD508) = "Take All";
    At<const char*>(g_base, 0x20AD298 + 8) = "sOther";
    Check(!FindPrompt(g_base), "a word that is not where it should be: left alone");
    g_dead = false;

    puts("A chest");
    Press(*chest, false);
    Check(g_windows == 1 && Untouched(), "without Shift the window opens as always");
    Press(*chest, true);
    Check(g_windows == 0 && g_moved.empty(), "with Shift no window opens");
    const int references = At<int>(chest->ref, 0x28);
    Frame();
    printf("        took: %s\n        message: %s\n", Took().c_str(), g_said.c_str());
    int potions = 0, swords = 0, arrows = 0, rubies = 0, gold = 0, other = 0;
    for (const Moved& m : g_moved)
        (m.item == &g_potion ? potions : m.item == &g_sword ? swords : m.item == &g_arrow ? arrows : m.item == &g_ruby ? rubies : m.item == &g_gold ? gold : other) += m.count;
    Check(potions == 3 && swords == 1 && arrows == 12 && rubies == 1 && gold == 30 && other == 0 && g_moved.size() == 5, "everything the window would list is taken, nothing hidden");
    bool toPlayer = true, batch = true;
    for (const Moved& m : g_moved) toPlayer = toPlayer && m.to == g_player && m.reason == 4;
    for (int b : g_batch) batch = batch && b == 1;
    Check(toPlayer && batch && *g_game.batchMove == 0, "it goes to you, the way the window's Take All does it");
    Check(g_said == "Took 17 items and 30 gold", "one message says how much it was");
    Check(g_lids == 1, "the lid closes again");
    Check(At<uint8_t>(g_player, kPlayerFlags) == 2, "the text under the crosshair is refreshed");
    Check(*g_game.handle == *g_game.noHandle && At<int>(chest->ref, 0x28) == references, "nothing is left behind in memory");
    Reset();
    Frame();
    Check(Untouched(), "it happens once");
    Press(*chest, true);
    Frame();
    Check(g_moved.empty() && g_said == "Nothing to take" && g_lids == 1, "an empty chest says so and closes");

    puts("Compared with the game's own Take All");
    chest = newChest();
    Press(*chest, true);
    Frame();
    const std::vector<Moved> ours = g_moved;
    chest = newChest();
    Press(*chest, false);
    {
        std::vector<void*> entries;
        for (int i = 0; void* e = g_game.entryAt(g_game.inventory(chest->ref), i); ++i) {
            Filter filter{ chest->ref, 0, 0, true, false };
            if (g_game.isListed(&filter, e)) entries.push_back(e);
        }
        std::vector<std::vector<void*>> rows;
        for (void* e : entries) rows.push_back({ nullptr, e });
        std::vector<void*> pointers;
        for (auto& r : rows) pointers.push_back(r.data());
        static uint8_t list[0x80], menu[0x200];
        At<void*>(list, 0x38) = pointers.data();
        At<uint32_t>(list, 0x48) = static_cast<uint32_t>(pointers.size());
        At<void*>(menu, 0x48) = list;
        menu[0xB9] = 1;
        static uint32_t(*containerSide)(void*) = [](void*) -> uint32_t { return 0x400; };
        Stub(0x915090, containerSide);
        g_moved.clear();
        Real<void __fastcall(void*, bool)>(0x913D20)(menu, false);
    }
    bool same = ours.size() == g_moved.size() && !ours.empty();
    for (size_t i = 0; same && i < ours.size(); ++i) same = !memcmp(&ours[i], &g_moved[i], sizeof(Moved));
    Check(same, "same items, amounts, order, reason and receiver");

    puts("Locks, theft and other people");
    chest = newChest();
    g_hasLock = true;
    chest->lock[0x10] = 1;
    Press(*chest, true);
    Check(g_lockpicking == 1 && g_windows == 0 && Untouched(), "locked: lockpicking starts, nothing is taken");
    chest->lock[0x10] = 0;
    Press(*chest, true);
    Frame();
    Check(g_moved.size() == 5, "picked open: now it is emptied");
    g_hasLock = false;
    chest = newChest();
    g_mine = false;
    Press(*chest, true);
    Check(g_windows == 1 && *g_game.mode == 1 && Untouched() && g_alarms == 0, "\"Steal from\": the window opens, nothing is stolen");
    g_mine = true;
    static uint8_t someone[0x400];
    At<void*>(someone, 0) = g_playerTable;
    someone[kType] = kActor;
    Press(*chest, true, someone);
    Check(g_windows == 0 && Untouched(), "someone else using a chest while you hold Shift");
    g_menuOpen = true;
    Press(*chest, true);
    Check(g_windows == 0 && Untouched(), "a container window is already open");
    g_menuOpen = false;

    puts("Lids");
    g_lid = 3;
    Reset(); g_shift = true; g_lid = 3;
    void** slots = At<void**>(chest->base, 0);
    reinterpret_cast<bool(__fastcall*)(void*, void*, void*, uint8_t, void*, int32_t)>(slots[0x37])(chest->base, chest->ref, g_player, 0, nullptr, 1);
    Check(g_lids == 1 && g_windows == 0 && (Frame(), g_moved.empty()), "a closed lid opens first");
    g_shift = false;  // let go while it opens
    g_lids = 0;
    g_lid = 2;
    Real<void __fastcall(void*, void*, void*)>(0x282130)(nullptr, chest->ref, g_player);
    Frame();
    Check(g_moved.size() == 5 && g_windows == 0, "Shift counts when you press the button, not when the lid is open");
    Check(g_lids == 0, "a lid still on its way up is left alone");
    Frame();
    g_lid = 1;
    Frame();
    Check(g_lids == 1, "and closed once it is open");
    Frame();
    Check(g_lids == 1, "only once");
    chest = newChest();
    Reset(); g_shift = false;
    Press(*chest, false);
    Reset(); g_shift = true;
    Real<void __fastcall(void*, void*, void*)>(0x282130)(nullptr, chest->ref, g_player);
    Check(g_windows == 1 && Untouched(), "pressing Shift only after the button does nothing");

    puts("Bodies and people");
    Thing& body = *g_things[1];
    g_dead = true;
    OpenBody(body, false);
    Check(g_windows == 1 && Untouched(), "without Shift the window opens as always");
    OpenBody(body, true, 2);
    Check(g_windows == 1 && Untouched(), "pickpocketing: normal window");
    OpenBody(body, true, 3);
    Check(g_windows == 1 && Untouched(), "a follower's things: normal window");
    g_lid = 0;
    OpenBody(body, true);
    g_lid = 0;
    Frame();
    printf("        took: %s\n", Took().c_str());
    Check(g_windows == 0 && g_said == "Took 1 item and 14 gold" && g_lids == 0, "a dead body is emptied");

    puts("Things changing at the last moment");
    chest = newChest();
    Press(*chest, true);
    *g_game.mode = 1;
    Check(Untouched(), "another window was asked for in between");
    Press(*chest, true);
    *g_game.handle = 0x100002;
    Check(Untouched(), "a different container in between");
    Press(*chest, true);
    InterlockedExchange(&g_wanted, 0x100009);
    *g_game.handle = 0x100009;
    Check(Untouched(), "it is no longer there");

    puts("Messages");
    Check(Describe({ 1, 0 }) == "Took 1 item" && Describe({ 2, 0 }) == "Took 2 items" && Describe({ 0, 5 }) == "Took 5 gold" && Describe({ 0, 0 }) == "Nothing to take",
        "one item, several, only gold, nothing");

    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
