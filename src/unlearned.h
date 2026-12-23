// Adds a symbol to the name of every item with an enchantment you could still learn from it.
//
// The lists in your inventory, containers and shops ask each row for its name. That is where the symbol is added, so it
// is only on the screen: item names, saves and the enchanting table are untouched, and the symbol goes away as soon as
// you have learned the enchantment. Which items count is decided the way the enchanting table does it.
#pragma once
#include "records.h"
#include "symbol.h"

namespace unlearned {

constexpr Logger Log{ "UnlearnedMarker" };

constexpr size_t kType = 0x1A, kWeaponKeywords = 0x140, kArmorKeywords = 0x1D8, kWeaponType = 0x19D, kWeaponFlags = 0x19E;
constexpr uint8_t kArmor = 0x1A, kWeapon = 0x29, kStaff = 8, kNotUsable = 0x80;
constexpr size_t kBaseEnchantment = 0xB0;
constexpr size_t kIsKnown = 0xB8 / 8, kIsPlayable = 0xC8 / 8, kHasKeyword = 0x20 / 8;  // places in function tables
constexpr size_t kGetName = 1, kEntry = 8;                                             // of a row
constexpr uint32_t kDisallowEnchanting = 0xC27BD;                                      // keyword in Skyrim.esm

struct Entry { void* item; void* extra; int32_t count; };

const char*(__fastcall* g_getName)(void* row) = nullptr;
bool(__fastcall* g_isQuestItem)(Entry* entry) = nullptr;
void*(__fastcall* g_getEnchantment)(Entry* entry) = nullptr;
bool(__fastcall* g_isPlayerMade)(void* record) = nullptr;
char g_mark[symbol::kSize] = " *";

template <class... A> bool Ask(void* object, size_t slot, A... args) {
    return reinterpret_cast<bool(__fastcall*)(void*, A...)>(At<void**>(object, 0)[slot])(object, args...);
}

bool CanLearnFrom(Entry* entry) {
    if (!entry || !entry->item) return false;
    void* item = entry->item;
    const uint8_t type = At<uint8_t>(item, kType);
    if (type != kArmor && type != kWeapon) return false;
    if (type == kWeapon && (At<uint8_t>(item, kWeaponType) == kStaff || (At<uint8_t>(item, kWeaponFlags) & kNotUsable))) return false;
    void* enchantment = g_getEnchantment(entry);
    if (!enchantment || g_isPlayerMade(enchantment)) return false;
    if (void* original = At<void*>(enchantment, kBaseEnchantment)) enchantment = original;
    if (Ask(enchantment, kIsKnown) || !Ask(item, kIsPlayable) || g_isQuestItem(entry)) return false;
    void* keyword = records::Find("Skyrim.esm", kDisallowEnchanting);
    void* keywords = &At<uint8_t>(item, type == kWeapon ? kWeaponKeywords : kArmorKeywords);
    return !keyword || !Ask(keywords, kHasKeyword, keyword);
}

const char* __fastcall HookGetName(void* row) {
    const char* name = g_getName(row);
    if (!name || !*name || !CanLearnFrom(At<Entry*>(row, kEntry))) return name;
    static thread_local char names[8][512];  // the menu copies the name right away; a few are kept in case two are compared
    static thread_local unsigned next = 0;
    const size_t length = strlen(name), extra = strlen(g_mark) + 1;
    if (length + extra > sizeof(names[0])) return name;
    char* marked = names[next++ % 8];
    memcpy(marked, name, length);
    memcpy(marked + length, g_mark, extra);
    return marked;
}

void** FindGame(uint8_t* base) {
    // The enchanting table looks at one item: may it be used, does it have an enchantment, and is that known?
    uint8_t* look = FindCode(base,
        "48 8B CE E8 ?? ?? ?? ?? 84 C0 0F 85 C7 01 00 00 48 8B CB E8 ?? ?? ?? ?? 48 85 C0 0F 84 B6 01 00 00 48 85 DB "
        "0F 84 AD 01 00 00 48 8B 03 48 8B CB FF 90 C8 00 00 00 84 C0 0F 84 99 01 00 00 0F B6 43 1A 3C 1A 74 78 3C 29 74 22 "
        "3C 34 0F 85 85 01 00 00 48 8B CE E8 ?? ?? ?? ?? 85 C0 0F 8E 75 01 00 00 BF 40 00 00 00 E9 D5 00 00 00 "
        "80 BB 9D 01 00 00 08 0F 84 5E 01 00 00 4D 85 ED 74 18 48 8D 8B 40 01 00 00 48 8B 01 49 8B D5 FF 50 20 84 C0 "
        "0F 85 41 01 00 00 48 3B 1D ?? ?? ?? ?? 0F 84 34 01 00 00 0F B6 83 9E 01 00 00 C0 E8 07 F6 D0 A8 01 0F 84 20 01 00 00 "
        "BF 01 00 00 00 EB 22 4D 85 ED 74 18 48 8D 8B D8 01 00 00 48 8B 01 49 8B D5 FF 50 20 84 C0 0F 85 FC 00 00 00 "
        "BF 04 00 00 00 48 8B CE E8 ?? ?? ?? ?? 48 8B D8 48 85 C0 74 48 83 FF 01 75 07 BF 02 00 00 00 EB 0B 83 FF 04 "
        "B8 08 00 00 00 0F 44 F8 48 8B CB E8 ?? ?? ?? ?? 84 C0 74 05 45 32 E4 EB 20 48 8B 83 B0 00 00 00 48 85 C0 48 0F 45 D8 "
        "48 8B 03 48 8B CB FF 90 B8 00 00 00 84 C0 41 0F 94 C4");
    void** rows = FindFunctionTable(base, ".?AVStandardItemData@@");
    if (!look || !rows || !records::Install(base)) return nullptr;
    auto* getName = static_cast<uint8_t*>(rows[kGetName]);
    if (!InsideImage(base, getName) || !Pattern("48 8B 49 08 E9").Matches(getName)) return nullptr;
    g_isQuestItem = reinterpret_cast<decltype(g_isQuestItem)>(Rip(look + 4));
    g_getEnchantment = reinterpret_cast<decltype(g_getEnchantment)>(Rip(look + 0xE4));
    g_isPlayerMade = reinterpret_cast<decltype(g_isPlayerMade)>(Rip(look + 0x10B));
    return rows;
}

bool Install(void** rows) {
    g_getName = reinterpret_cast<decltype(g_getName)>(rows[kGetName]);
    return SwapSlot(&rows[kGetName], reinterpret_cast<void*>(&HookGetName));
}

void Start(uint8_t* base) {
    symbol::Read(L"UnlearnedMarker", false, g_mark, Log);
    void** rows = FindGame(base);
    if (rows && Install(rows)) Log("ACTIVE: items with an enchantment you have not learned are marked with%s", g_mark);
    else Log("DISABLED: this game version is not recognised, or another mod changed the same code");
}

}  // namespace unlearned
