// Asks the real SkyrimSE.exe's own list rows for their names, for all kinds of items. The items are made here, but with
// the game's own function tables, so its own code answers. The addresses are for game version 1.7.104.0; the DLL itself
// does not use them.
#include "menuplayer.h"  // for the libraries the game uses
#include "../src/unlearned.h"
#include <string>

using namespace unlearned;

static uint8_t g_keyword[0x40], g_other[0x40], g_file[8];
static const char* g_name = "Iron Sword of Embers";
static const char* DisplayName(Entry*) { return g_name; }
static uint8_t* g_records = g_file;
static void* FindFile(void*, const char* name) { return strcmp(name, "Skyrim.esm") ? nullptr : g_file; }
static bool Loaded(void*) { return true; }
static void ToId(void*, uint32_t*) {}
static void* FindRecord(uint32_t id) { return id == kDisallowEnchanting ? g_keyword : nullptr; }

struct Enchantment {
    uint8_t bytes[0x200] = {};
    Enchantment(uint32_t id, bool known, Enchantment* original = nullptr) {
        At<void*>(bytes, 0) = g_base + 0x17E1AA0;
        At<uint32_t>(bytes, 0x10) = known ? 1 << 6 : 0;
        At<uint32_t>(bytes, 0x14) = id;
        bytes[0x1A] = 0x15;
        At<void*>(bytes, 0xB0) = original;
    }
};

struct Item {
    uint8_t bytes[0x400] = {};
    void* keywords[2] = { g_other, nullptr };
    Item(bool armor, Enchantment* enchantment, bool special = false) {
        const auto table = [&](const char* type, size_t at) {  // the table for the part of the object at this place
            const size_t len = strlen(type) + 1;
            uint32_t rva = 0;
            ForEachSection(g_base, IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ, [&](uint8_t* p, size_t size) {
                for (size_t i = 0x10; !rva && i + len <= size; i += 8) if (!memcmp(p + i, type, len)) rva = static_cast<uint32_t>(p + i - 0x10 - g_base);
            });
            uint8_t* locator = nullptr;
            void* found = nullptr;
            ForEachSection(g_base, IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ, [&](uint8_t* p, size_t size) {
                for (size_t i = 0; !locator && i + 24 <= size; i += 4)
                    if (At<uint32_t>(p + i, 0) == 1 && At<uint32_t>(p + i, 4) == at && At<uint32_t>(p + i, 12) == rva &&
                        At<uint32_t>(p + i, 20) == static_cast<uint32_t>(p + i - g_base)) locator = p + i;
            });
            ForEachSection(g_base, IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ, [&](uint8_t* p, size_t size) {
                for (size_t i = 0; locator && !found && i + 16 <= size; i += 8) if (At<uint8_t*>(p + i, 0) == locator) found = p + i + 8;
            });
            return found;
        };
        const char* type = armor ? ".?AVTESObjectARMO@@" : ".?AVTESObjectWEAP@@";
        const size_t words = armor ? kArmorKeywords : kWeaponKeywords;
        static void* tables[2][3] = {};
        void* (&t)[3] = tables[armor];
        if (!t[0]) {
            t[0] = table(type, 0);
            t[1] = table(type, words);
            for (size_t at = 0x30; at < 0x200 && !t[2]; at += 8) {  // the part that holds the enchantment
                void* part = table(type, at);
                if (part && Finds(part, at)) { t[2] = part; g_at[armor] = at; }
            }
            printf("        %s: tables %s, enchantment part at +%zXh\n", type + 4, t[0] && t[1] ? "found" : "MISSING", g_at[armor]);
        }
        At<void*>(bytes, 0) = t[0];
        bytes[0x1A] = armor ? kArmor : kWeapon;
        At<void*>(bytes, words) = t[1];
        if (special) keywords[1] = g_keyword;
        At<void*>(bytes, words + 8) = keywords;
        At<uint32_t>(bytes, words + 0x10) = special ? 2 : 1;
        At<void*>(bytes, g_at[armor]) = t[2];
        At<void*>(bytes, g_at[armor] + 8) = enchantment;
    }
    static size_t g_at[2];
    static bool Finds(void* table, size_t) {  // its type information says TESEnchantableForm at this place
        uint8_t* locator = static_cast<uint8_t**>(table)[-1];
        const uint32_t offset = At<uint32_t>(locator, 4);
        uint8_t* tree = g_base + At<uint32_t>(locator, 16);
        for (uint32_t i = 0; i < At<uint32_t>(tree, 8); ++i) {
            uint8_t* one = g_base + At<uint32_t>(g_base + At<uint32_t>(tree, 12), 4 * i);
            if (At<uint32_t>(one, 8) == offset && strstr(reinterpret_cast<char*>(g_base + At<uint32_t>(one, 0) + 0x10), "TESEnchantableForm")) return true;
        }
        return false;
    }
};
size_t Item::g_at[2] = {};

