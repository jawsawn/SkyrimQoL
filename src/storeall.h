// One key stores everything in the open inventory tab (for example all ingredients) into the open
// container.
//
// The container menu's message handler is replaced in its function table, in memory. When the key is
// pressed, each item of the open tab goes through the game's own "move one item" function, the same
// one its Store and Take All buttons use. Equipped, favorited and quest items are skipped.
#pragma once
#include "common.h"
#include "patterns.inc"

namespace storeall {

constexpr Logger Log{ "StoreAll" };

template <class T> T& At(void* p, size_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + offset); }

// ---------------------------------------------------------------- game functions and data

struct MenuValue {  // a value in the menu's script (GFxValue)
    void* iface;
    uint32_t type, pad;
    union { double number; bool boolean; void* object; };
};
static_assert(sizeof(MenuValue) == 24, "layout used by the game");
enum : uint32_t { kTypeMask = 0x8F, kBoolean = 2, kNumber = 3, kObject = 6, kDisplayObject = 8, kManaged = 0x40 };

struct Game {
    bool(__fastcall* getMember)(void* iface, void* object, const char* name, MenuValue* out, bool isDisplayObject);
    void(__fastcall* release)(void* iface, MenuValue* value, void* object);
    uint32_t(__fastcall* getFilterFlag)(void* listItem);          // which tab an item belongs to
    int(__fastcall* getCount)(void* entry);
    bool(__fastcall* isQuestItem)(void* entry);
    bool(__fastcall* moveItem)(void* menu, void* entry, uint32_t count, bool fromContainer);
    void(__fastcall* updateList)(void* itemList, void* player);   // asks the menu to rebuild its list
    uint32_t(__fastcall* processMessage)(void* menu, void* message);  // the container menu's own handler
    int* containerMode;   // 0 normal, 1 owned by someone else, 2 pickpocketing, 3 follower
    uint8_t* batchMove;   // set while moving many items, so the menu is not refreshed for each of them
    void** player;
    void** item3D;        // the rotating item preview; +150h is its zoom
    void** processSlot;   // where processMessage is stored in the menu's function table
} g_game;

uint32_t g_key = 'G';

constexpr size_t kMenuItemList = 0x48, kMenuChangedCount = 0x70;
constexpr size_t kListObject = 0x08, kListItems = 0x38, kListCount = 0x48, kListUpdating = 0x50;
constexpr size_t kItemEntry = 0x08, kItemObject = 0x18;
constexpr uint32_t kItemTabs = 0x3FE;  // weapons 2, apparel 4, potions 8, ... misc 200h; "All" is 3FFh

// ---------------------------------------------------------------- reading the menu's script values

class Member {
public:
    Member(const MenuValue& of, const char* name) : v_{} {
        const uint32_t type = of.type & kTypeMask;
        if (of.iface && (type == kObject || type == kDisplayObject))
            g_game.getMember(of.iface, of.object, name, &v_, type == kDisplayObject);
    }
    ~Member() { if (v_.type & kManaged) g_game.release(v_.iface, &v_, v_.object); }
    Member(const Member&) = delete;
    Member& operator=(const Member&) = delete;
    const MenuValue& value() const { return v_; }
    double number() const { return (v_.type & kTypeMask) == kNumber ? v_.number : 0; }
    bool boolean() const { return (v_.type & kTypeMask) == kBoolean && v_.boolean; }
private:
    MenuValue v_;
};

// The open tab as a flag, or 0 if it is not a single tab on the player's side.
uint32_t OpenTab(const MenuValue& itemsList) {
    const Member filterer(itemsList, "_filterer");
    const double filter = Member(filterer.value(), "iItemFilter").number();
    if (filter < 1 || filter > kItemTabs) return 0;
    const uint32_t tab = static_cast<uint32_t>(filter);
    return (tab & kItemTabs) == tab && (tab & (tab - 1)) == 0 ? tab : 0;
}

// ---------------------------------------------------------------- storing

void StoreOpenTab(void* menu) {
    if (*g_game.containerMode != 0) return Log("Key pressed: ignored, this is not a normal container");
    void* list = At<void*>(menu, kMenuItemList);
    if (!list || At<uint8_t>(list, kListUpdating)) return;
    const auto& itemsList = At<MenuValue>(list, kListObject);
    if (Member(itemsList, "bDisableInput").boolean()) return;  // the amount slider is open
    const uint32_t tab = OpenTab(itemsList);
    if (!tab) return Log("Key pressed: ignored, open one of your own item tabs first");

    void** items = At<void**>(list, kListItems);
    const uint32_t total = At<uint32_t>(list, kListCount);
    int stored = 0, kept = 0, refused = 0;
    *g_game.batchMove = 1;
    for (uint32_t i = 0; i < total; ++i) {
        void* entry = At<void*>(items[i], kItemEntry);
        if (!entry || !(g_game.getFilterFlag(items[i]) & tab)) continue;
        const auto& object = At<MenuValue>(items[i], kItemObject);
        if (Member(object, "equipState").number() != 0 || Member(object, "favorite").number() != 0 || g_game.isQuestItem(entry)) {
            ++kept;
            continue;
        }
        const int count = g_game.getCount(entry);
        if (count > 0) ++(g_game.moveItem(menu, entry, count, false) ? stored : refused);
    }
    *g_game.batchMove = 0;
    if (stored) {
        At<uint32_t>(menu, kMenuChangedCount) = 0;  // otherwise only the rows listed there are refreshed
        g_game.updateList(list, *g_game.player);
    }
    Log("Tab %X: stored %d, kept %d equipped, favorite or quest items%s", tab, stored, kept, refused ? ", some were refused by the game" : "");
}

