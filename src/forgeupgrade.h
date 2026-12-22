// Upgrades leveled gear at a forge: the old version in, the next version out, nothing else needed.
//
// The forge menu goes through the game's list of recipes each time it opens and after each item made. While it
// does that, it is given a copy of that list with a few recipes added at the end. Those recipes are plain memory
// in this DLL: they are not game records, the game's own list is never changed, and so they cannot end up in a
// save. What the player receives is the game's own next version of the item.
//
// A recipe is only added if the player has the old version (and no quest still needs it) and has reached the
// level at which the game itself hands out the next version. Smithing improvements are carried over.

#pragma once
#include "gearlist.h"
#include "records.h"

namespace forgeupgrade {

constexpr Logger Log{ "ForgeUpgrade" };

constexpr uint32_t kForgeKeyword = 0x088105;                                 // CraftingSmithingForge in Skyrim.esm
constexpr uint8_t kArmor = 0x1A, kWeapon = 0x29, kRecipe = 0x31, kKeyword = 4;  // types of records
constexpr size_t kType = 0x1A;
constexpr size_t kRecipeList = 0x4A8, kRecipeCount = 0x4B8;                  // in the game's loaded data
constexpr size_t kAddItem = 0x2D0, kRemoveItem = 0x2B0, kChanged = 0x50;     // in the player's function table
constexpr uint32_t kInventoryChanged = 0x8000420;                            // what the workbench reports too
constexpr int kWorn = 0x16, kWornLeft = 0x17;                                // extra data on one item

struct Node { void* value; Node* next; };
struct Entry { void* item; Node* extras; int count; };  // extras: items that differ, such as worn or improved ones
struct Material { int count; int unused; void* item; };
struct Recipe {  // the same layout as the game's
    void** table;
    uint8_t unused1[0x12];
    uint8_t type;
    void** materialsTable;
    Material** materials;
    uint32_t materialCount, unused3;
    void* conditions;
    void* result;
    void* bench;
    uint16_t resultCount;
};
static_assert(offsetof(Recipe, type) == 0x1A && offsetof(Recipe, materials) == 0x28 && offsetof(Recipe, materialCount) == 0x30 &&
    offsetof(Recipe, conditions) == 0x38 && offsetof(Recipe, result) == 0x40 && offsetof(Recipe, bench) == 0x48 && offsetof(Recipe, resultCount) == 0x50);

struct Step {  // from one version to the next
    Recipe recipe;
    Material material, *materials;
    int fromLevel, toLevel;
};
struct Label { void* item; int level; char text[128]; };  // name of one version in the menu

void** g_player = nullptr;
uint16_t(__fastcall* g_getLevel)(void* actor) = nullptr;
void**(__fastcall* g_getInventory)(void* actor) = nullptr;  // points to the first node of the list of entries
bool(__fastcall* g_isQuestItem)(void* extra) = nullptr;
void*(__fastcall* g_getExtra)(void* extra, int type) = nullptr;
int16_t(__fastcall* g_getExtraCount)(void* extra) = nullptr;
float(__fastcall* g_getQuality)(void* extra) = nullptr;     // -1 if not improved
void*(__fastcall* g_setQuality)(void* inventory, void* item, void* extra, float quality) = nullptr;
bool(__fastcall* g_create)(void* recipe) = nullptr;
const char*(__fastcall* g_getName)(void* item) = nullptr;

// Each step has a fixed place, because the menu still looks at a recipe after making the list again.
constexpr size_t kGears = std::size(kGear), kVersions = std::size(kGear[0].versions);
Step g_steps[kGears][kVersions - 1];
Label g_labels[kGears][kVersions];
std::vector<Step*> g_offered;

struct Copy { bool found; void* extra; float quality; bool worn; };

const Entry* FindEntry(void* item) {
    void** inventory = g_getInventory(*g_player);
    if (!inventory) return nullptr;
    for (auto* node = static_cast<Node*>(*inventory); node; node = node->next)
        if (auto* entry = static_cast<Entry*>(node->value); entry && entry->item == item) return entry;
    return nullptr;
}

int Count(void* item) {
    const Entry* entry = FindEntry(item);
    return entry ? entry->count : 0;
}

// The copy to use: the best improved one, and of equal ones one that is not worn. Never one a quest needs.
Copy Choose(void* item) {
    const Entry* entry = FindEntry(item);
    Copy best{};
    if (!entry || entry->count <= 0) return best;
    int plain = entry->count;
    for (Node* node = entry->extras; node; node = node->next) {
        void* extra = node->value;
        if (!extra) continue;
        plain -= g_getExtraCount(extra);
        if (g_isQuestItem(extra)) continue;
        const Copy copy{ true, extra, std::max(g_getQuality(extra), 1.0f), g_getExtra(extra, kWorn) || g_getExtra(extra, kWornLeft) };
        if (!best.found || copy.quality > best.quality || (copy.quality == best.quality && best.worn && !copy.worn)) best = copy;
    }
    if (plain > 0 && (!best.found || (best.quality <= 1.0f && best.worn))) best = { true, nullptr, 1.0f, false };
    return best;
}

bool IsGear(void* record) {
    if (!record) return false;
    const uint8_t type = At<uint8_t>(record, kType);
    return type == kArmor || type == kWeapon;
}

const char* __fastcall HookName(void* item) {  // so that the menu tells the versions apart
    const char* name = g_getName(item);
    if (!name || !*name) return name;
    for (auto& gear : g_labels)
        for (Label& label : gear)
            if (label.item == item) {
                _snprintf_s(label.text, _TRUNCATE, "%s (level %d)", name, label.level);
                return label.text;
            }
    return name;
}

void FindSteps() {
    g_offered.clear();
    for (auto& gear : g_labels) for (Label& label : gear) label.item = nullptr;
    void* player = *g_player;
    void* bench = records::Find("Skyrim.esm", kForgeKeyword);
    if (!player || !bench || At<uint8_t>(bench, kType) != kKeyword) return;
    const Recipe* sample = nullptr;  // any recipe of the game
    auto** recipes = At<Recipe**>(*records::g_records, kRecipeList);
    for (uint32_t i = 0; i < At<uint32_t>(*records::g_records, kRecipeCount) && !sample; ++i)
        if (recipes[i] && recipes[i]->type == kRecipe) sample = recipes[i];
    if (!sample) return;

    const int level = g_getLevel(player);
    for (size_t g = 0; g < kGears; ++g) {
        const Version* versions = kGear[g].versions;
        for (size_t v = 0; v + 1 < kVersions && versions[v + 1].level && versions[v + 1].level <= level; ++v) {
            void* from = records::Find(kGear[g].file, versions[v].id);
            void* to = records::Find(kGear[g].file, versions[v + 1].id);
            if (!IsGear(from) || !IsGear(to) || !Choose(from).found) continue;
            Step& step = g_steps[g][v];
            step.material = { 1, 0, from };
            step.materials = &step.material;
            step.fromLevel = versions[v].level;
            step.toLevel = versions[v + 1].level;
            step.recipe.table = sample->table;
            step.recipe.type = kRecipe;
            step.recipe.materialsTable = sample->materialsTable;
            step.recipe.materials = &step.materials;
            step.recipe.materialCount = 1;
            step.recipe.result = to;
            step.recipe.bench = bench;
            step.recipe.resultCount = 1;
            g_offered.push_back(&step);
            g_labels[g][v].item = from;
            g_labels[g][v].level = step.fromLevel;
            g_labels[g][v + 1].item = to;
            g_labels[g][v + 1].level = step.toLevel;
        }
    }
}

// Called where the forge menu gets the game's loaded data. It only takes the list of recipes from what this returns.
void* __fastcall HookGetData() {
    static uint8_t data[kRecipeCount + 8];
    static std::vector<void*> list;
    uint8_t* real = *records::g_records;
    FindSteps();
    if (g_offered.empty()) return real;
    auto** recipes = At<void**>(real, kRecipeList);
    list.assign(recipes, recipes + At<uint32_t>(real, kRecipeCount));
    for (Step* step : g_offered) list.push_back(&step->recipe);
    At<void**>(data, kRecipeList) = list.data();
    At<uint32_t>(data, kRecipeCount) = static_cast<uint32_t>(list.size());
    return data;
}

template <class F> F PlayerFunction(size_t offset) { return reinterpret_cast<F>(At<void*>(*static_cast<void**>(*g_player), offset)); }

bool Upgrade(const Step& step) {
    void* player = *g_player;
    void *from = step.material.item, *to = step.recipe.result;
    const Copy copy = Choose(from);
    if (!copy.found) return false;
    const int before = Count(from), had = Count(to);

    uint32_t handle = 0;
    PlayerFunction<void*(__fastcall*)(void*, uint32_t*, void*, int, int, void*, void*, void*, void*)>(kRemoveItem)(
        player, &handle, from, 1, 0, copy.extra, nullptr, nullptr, nullptr);
    if (Count(from) != before - 1) {
        Log("The old version could not be removed, so nothing was made");
        return false;
    }
    PlayerFunction<void(__fastcall*)(void*, void*, void*, int, void*)>(kAddItem)(player, to, nullptr, 1, nullptr);
    if (Count(to) != had + 1) Log("WARNING: the new version did not arrive in the inventory");
    else if (copy.quality > 1.0f) {
        g_setQuality(g_getInventory(player), to, nullptr, copy.quality);
        PlayerFunction<void(__fastcall*)(void*, uint32_t)>(kChanged)(player, kInventoryChanged);
    }
    const char* name = g_getName(to);
    Log("%s: level %d to level %d, smithing quality %.2f%s", name ? name : "?", step.fromLevel, step.toLevel, copy.quality,
        copy.worn ? ", was worn" : "");
    return true;
}

bool __fastcall HookCreate(void* recipe) {
    for (const Step* step : g_offered) if (recipe == &step->recipe) return Upgrade(*step);
    return g_create(recipe);
}

struct Places { uint8_t *getData, *create, *resultName, *materialName; };

bool FindGame(uint8_t* base, Places& at) {
    // Forge menu, building its list: the game's loaded data, then its list of recipes and how many there are.
    uint8_t* build = FindCode(base, "4D 8B 75 20 48 8B 35 ?? ?? ?? ?? 83 BE B8 04 00 00 00 75 04 33 DB EB 07 48 8B 9E A8 04 00 00 4C 8D 25 "
        "?? ?? ?? ?? 4C 8D 2D ?? ?? ?? ?? 0F 1F 80 00 00 00 00 8B 86 B8 04 00 00 85 C0 75 04 33 C0 EB 0B 48 8B 8E A8 04 00 00 "
        "48 8D 04 C1 48 3B D8 74 6C 48 8B 3B 48 85 FF 74 5B 80 7F 1A 31 75 55 48 83 7F 40 00");
    // Forge menu, making the selected item, and the function that takes the materials and adds the result.
    uint8_t* make = FindCode(base, "48 8B 2C C2 48 8B CD E8 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? ?? ?? 0F B7 55 50 48 C7 44 24 20 00 00 00 00");
    uint8_t* create = FindCode(base, "40 57 41 56 41 57 48 83 EC 40 48 C7 44 24 30 FE FF FF FF 48 89 5C 24 68 48 89 6C 24 70 48 89 74 24 78 "
        "48 8B F9 48 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 4C 8B F0 33 DB 8B 47 30");
    uint8_t* remove = FindCode(base, "48 83 EC 58 4C 8B 15 ?? ?? ?? ?? 8B C2 99 4C 8B C1 33 C2 49 8B CA 2B C2 33 D2 4D 8B 1A 44 8B C8 "
        "48 89 54 24 40 48 89 54 24 38 48 89 54 24 30 48 89 54 24 28 89 54 24 20 48 8D 54 24 70 41 FF 93 B0 02 00 00");
    uint8_t* add = FindCode(base, "48 8B 0D ?? ?? ?? ?? 48 8B 01 44 0F B7 4F 50 48 C7 44 24 20 00 00 00 00 45 33 C0 48 8B 57 40 FF 90 D0 02 00 00");
    // Forge menu, names in the list and in the materials.
    uint8_t* result = FindCode(base, "48 8B 03 48 8B 48 40 E8 ?? ?? ?? ?? 4C 89 7D E0 C7 45 E8 04 00 00 00");
    uint8_t* material = FindCode(base, "49 8B CE E8 ?? ?? ?? ?? 4C 8B F0 48 8D 05 ?? ?? ?? ?? 48 89 44 24 28 48 89 74 24 30");
    // Workbench menu, storing the improved quality.
    uint8_t* improve = FindCode(base, "F3 0F 10 5E 1C 49 8B 16 48 8B C8 E8 ?? ?? ?? ?? 48 8B 0D ?? ?? ?? ?? 48 8B 01 BA 20 04 00 08 FF 50 50");
    uint8_t* quality = FindCode(base, "48 83 EC 28 BA 25 00 00 00 E8 ?? ?? ?? ?? 48 85 C0 74 0A F3 0F 10 40 10 48 83 C4 28 C3");
    uint8_t* count = FindCode(base, "48 83 EC 28 BA 24 00 00 00 E8 ?? ?? ?? ?? 48 85 C0 74 09 0F B7 40 10 48 83 C4 28 C3 B8 01 00 00 00");
    uint8_t* quest = FindCode(base, "48 89 5C 24 10 57 48 83 EC 20 48 8B 59 08 40 32 FF 48 85 DB 74 4A 48 89 74 24 30 0F 1F 44 00 00 "
        "48 83 7B 08 00 75 06 48 83 3B 00 74 1F 40 84 FF 75 1A 48 8B 0B E8 ?? ?? ?? ?? 84 C0 74 05 40 B7");
    uint8_t* level = FindCode(base, "48 8B 49 40 48 83 C1 30 E9");
    if (!build || !make || !create || !remove || !add || !result || !material || !improve || !quality || !count || !quest || !level ||
        !records::Install(base)) return false;

    // All of these must agree with each other.
    uint8_t* player = Rip(create + 0x28);
    if (Rip(build + 7) != reinterpret_cast<uint8_t*>(records::g_records) || Rip(make + 8) != create) return false;
    if (Rip(remove + 7) != player || Rip(add + 3) != player || Rip(improve + 0x13) != player) return false;
    if (Rip(result + 8) != Rip(material + 4) || Rip(quality + 10) != Rip(count + 10)) return false;
    uint8_t* setQuality = Rip(improve + 12);
    if (!InsideImage(base, setQuality) || !Pattern("40 56 57 41 56 48 83 EC 40").Matches(setQuality) ||
        !Pattern("48 8B CB E8 ?? ?? ?? ?? 66 83 F8 01").Matches(setQuality + 0x88) || Rip(setQuality + 0x8C) != count) return false;

    g_player = reinterpret_cast<void**>(player);
    g_getLevel = reinterpret_cast<decltype(g_getLevel)>(level);
    g_getInventory = reinterpret_cast<decltype(g_getInventory)>(Rip(create + 0x2D));
    g_isQuestItem = reinterpret_cast<decltype(g_isQuestItem)>(Rip(quest + 0x36));
    g_getExtra = reinterpret_cast<decltype(g_getExtra)>(Rip(quality + 10));
    g_getExtraCount = reinterpret_cast<decltype(g_getExtraCount)>(count);
    g_getQuality = reinterpret_cast<decltype(g_getQuality)>(quality);
    g_setQuality = reinterpret_cast<decltype(g_setQuality)>(setQuality);
    g_create = reinterpret_cast<decltype(g_create)>(create);
    g_getName = reinterpret_cast<decltype(g_getName)>(Rip(result + 8));
    at = { build + 4, make + 7, result + 7, material + 3 };
    return true;
}

// Turns "mov rsi, [the game's loaded data]" into a call that puts the result of HookGetData in rsi.
bool HookData(uint8_t* at) {
    uint8_t stub[] = { 0x48, 0x83, 0xEC, 0x28,            // sub rsp, 28h
        0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xD0,   // mov rax, HookGetData / call rax
        0x48, 0x8B, 0xF0, 0x48, 0x83, 0xC4, 0x28, 0xC3 }; // mov rsi, rax / add rsp, 28h / ret
    const auto hook = &HookGetData;
    memcpy(stub + 6, &hook, 8);
    uint8_t* memory = AllocNear(at, sizeof(stub));
    if (!memory) return false;
    memcpy(memory, stub, sizeof(stub));
    DWORD old;
    if (!VirtualProtect(memory, sizeof(stub), PAGE_EXECUTE_READ, &old)) return false;
    FlushInstructionCache(GetCurrentProcess(), memory, sizeof(stub));
    uint8_t call[] = { 0xE8, 0, 0, 0, 0, 0x66, 0x90 };  // call stub / nop
    const auto rel = static_cast<int32_t>(memory - (at + 5));
    memcpy(call + 1, &rel, 4);
    if (!VirtualProtect(at, sizeof(call), PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(at, call, sizeof(call));
    VirtualProtect(at, sizeof(call), old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, sizeof(call));
    return true;
}

bool Install(const Places& at) {
    CallHook create{ at.create, reinterpret_cast<void*>(&HookCreate) };
    CallHook result{ at.resultName, reinterpret_cast<void*>(&HookName) };
    CallHook material{ at.materialName, reinterpret_cast<void*>(&HookName) };
    if (!create.Prepare() || !result.Prepare() || !material.Prepare()) return false;
    // The recipes appear with the last change, so they are never there without the rest.
    return create.Apply() && result.Apply() && material.Apply() && HookData(at.getData);
}

void Start(uint8_t* base) {
    Places at;
    if (!FindGame(base, at)) Log("DISABLED: this game version is not recognised, or another mod changed the same code");
    else if (!Install(at)) Log("DISABLED: could not change the game's code");
    else Log("ACTIVE: leveled weapons and armor can be upgraded at a forge");
}

}  // namespace forgeupgrade