static const char* Row(void* item) {  // what the list shows
    static uint8_t row[0x40];
    static Entry entry;
    entry = { item, nullptr, 1 };
    At<void*>(row, 0) = g_base + 0x196F3C8;
    At<void*>(row, 8) = &entry;
    return reinterpret_cast<const char*(*)(void*)>(At<void**>(row, 0)[1])(row);
}
static bool Marked(void* item) { return std::string(Row(item)) == std::string(g_name) + g_mark; }
static bool Plain(void* item) { return !strcmp(Row(item), g_name); }

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: unlearned_test <SkyrimSE.exe>"), 2;
    g_threadData[0] = 0;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    menuplayer::ResolveImports();
    Stub(0x229670, &DisplayName);
    const std::vector<uint8_t> before(g_base + 0x1000, g_base + 0x1000 + 0x17C6000);

    Enchantment fire(0x45C2A, false), fire2(0x45C2C, false, &fire), shock(0x45D97, true), shock2(0x45D98, false, &shock), own(0xFF000801, false);
    Item sword(false, &fire2), plainSword(false, nullptr), knownSword(false, &shock2), ring(true, &fire), knownRing(true, &shock), madeByYou(false, &own),
        special(false, &fire2, true), specialRobe(true, &fire, true), staff(false, &fire2), bound(false, &fire2), book(false, &fire2);
    staff.bytes[kWeaponType] = kStaff;
    bound.bytes[kWeaponFlags] = 0x80;
    book.bytes[0x1A] = 0x1B;
    Check(Plain(sword.bytes) && Plain(ring.bytes), "the original shows only the names");

    void** rows = FindGame(g_base);
    Check(rows == reinterpret_cast<void**>(g_base + 0x196F3C8) && reinterpret_cast<uint8_t*>(g_isQuestItem) == g_base + 0x228E90 &&
        reinterpret_cast<uint8_t*>(g_getEnchantment) == g_base + 0x22A290 && reinterpret_cast<uint8_t*>(g_isPlayerMade) == g_base + 0x1E6010, "found");
    Check(rows && Install(rows), "changed");
    records::g_records = &g_records;
    records::g_findFile = &FindFile;
    records::g_isLoaded = &Loaded;
    records::g_toLoadedId = &ToId;
    records::g_findRecord = &FindRecord;

    Check(Marked(sword.bytes), "weapon with a stronger version of an unknown enchantment");
    Check(Marked(ring.bytes), "ring with an unknown enchantment");
    Check(Plain(plainSword.bytes), "weapon without an enchantment");
    Check(Plain(knownSword.bytes) && Plain(knownRing.bytes), "enchantments that are known");
    Check(Plain(madeByYou.bytes), "something you enchanted yourself");
    Check(Plain(special.bytes) && Plain(specialRobe.bytes), "special items the game does not let you disenchant");
    Check(Plain(staff.bytes) && Plain(bound.bytes), "a staff and a bound weapon");
    Check(Plain(book.bytes), "any other kind of item");
    Check(Plain(nullptr), "a row without an item");
    At<uint32_t>(fire.bytes, 0x10) |= 1 << 6;
    Check(Plain(sword.bytes) && Plain(ring.bytes), "once learned, the symbol is gone from everything with it");
    At<uint32_t>(fire.bytes, 0x10) = 0;
    const std::string one = Row(sword.bytes);
    const char* a = Row(sword.bytes);
    g_name = "Second";
    const char* b = Row(ring.bytes);
    Check(one == a && !strcmp(b, "Second *"), "two names can be compared");
    static const std::string longName(600, 'x');
    g_name = longName.c_str();
    Check(Plain(sword.bytes), "a name that is too long stays as it is");
    g_name = "";
    Check(Plain(sword.bytes), "an empty name too");
    g_name = "Iron Sword";
    symbol::Make("ring", false, g_mark);
    Check(!strcmp(Row(sword.bytes), "Iron Sword \xC2\xB0"), "another symbol from the settings");
    Check(!FindGame(g_base), "a second time it is not recognised");
    Check(!memcmp(before.data(), g_base + 0x1000, before.size()), "the game's code is untouched");
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
