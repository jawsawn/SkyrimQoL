// Runs the forge upgrades on the real SkyrimSE.exe code: the game's own forge menu makes its list, shows the
// names, checks the materials and makes the selected item, with a made-up inventory and set of records.
// Replaced: the menu's screen (Flash), sounds, messages, and the two functions that move items in and out.
// The addresses are for game version 1.7.104.0; the DLL itself does not use them.
#include "gamedata.h"
#include "../src/forgeupgrade.h"
using namespace forgeupgrade;


// ---- records and items

static void* Vtable(const char* type, uint32_t offset) {  // the function table a class has at this offset
    static std::map<std::pair<std::string, uint32_t>, void*> known;
    void*& table = known[{ type, offset }];
    if (table) return table;
    uint8_t* info = nullptr;
    ForEachSection(g_base, IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ, [&](uint8_t* p, size_t size) {
        for (size_t i = 0x10; !info && i + strlen(type) < size; i += 8) if (!strcmp(reinterpret_cast<char*>(p) + i, type)) info = p + i - 0x10;
    });
    ForEachSection(g_base, IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ, [&](uint8_t* p, size_t size) {
        for (size_t i = 0; !table && i + 24 <= size; i += 4) {
            uint8_t* at = p + i;
            if (At<uint32_t>(at, 0) != 1 || At<uint32_t>(at, 4) != offset || At<uint32_t>(at, 12) != static_cast<uint32_t>(info - g_base) ||
                At<uint32_t>(at, 20) != static_cast<uint32_t>(at - g_base)) continue;
            ForEachSection(g_base, IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ, [&](uint8_t* q, size_t n) {
                for (size_t j = 0; !table && j + 16 <= n; j += 8) if (At<uint8_t*>(q + j, 0) == at) table = q + j + 8;
            });
        }
    });
    return table;
}

static uint8_t* Item(const std::string& file, uint32_t id, const char* name, bool armor) {
    auto* item = static_cast<uint8_t*>(calloc(1, 0x300));
    const char* type = armor ? ".?AVTESObjectARMO@@" : ".?AVTESObjectWEAP@@";
    At<void*>(item, 0) = Vtable(type, 0);
    At<void*>(item, 0x30) = Vtable(type, 0x30);  // the part with the name
    At<void*>(item, armor ? 0x1D8 : 0x140) = Vtable(type, armor ? 0x1D8 : 0x140);
    At<uint8_t>(item, 0x1A) = armor ? 0x1A : 0x29;
    At<const char*>(item, 0x38) = name;
    if (id) ::Add(file, id, item);
    return item;
}

struct Keyword { uint8_t data[0x28] = {}; Keyword(uint32_t id) { data[0x1A] = 4; At<uint32_t>(data, 0x14) = id; } };
static Keyword g_forge(0x88105), g_tanning(0x7866A);
static std::vector<void*> g_gameRecipes;

static uint8_t* GameRecipe(void* result, void* bench, void* material, int amount) {
    auto* r = static_cast<uint8_t*>(calloc(1, 0x58));
    auto* m = new Material{ amount, 0, material };
    At<void*>(r, 0) = g_base + 0x180BDF0;
    At<void*>(r, 0x20) = Vtable(".?AVBGSConstructibleObject@@", 0x20);
    At<uint8_t>(r, 0x1A) = 0x31;
    At<uint32_t>(r, 0x14) = 0x1000 + static_cast<uint32_t>(g_gameRecipes.size());
    At<void*>(r, 0x28) = new void*(m);
    At<uint32_t>(r, 0x30) = 1;
    At<void*>(r, 0x40) = result;
    At<void*>(r, 0x48) = bench;
    At<uint16_t>(r, 0x50) = 1;
    g_gameRecipes.push_back(r);
    return r;
}

// ---- the player and the inventory

static uint8_t g_playerObject[0x1000], g_playerBase[0x200], g_changes[0x40];
static void* g_playerTable[0x200];
static Node g_firstEntry;
struct Move { void* item; int count; void* extra; };
static std::vector<Move> g_out, g_in;
static std::vector<uint32_t> g_changed;
static std::vector<std::string> g_messages;
static bool g_removeFails;
static int g_xp;