uint32_t __fastcall HookProcessMessage(void* menu, void* message) {
    constexpr uint32_t kInputEvent = 6, kKeyDown = 5;
    if (At<uint32_t>(message, 8) == kInputEvent) {
        void* data = At<void*>(message, 0x10);
        void* event = data ? At<void*>(data, 0x10) : nullptr;
        if (event && At<uint32_t>(event, 0) == kKeyDown && At<uint32_t>(event, 4) == g_key &&
            At<float>(*g_game.item3D, 0x150) == 0) {  // the game ignores keys while an item is zoomed in
            StoreOpenTab(menu);
            return 0;  // handled
        }
    }
    return g_game.processMessage(menu, message);
}

// ---------------------------------------------------------------- finding the code

struct Pattern {
    std::vector<int> bytes;  // -1 matches anything
    explicit Pattern(const char* text) {
        while (*text) {
            if (*text == ' ') { ++text; continue; }
            bytes.push_back(*text == '?' ? -1 : static_cast<int>(strtol(text, nullptr, 16)));
            text += 2;
        }
    }
    bool Matches(const uint8_t* p) const {
        for (int b : bytes) if (const uint8_t c = *p++; b >= 0 && c != b) return false;
        return true;
    }
};

uint8_t* Rip(uint8_t* disp32, int after = 0) {  // after: bytes of the instruction that follow the address
    int32_t d;
    memcpy(&d, disp32, 4);
    return disp32 + 4 + after + d;
}

template <class F> void ForEachSection(uint8_t* base, DWORD flags, F f) {
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    auto* sec = IMAGE_FIRST_SECTION(nt);
    for (WORD s = 0; s < nt->FileHeader.NumberOfSections; ++s, ++sec)
        if ((sec->Characteristics & flags) == flags) f(base + sec->VirtualAddress, sec->Misc.VirtualSize);
}

uint8_t* FindCode(uint8_t* base, const char* text) {  // null unless there is exactly one match
    const Pattern pat(text);
    uint8_t* hit = nullptr;
    int matches = 0;
    ForEachSection(base, IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_CNT_CODE, [&](uint8_t* p, size_t size) {
        for (uint8_t* end = p + size - pat.bytes.size(); size > pat.bytes.size() && p <= end; ++p)
            if (pat.Matches(p)) { hit = p; ++matches; }
    });
    return matches == 1 ? hit : nullptr;
}

// The function table of a class, from the type information the compiler stores next to it.
void** FindFunctionTable(uint8_t* base, const char* typeName) {
    const size_t len = strlen(typeName) + 1;
    uint8_t* type = nullptr;
    ForEachSection(base, IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ, [&](uint8_t* p, size_t size) {
        for (size_t i = 0x10; !type && i + len <= size; i += 8)
            if (memcmp(p + i, typeName, len) == 0) type = p + i - 0x10;
    });
    if (!type) return nullptr;
    const uint32_t typeRva = static_cast<uint32_t>(type - base);
    uint8_t* locator = nullptr;
    ForEachSection(base, IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ, [&](uint8_t* p, size_t size) {
        for (size_t i = 0; !locator && i + 24 <= size; i += 4)
            if (At<uint32_t>(p + i, 0) == 1 && At<uint32_t>(p + i, 4) == 0 && At<uint32_t>(p + i, 12) == typeRva &&
                At<uint32_t>(p + i, 20) == static_cast<uint32_t>(p + i - base)) locator = p + i;
    });
    if (!locator) return nullptr;
    void** table = nullptr;
    ForEachSection(base, IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ, [&](uint8_t* p, size_t size) {
        for (size_t i = 0; !table && i + 16 <= size; i += 8)
            if (At<uint8_t*>(p + i, 0) == locator) table = &At<void*>(p + i, 8);
    });
    return table;
}