struct Extra { void** table; Extra* next; uint8_t data[0x20]; };
template <int kExtraType> static void* ExtraTable() {
    static void* table[] = { reinterpret_cast<void*>(&Nothing), reinterpret_cast<void*>(static_cast<uint32_t(*)()>([] { return static_cast<uint32_t>(kExtraType); })),
        reinterpret_cast<void*>(&Nothing), reinterpret_cast<void*>(&Nothing) };
    return table;
}
struct ExtraList { void* table; Extra* first; uint8_t* bits; uint64_t lock; };
static void SetExtra(ExtraList* list, int type, void* table, const void* data = nullptr, size_t size = 0) {
    auto* e = static_cast<Extra*>(calloc(1, sizeof(Extra)));
    e->table = static_cast<void**>(table);
    if (data) memcpy(e->data, data, size);
    e->next = list->first;
    list->first = e;
    list->bits[type >> 3] |= 1 << (type & 7);
}
static ExtraList* NewList() {
    auto* list = static_cast<ExtraList*>(calloc(1, sizeof(ExtraList)));
    list->table = g_base + 0x17E99A8;
    list->bits = static_cast<uint8_t*>(calloc(1, 0x20));
    return list;
}
struct How { float quality = 0; bool worn = false, quest = false; int amount = 1; bool special = true; };
static ExtraList* Give(void* item, How how = { 0, false, false, 1, false }) {
    Entry* entry = const_cast<Entry*>(FindEntry(item));
    if (!entry) {
        entry = static_cast<Entry*>(calloc(1, 0x18));
        entry->item = item;
        if (!g_firstEntry.value) g_firstEntry.value = entry;
        else { auto* n = new Node{ entry, g_firstEntry.next }; g_firstEntry.next = n; }
    }
    entry->count += how.amount;
    if (!how.special) return nullptr;
    ExtraList* list = NewList();
    if (how.quality) SetExtra(list, 0x25, ExtraTable<0x25>(), &how.quality, 4);
    if (how.worn) SetExtra(list, 0x16, ExtraTable<0x16>());
    if (how.quest) SetExtra(list, 0x88, ExtraTable<0x88>());
    if (const int16_t n = static_cast<int16_t>(how.amount); n > 1) SetExtra(list, 0x24, ExtraTable<0x24>(), &n, 2);
    if (!entry->extras) entry->extras = new Node{};
    if (!entry->extras->value) entry->extras->value = list;
    else entry->extras->next = new Node{ list, entry->extras->next };
    return list;
}
static void EmptyInventory() { g_firstEntry = {}; }
static float QualityOf(void* item) { const Entry* e = FindEntry(item); return e ? Real<float(const void*)>(0x2287C0)(e) : -9.0f; }

static void* RemoveItem(void*, uint32_t* handle, void* item, int count, int reason, ExtraList* extra, void* to, void* place, void* turn) {
    g_out.push_back({ item, count, extra });
    *handle = 0;
    Check(!reason && !to && !place && !turn, "removed the way the game's own recipes do");
    if (g_removeFails) return handle;
    for (Node *node = &g_firstEntry, *before = nullptr; node; before = node, node = node->next) {
        auto* entry = static_cast<Entry*>(node->value);
        if (!entry || entry->item != item) continue;
        entry->count -= count;
        int amount = 1;
        if (extra && (extra->bits[4] & 0x10)) for (Extra* e = extra->first; e; e = e->next) if (e->table == ExtraTable<0x24>()) amount = --At<int16_t>(e->data, 0), ++amount;
        if (extra && amount == 1) for (Node *x = entry->extras, *px = nullptr; x; px = x, x = x->next) if (x->value == extra) {
            if (px) px->next = x->next; else if (x->next) *x = *x->next; else x->value = nullptr;
            break;
        }
        if (entry->count) return handle;
        if (before) before->next = node->next; else if (node->next) *node = *node->next; else node->value = nullptr;
        return handle;
    }
    return handle;
}
static void AddItem(void*, void* item, void* extra, int count, void* from) {
    g_in.push_back({ item, count, extra });
    Check(!extra && !from, "added the way the game's own recipes do");
    Give(item, { 0, false, false, count, false });
}
static void Changed(void*, uint32_t what) { g_changed.push_back(what); }
static void UseSkill(void*, int skill, float, void*, int) { g_xp += skill == 16 ? 1 : 100; }
static bool QuestNeedsIt(void* aliases) { return aliases != nullptr; }

// ---- the menu

struct Value { void* owner; uint32_t type, unused; union { const char* text; double number; void* pointer; }; };
struct Row { std::string text; std::vector<int> flags; };
static uint8_t g_menu[0x400], g_furniture[0x200];
static void *g_bench, *g_movieTable[0x40], *g_movie[4], *g_furnitureTable[8];
static std::vector<Row> g_rows;
static std::string g_materials;