// Fills g_game. Returns null, or what could not be recognised.
const char* FindGame(uint8_t* base) {
    Game g{};
    uint8_t* transfer = FindCode(base, kPatternStoreOne);
    if (!transfer) return "the menu's store function";
    uint8_t* takeAll = FindCode(base, kPatternTakeAll);
    if (!takeAll) return "the menu's take all function";
    // These two confirm how key presses arrive: message type 6, then event type and key code.
    if (!FindCode(base, kPatternMenuInput) || !FindCode(base, kPatternKeyEvent)) return "the menu's key input";

    uint8_t* getSelected = Rip(transfer + 0x20);
    uint8_t* getFilterFlag = Rip(takeAll + 0x8D);
    uint8_t* updateList = Rip(transfer + 0x10A);
    uint8_t* getCount = Rip(takeAll + 0xBF);
    uint8_t* moveItem = Rip(takeAll + 0xD0);
    if (!Pattern(kPatternGetSelected).Matches(getSelected) || strcmp(reinterpret_cast<char*>(Rip(getSelected + 0x3D)), "selectedIndex") != 0)
        return "the menu's item list";
    if (!Pattern(kPatternGetFilterFlag).Matches(getFilterFlag) || strcmp(reinterpret_cast<char*>(Rip(getFilterFlag + 0x30)), "filterFlag") != 0)
        return "the menu's tab values";
    if (!Pattern("F7 C1 00 FC 0F 00 0F 95 C0 C3").Matches(Rip(takeAll + 0x94))) return "the menu's tab values";
    if (!Pattern(kPatternUpdateList).Matches(updateList)) return "the menu's refresh function";
    if (!Pattern("8B 41 10 C3").Matches(getCount)) return "the item count";
    uint8_t* getMember = Rip(getSelected + 0x4A);
    uint8_t* release = Rip(getSelected + 0xA8);
    if (moveItem != Rip(transfer + 0xD5) || getMember != Rip(getFilterFlag + 0x3D) || release != Rip(getFilterFlag + 0x6E))
        return "functions shared by the menu";

    const Pattern questPart(kPatternQuestCheck);
    uint8_t* quest = nullptr;
    for (uint8_t* p = moveItem; p < moveItem + 0x500; ++p) if (questPart.Matches(p)) { quest = p; break; }
    if (!quest) return "the quest item check";

    void** table = FindFunctionTable(base, ".?AVContainerMenu@@");
    if (!table) return "the container menu";
    auto* process = static_cast<uint8_t*>(table[4]);
    const Pattern zoomPart("0F 57 C0 48 8B 05 ?? ?? ?? ?? 0F 2E 80 50 01 00 00 0F 85");
    uint8_t* zoom = nullptr;
    for (uint8_t* p = process; p < process + 0x100; ++p) if (zoomPart.Matches(p)) { zoom = p; break; }
    if (!zoom) return "the container menu's message handler";

    g.getMember = reinterpret_cast<decltype(g.getMember)>(getMember);
    g.release = reinterpret_cast<decltype(g.release)>(release);
    g.getFilterFlag = reinterpret_cast<decltype(g.getFilterFlag)>(getFilterFlag);
    g.getCount = reinterpret_cast<decltype(g.getCount)>(getCount);
    g.isQuestItem = reinterpret_cast<decltype(g.isQuestItem)>(Rip(quest + 4));
    g.moveItem = reinterpret_cast<decltype(g.moveItem)>(moveItem);
    g.updateList = reinterpret_cast<decltype(g.updateList)>(updateList);
    g.processMessage = reinterpret_cast<decltype(g.processMessage)>(process);
    g.containerMode = reinterpret_cast<int*>(Rip(transfer + 0x110, 1));
    g.batchMove = Rip(takeAll + 0x0C, 1);
    g.player = reinterpret_cast<void**>(Rip(transfer + 0xEF));
    g.item3D = reinterpret_cast<void**>(Rip(zoom + 6));
    g.processSlot = &table[4];
    g_game = g;
    return nullptr;
}

bool InstallHook() {
    DWORD old;
    if (!VirtualProtect(g_game.processSlot, sizeof(void*), PAGE_READWRITE, &old)) return false;
    InterlockedExchangePointer(g_game.processSlot, reinterpret_cast<void*>(&HookProcessMessage));
    VirtualProtect(g_game.processSlot, sizeof(void*), old, &old);
    return true;
}

void ReadSettings() {
    wchar_t path[MAX_PATH], key[16] = L"";
    if (SiblingPath(L"SkyrimQoL.ini", path)) GetPrivateProfileStringW(L"StoreAll", L"Key", L"G", key, 16, path);
    const wchar_t c = towupper(key[0]);
    if (key[1] == 0 && ((c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9'))) g_key = c;
    else Log("Key must be one letter or digit, using G");
}

void Start(uint8_t* base) {
    ReadSettings();
    if (const char* missing = FindGame(base))
        Log("DISABLED: this game version is not recognised, or another mod changed the same code (%s)", missing);
    else if (!InstallHook()) Log("DISABLED: could not change the container menu");
    else Log("ACTIVE: press %c in one of your item tabs to store everything in it", static_cast<char>(g_key));
}

}  // namespace storeall