static bool HasKeyword(void*, void* keyword) { return keyword == g_bench; }
static void MakeObject(void*, Value* value) { g_rows.push_back({}); value->type = 6; value->pointer = &g_rows; }
static bool SetMember(void*, void*, const char* name, const Value* value, bool) {
    if (!g_rows.empty() && !strcmp(name, "text")) g_rows.back().text = value->text;
    return true;
}
static void* Alloc(void*, size_t size) { return calloc(1, size); }
static uint8_t* Zeros() { static uint8_t zeros[0x1000]; return zeros; }
static float Xp(void*) { return 10; }
static void* Message(void* item, int count, bool, bool, const char*) {
    g_messages.push_back(std::to_string(count) + " " + Real<const char*(void*)>(0x1E8460)(item));
    return nullptr;
}
static void* NoHandle(void*, uint32_t* out) { *out = 0; return out; }

struct RecipeRow { uint8_t* recipe; uint32_t filter, unused; };
static RecipeRow* Rows() { return At<RecipeRow*>(g_menu, 0x100); }
static uint32_t RowCount() { return At<uint32_t>(g_menu, 0x110); }

static void OpenMenu(void* bench) {
    g_bench = bench;
    memset(g_menu, 0, sizeof(g_menu));
    At<void*>(g_menu, 0x18) = g_movie;
    At<void*>(g_menu, 0x20) = g_furniture;
    At<uint32_t>(g_menu, 0x58) = 8;  // the list on the screen exists
    g_rows.clear();
    Real<void(void*)>(0x924540)(g_menu);
}
static std::string List() {  // names as shown, in the order of the menu
    std::string s;
    for (const Row& row : g_rows) s += (s.empty() ? "" : ", ") + row.text;
    return s;
}
static bool Select(void* result) {
    for (uint32_t i = 0; i < RowCount(); ++i) if (At<void*>(Rows()[i].recipe, 0x40) == result) { At<uint32_t>(g_menu, 0x148) = i; return true; }
    return false;
}
static bool CanMake() { return Real<bool(void*)>(0x25E420)(Rows()[At<uint32_t>(g_menu, 0x148)].recipe); }
static void Make() {
    g_out.clear(); g_in.clear(); g_changed.clear(); g_messages.clear(); g_rows.clear();
    g_xp = 0;
    Real<void(void*)>(0x9225F0)(g_menu);
}
static std::string Materials() {  // what the menu shows on the right for the selected recipe
    struct Line { const char* name; int have, need; };
    struct { Line* data; uint32_t capacity, unused; uint32_t count, unused2; void* changes; } lines{};
    lines.changes = g_changes;
    Real<bool(void*, void*)>(0x917A90)(Rows()[At<uint32_t>(g_menu, 0x148)].recipe, &lines);
    std::string s;
    for (uint32_t i = 0; i < lines.count; ++i)
        s += std::string(lines.data[i].name) + " " + std::to_string(lines.data[i].have) + "/" + std::to_string(lines.data[i].need);
    return s;
}
static void SetLevel(int level) { At<uint16_t>(g_playerBase, 0x40) = static_cast<uint16_t>(level); }
static void* Chillrend(int version) { static const uint32_t ids[] = { 0xF8313, 0xF8314, 0xF8315, 0xF8316, 0xF8317, 0xF8318 }; return Named("Skyrim.esm", ids[version]); }

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: forgeupgrade_test <SkyrimSE.exe>"), 2;
    g_threadData[0] = 0;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);

    puts("Finding the game code");
    Places at{};
    const bool found = FindGame(g_base, at);
    Check(found, "everything found, and it all agrees");
    if (!found) return 1;
    const auto is = [](auto fn, uint32_t rva) { return reinterpret_cast<uint8_t*>(fn) == g_base + rva; };
    Check(is(at.getData, 0x924590) && is(at.create, 0x922633) && is(at.resultName, 0x918194) && is(at.materialName, 0x917B03) && is(g_player, 0x3230778) &&
        is(g_getLevel, 0x6797A0) && is(g_getInventory, 0x22B2C0) && is(g_isQuestItem, 0x172D30) && is(g_getExtra, 0x17E840) && is(g_getExtraCount, 0x1648F0) &&
        is(g_getQuality, 0x1648C0) && is(g_setQuality, 0x23EE00) && is(g_create, 0x25E4E0) && is(g_getName, 0x1E8460), "at the expected addresses");

    StartData();
    At<void*>(g_base, 0x17C8A50) = reinterpret_cast<void*>(&__RTDynamicCast);
    At<void*>(g_base, 0x17C8A28) = reinterpret_cast<void*>(&memset);
    At<void*>(g_base, 0x17C8A30) = reinterpret_cast<void*>(&memmove);
    At<void*>(g_base, 0x17C8A38) = reinterpret_cast<void*>(&memcpy);
    At<void*>(g_base, 0x17C8440) = reinterpret_cast<void*>(&GetCurrentThreadId);
    Stub(0xCDE810, &Nothing);  // memory
    Stub(0xCDE250, &Alloc);
    Stub(0xCDE6A0, &Nothing);
    Stub(0xCE32D0, &Nothing);  // lock and unlock for changes
    Stub(0xCE3520, &Nothing);
    Stub(0xCF5A40, &Nothing);  // the screen
    Stub(0xCF72B0, &Nothing);
    Stub(0xCF8350, &SetMember);
    Stub(0xCF6890, &Nothing);
    Stub(0xCF6AB0, &Nothing);
    Stub(0x918C30, &Nothing);
    Stub(0x9283D0, &Nothing);
    Stub(0x935D60, &Message);
    Stub(0x421BE0, &Xp);
    Stub(0x1C8530, &Zeros);
    Stub(0x725300, &NoHandle);
    Stub(0x17ED00, &Nothing);
    Stub(0x2F3B70, &Nothing);
    Stub(0x530710, &Nothing);
    Stub(0x36DC90, &Nothing);
    Stub(0x5339B0, &Nothing);
    Stub(0x924920, &Nothing);
    Stub(0x9242D0, &Nothing);
    Stub(0x9920A0, &Nothing);
    Stub(0x188780, &QuestNeedsIt);
    for (void*& f : g_movieTable) f = reinterpret_cast<void*>(&Nothing);
    g_movieTable[0x68 / 8] = reinterpret_cast<void*>(&MakeObject);
    g_movie[0] = g_movieTable;
    for (void*& f : g_furnitureTable) f = reinterpret_cast<void*>(&HasKeyword);
    At<void*>(g_furniture, 0x90) = g_furnitureTable;
    At<uint8_t>(g_furniture, 0xE1) = 16;  // trains smithing

    for (void*& f : g_playerTable) f = reinterpret_cast<void*>(&Nothing);
    g_playerTable[0x2B0 / 8] = reinterpret_cast<void*>(&RemoveItem);
    g_playerTable[0x2D0 / 8] = reinterpret_cast<void*>(&AddItem);
    At<void*>(g_playerTable, 0x50) = reinterpret_cast<void*>(&Changed);
    static void* playerTable[0x200];
    memcpy(playerTable, g_playerTable, sizeof(g_playerTable));
    playerTable[0x7B8 / 8] = reinterpret_cast<void*>(&UseSkill);
    At<void*>(g_playerObject, 0) = playerTable;
    At<void*>(g_playerObject, 0x40) = g_playerBase;
    auto* playerExtras = reinterpret_cast<ExtraList*>(g_playerObject + 0x70);
    playerExtras->bits = static_cast<uint8_t*>(calloc(1, 0x20));
    void* changes = g_changes;
    SetExtra(playerExtras, 0x15, ExtraTable<0x15>(), &changes, 8);
    At<void*>(g_changes, 0) = &g_firstEntry;
    *g_player = g_playerObject;

    *records::g_records = g_data;
    for (const char* name : { "Skyrim.esm", "Update.esm", "Dawnguard.esm", "HearthFires.esm", "Dragonborn.esm" }) File(name);
    Add("Skyrim.esm", 0x88105, g_forge.data);
    for (const Gear& gear : kGear)
        for (const Version& v : gear.versions)
            if (v.level) Item(gear.file, v.id, v.id >= 0xF8313 && v.id <= 0xF8318 ? "Chillrend" : v.id == 0x5DB86 || v.id == 0xFCC0E || v.id == 0xFCC0F ? "Nightingale Armor" : "Other Gear",
                v.id == 0x5DB86 || v.id == 0xFCC0E || v.id == 0xFCC0F);
    void* ingot = Item("Skyrim.esm", 0, "Iron Ingot", false);
    void* dagger = Item("Skyrim.esm", 0, "Iron Dagger", false);
    void* zweihander = Item("Skyrim.esm", 0, "Zweihander", false);
    void* leather = Item("Skyrim.esm", 0, "Leather", false);
    GameRecipe(zweihander, g_forge.data, ingot, 5);
    GameRecipe(dagger, g_forge.data, ingot, 1);
    GameRecipe(leather, g_tanning.data, ingot, 1);
    At<void*>(g_data, 0x4A8) = g_gameRecipes.data();
    At<uint32_t>(g_data, 0x4B8) = static_cast<uint32_t>(g_gameRecipes.size());
    const std::vector<void*> recipesBefore = g_gameRecipes;
    uint8_t dataBefore[sizeof(g_data)];
    memcpy(dataBefore, g_data, sizeof(g_data));

    puts("The game's own menu, before the change");
    SetLevel(50);
    Give(ingot, { 0, false, false, 3, false });
    Give(Chillrend(0));
    OpenMenu(g_forge.data);
    Check(List() == "Iron Dagger, Zweihander", "shows its two recipes");
    if (g_failures) return printf("        list: %s\nFAILED\n", List().c_str()), 1;

    puts("With the forge upgrades");
    Check(forgeupgrade::Install(at), "installed");
    EmptyInventory();
    Give(ingot, { 0, false, false, 3, false });
    OpenMenu(g_forge.data);
    Check(List() == "Iron Dagger, Zweihander" && RowCount() == 2, "nothing is added without leveled gear");
    Check(Select(dagger) && CanMake(), "the game's own recipe can be made");
    Make();
    Check(g_out.size() == 1 && g_out[0].item == ingot && g_in.size() == 1 && g_in[0].item == dagger, "and works as before");

    Give(Chillrend(1));
    OpenMenu(g_forge.data);
    Check(List() == "Chillrend (level 19), Iron Dagger, Zweihander", "Chillrend level 11 can become level 19");
    Check(Rows()[0].filter == 0x40000000, "in a category that is always there");
    Check(Select(Chillrend(2)) && CanMake(), "the menu says it can be made");
    Check(Materials() == "Chillrend (level 11) 1/1", "needs only the old one");
    Make();
    Check(g_out.size() == 1 && g_out[0].item == Chillrend(1) && g_out[0].count == 1, "one old version is removed");
    Check(g_in.size() == 1 && g_in[0].item == Chillrend(2) && g_in[0].count == 1, "one new version is added");
    Check(!Count(Chillrend(1)) && Count(Chillrend(2)) == 1 && Count(ingot) == 2, "nothing else is used");
    Check(QualityOf(Chillrend(2)) == 1.0f && g_changed.empty(), "a normal one stays normal");
    Check(g_messages.size() == 1 && g_messages[0] == "1 Chillrend" && g_xp == 1, "the game shows its message and gives smithing experience");
    Check(List() == "Chillrend (level 27), Iron Dagger, Zweihander", "and the next step is offered right away");

    puts("Smithing improvements");
    EmptyInventory();
    ExtraList* best = Give(Chillrend(0), { 1.7f, true });
    Give(Chillrend(0), { 1.2f });
    Give(Chillrend(0));
    OpenMenu(g_forge.data);
    Select(Chillrend(1));
    Make();
    Check(g_out.size() == 1 && g_out[0].extra == best, "the best improved one is used, even when worn");
    Check(Count(Chillrend(0)) == 2 && Count(Chillrend(1)) == 1, "the other two stay");
    Check(QualityOf(Chillrend(1)) == 1.7f, "the new one has the same improvement");
    Check(g_changed == std::vector<uint32_t>{ 0x8000420 }, "and the game is told, so it is saved");
    Select(Chillrend(1));
    Make();
    Check(Count(Chillrend(0)) == 1 && Count(Chillrend(1)) == 2, "the second one too");
    Select(Chillrend(1));
    Make();
    Check(!Count(Chillrend(0)) && Count(Chillrend(1)) == 3 && !g_out[0].extra, "and the plain one last");
    int improved = 0, lists = 0;
    for (Node* n = FindEntry(Chillrend(1))->extras; n; n = n->next) if (n->value) { ++lists; const float q = g_getQuality(n->value); improved += q == 1.7f || q == 1.2f; }
    Check(lists == 2 && improved == 2, "two of the three are improved, as before");
    EmptyInventory();
    ExtraList* worn = Give(Chillrend(0), { 0, true });
    Give(Chillrend(0));
    OpenMenu(g_forge.data);
    Select(Chillrend(1));
    Make();
    Check(!g_out[0].extra, "of two equal ones, the one that is not worn is used");
    Select(Chillrend(1));
    Make();
    Check(g_out[0].extra == worn && !Count(Chillrend(0)), "then the worn one");

    puts("What is not offered");
    EmptyInventory();
    SetLevel(18);
    Give(Chillrend(1));
    OpenMenu(g_forge.data);
    Check(List() == "Iron Dagger, Zweihander", "level 19 is not offered at level 18");
    SetLevel(19);
    OpenMenu(g_forge.data);
    Check(List() == "Chillrend (level 19), Iron Dagger, Zweihander", "but it is at level 19");
    OpenMenu(g_tanning.data);
    Check(List() == "Leather", "nothing at another kind of workplace");
    SetLevel(81);
    EmptyInventory();
    Give(Chillrend(5));
    OpenMenu(g_forge.data);
    Check(List() == "Iron Dagger, Zweihander", "nothing for the strongest version");
    EmptyInventory();
    void* armor = Named("Skyrim.esm", 0x5DB86);
    Give(armor, { 0, true, true });
    OpenMenu(g_forge.data);
    Check(List() == "Iron Dagger, Zweihander", "nothing for an item a quest still needs");
    Give(armor);
    OpenMenu(g_forge.data);
    Check(List() == "Iron Dagger, Nightingale Armor (level 19), Zweihander", "a second one, which no quest needs, can be used");
    Select(Named("Skyrim.esm", 0xFCC0E));
    Make();
    Check(!g_out[0].extra && Count(armor) == 1 && List() == "Iron Dagger, Nightingale Armor (level 32), Zweihander", "and only that one");

    puts("If something goes wrong");
    EmptyInventory();
    Give(Chillrend(0));
    OpenMenu(g_forge.data);
    Select(Chillrend(1));
    EmptyInventory();
    Make();
    Check(g_out.empty() && g_in.empty() && g_messages.empty(), "item gone in the meantime: nothing happens");
    Give(Chillrend(0));
    OpenMenu(g_forge.data);
    Select(Chillrend(1));
    g_removeFails = true;
    Make();
    g_removeFails = false;
    Check(g_in.empty() && g_messages.empty() && Count(Chillrend(0)) == 1, "old version cannot be removed: no new one is made");

    puts("Everything at once");
    EmptyInventory();
    SetLevel(60);
    size_t steps = 0;
    for (const Gear& gear : kGear) {
        for (const Version& v : gear.versions) if (v.level) Give(Named(gear.file, v.id));
        for (size_t v = 1; v < std::size(gear.versions) && gear.versions[v].level; ++v) ++steps;
    }
    LARGE_INTEGER t0, t1, f;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t0);
    OpenMenu(g_forge.data);
    QueryPerformanceCounter(&t1);
    printf("        %zu upgrades of %zu items, list made in %.2f ms\n", steps, kGears, 1000.0 * (t1.QuadPart - t0.QuadPart) / f.QuadPart);
    Check(RowCount() == steps + 2 && g_offered.size() == steps, "every upgrade is offered");
    bool all = true;
    for (int round = 0; round < 7; ++round)
        for (const Gear& gear : kGear)
            for (size_t v = 1; v < std::size(gear.versions) && gear.versions[v].level; ++v)
                if (Select(Named(gear.file, gear.versions[v].id))) { Make(); all &= g_out.size() == 1 && g_in.size() == 1; }
    for (const Gear& gear : kGear) {
        int n = 0, last = 0;
        for (const Version& v : gear.versions) if (v.level) { ++n; last = Count(Named(gear.file, v.id)); }
        all &= last == n;
    }
    Check(all && RowCount() == 2, "and all of them end as the strongest version, one for one");

    puts("What the game keeps");
    Check(g_gameRecipes == recipesBefore && !memcmp(dataBefore, g_data, sizeof(g_data)), "its recipes and loaded data are untouched");
    int registered = 0;
    for (const auto& row : g_steps) for (const Step& s : row) {
        registered += At<uint32_t>(const_cast<Step*>(&s), 0x14) != 0;  // record ID
        for (const Entry_& e : g_entries) registered += e.record == &s;
    }
    Check(!registered, "none of the new recipes is a game record, so none can be saved");

    puts("A second time");
    Places again{};
    Check(!FindGame(g_base, again), "changed code is recognised and left alone");
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
