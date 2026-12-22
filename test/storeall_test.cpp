// Maps the real SkyrimSE.exe into memory (without starting it) and runs the mod with a fake container
// menu. Items are moved by the game's own code, up to the final "remove from the player" call, which is
// recorded and compared with what the game's own Store button does.
// Only functions that need a running game are replaced with stubs.
// The addresses below are for game version 1.7.104.0; the DLL itself does not use them.
#include "../src/storeall.h"
using namespace storeall;
#include <algorithm>
#include <map>
#include <string>


static int g_failures = 0;
static void Check(bool ok, const char* what) {
    printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++g_failures;
}

static uint8_t* MapImage(const wchar_t* path) {
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return nullptr;
    std::vector<uint8_t> d(GetFileSize(f, nullptr));
    DWORD got;
    ReadFile(f, d.data(), static_cast<DWORD>(d.size()), &got, nullptr);
    CloseHandle(f);
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(d.data() + reinterpret_cast<IMAGE_DOS_HEADER*>(d.data())->e_lfanew);
    auto* base = static_cast<uint8_t*>(VirtualAlloc(nullptr, nt->OptionalHeader.SizeOfImage, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    memcpy(base, d.data(), nt->OptionalHeader.SizeOfHeaders);
    auto* sec = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i)
        memcpy(base + sec[i].VirtualAddress, d.data() + sec[i].PointerToRawData, std::min(sec[i].SizeOfRawData, sec[i].Misc.VirtualSize));
    // Adjust absolute addresses to where the image ended up, as Windows does.
    const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
    const uint64_t delta = reinterpret_cast<uint64_t>(base) - nt->OptionalHeader.ImageBase;
    for (DWORD at = 0; at < dir.Size;) {
        auto* block = reinterpret_cast<IMAGE_BASE_RELOCATION*>(base + dir.VirtualAddress + at);
        if (!block->SizeOfBlock) break;
        auto* entries = reinterpret_cast<WORD*>(block + 1);
        for (size_t i = 0; i < (block->SizeOfBlock - sizeof(*block)) / 2; ++i)
            if (entries[i] >> 12 == IMAGE_REL_BASED_DIR64) At<uint64_t>(base + block->VirtualAddress, entries[i] & 0xFFF) += delta;
        at += block->SizeOfBlock;
    }
    return base;
}

static uint8_t* g_base;
static void Stub(uint32_t rva, void* fn) {  // mov rax, fn / jmp rax
    uint8_t* at = g_base + rva;
    at[0] = 0x48; at[1] = 0xB8; memcpy(at + 2, &fn, 8); at[10] = 0xFF; at[11] = 0xE0;
}
template <class F> static void* Ptr(F* fn) { return reinterpret_cast<void*>(fn); }

// ---- the menu's script objects
using Object = std::map<std::string, MenuValue>;
static int g_interface, g_managed;
static MenuValue Num(double n) { MenuValue v{}; v.type = kNumber; v.number = n; return v; }
static MenuValue Bool(bool b) { MenuValue v{}; v.type = kBoolean; v.boolean = b; return v; }
static MenuValue Obj(Object& o, uint32_t type) { MenuValue v{}; v.iface = &g_interface; v.type = type; v.object = &o; return v; }
static bool GetMember(void* iface, void* object, const char* name, MenuValue* out, bool isDisplayObject) {
    auto& o = *static_cast<Object*>(object);
    const auto it = o.find(name);
    if (iface != &g_interface || it == o.end() || isDisplayObject != (o.count("_filterer") != 0)) return false;
    *out = it->second;
    if (out->type & kManaged) ++g_managed;
    return true;
}
static void Release(void*, MenuValue* v, void*) { v->type = 0; --g_managed; }

// ---- fake game objects
struct Removed { void* item; int count; int reason; void* extra; void* to; bool operator==(const Removed& o) const { return !memcmp(this, &o, sizeof(o)); } };
static std::vector<Removed> g_removed;
static std::vector<int> g_batchDuring;
static uint8_t g_player[0x400], g_container[0x100], g_menu[0x200], g_list[0x80], g_preview[0x200];
static void *g_playerVtable[0x400], *g_itemVtable[0x100];
static int g_refreshes, g_passedOn, g_questMessages;
static void *g_refreshedList, *g_refreshedFor;
static bool g_refuse;

static void* Null() { return nullptr; }
static void Nothing() {}
static float NoWeight(void*) { return 0; }
static void LookupContainer(void*, void** out) { *out = g_container; ++At<int>(g_container, 0x28); }
static void* RemoveItem(void*, void* handle, void* item, int count, int reason, void* extra, void* to, void*, void*) {
    Removed r;
    memset(&r, 0, sizeof(r));
    r.item = item; r.count = count; r.reason = reason; r.extra = extra; r.to = to;
    g_removed.push_back(r);
    g_batchDuring.push_back(*g_game.batchMove);
    return handle;
}
static bool ExtraIsQuest(void* extra) { return extra == g_itemVtable; }  // marker used by Item::quest
static void QuestMessage() { ++g_questMessages; }
static void UpdateList(void* list, void* player) {
    ++g_refreshes; g_refreshedList = list; g_refreshedFor = player;
    At<uint8_t>(list, kListUpdating) = 1;
}
static uint32_t OriginalProcess(void*, void*) { ++g_passedOn; return 77; }

struct Item {
    const char* name; uint32_t flag; int count; int equip = 0; bool favorite = false; bool quest = false;
    uint8_t form[0x40] = {}, entry[0x20] = {}, row[0x40] = {};
    void* extraList[2] = {};
    Object object;
};
static std::vector<Item> g_items;
static std::vector<void*> g_rows;
static Object g_itemsList, g_filterer;

static void Build(uint32_t tab) {
    g_rows.clear();
    for (Item& i : g_items) {
        At<void*>(i.form, 0) = g_itemVtable;
        At<void*>(i.entry, 0) = i.form;
        i.extraList[0] = i.quest ? g_itemVtable : nullptr;
        At<void*>(i.entry, 8) = i.extraList;
        At<int>(i.entry, 0x10) = i.count;
        i.object = { { "filterFlag", Num(i.flag) }, { "equipState", Num(i.equip) }, { "favorite", Num(i.favorite) } };
        At<void*>(i.row, kItemEntry) = i.entry;
        At<MenuValue>(i.row, kItemObject) = Obj(i.object, kObject);
        g_rows.push_back(i.row);
    }
    g_filterer = { { "iItemFilter", Num(tab) } };
    g_itemsList = { { "_filterer", Obj(g_filterer, kObject | kManaged) }, { "bDisableInput", Bool(false) }, { "selectedIndex", Num(0) } };
    memset(g_menu, 0, sizeof(g_menu));
    memset(g_list, 0, sizeof(g_list));
    At<MenuValue>(g_list, kListObject) = Obj(g_itemsList, kDisplayObject | kManaged);
    At<void*>(g_list, kListItems) = g_rows.data();
    At<uint32_t>(g_list, kListCount) = static_cast<uint32_t>(g_rows.size());
    At<void*>(g_menu, kMenuItemList) = g_list;
    At<uint32_t>(g_menu, kMenuChangedCount) = 3;
    *g_game.containerMode = 0;
    g_removed.clear(); g_batchDuring.clear();
    g_refreshes = g_passedOn = g_questMessages = 0;
}

// Sends an input event to the menu the way the game does: through its function table.
static uint32_t Send(uint32_t type, uint32_t key, uint32_t message = 6) {
    uint32_t event[8] = { type, key };
    uint8_t data[0x20] = {}, msg[0x20] = {};
    At<void*>(data, 0x10) = event;
    At<uint32_t>(msg, 8) = message;
    At<void*>(msg, 0x10) = data;
    return reinterpret_cast<uint32_t(__fastcall*)(void*, void*)>(*g_game.processSlot)(g_menu, msg);
}
static std::string Moved() {
    std::string s;
    for (const Removed& r : g_removed)
        for (const Item& i : g_items) if (r.item == i.form) s += (s.empty() ? "" : ", ") + std::to_string(r.count) + " " + i.name;
    return s;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) return puts("usage: image_test <SkyrimSE.exe>"), 2;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    uint8_t* base = g_base = MapImage(argv[1]);
    if (!base) return puts("cannot read the exe"), 2;
    static const uint8_t start[] = { 0x48,0x8B,0xC4,0x44,0x88,0x48,0x20 };
    if (memcmp(base + 0x9120D0, start, sizeof(start)) != 0) return puts("this test only knows game version 1.7.104.0"), 2;

    puts("Finding the game's code");
    const ULONGLONG t0 = GetTickCount64();
    const char* missing = FindGame(base);
    printf("        took %llu ms\n", GetTickCount64() - t0);
    Check(missing == nullptr, missing ? missing : "everything recognised");
    if (missing) return 1;
    const auto is = [&](auto* p, uint32_t rva) { return reinterpret_cast<uint8_t*>(p) == base + rva; };
    Check(is(g_game.getMember, 0xCF5A40) && is(g_game.release, 0xCF6890) && is(g_game.getFilterFlag, 0x915090) && is(g_game.getCount, 0x228E80) &&
        is(g_game.isQuestItem, 0x228E90) && is(g_game.moveItem, 0x9120D0) && is(g_game.updateList, 0x905930) && is(g_game.processMessage, 0x90FF70),
        "functions are the expected ones");
    Check(is(g_game.containerMode, 0x32560B8) && is(g_game.batchMove, 0x3258AC8) && is(g_game.player, 0x3230778) && is(g_game.item3D, 0x32309F8) &&
        is(g_game.processSlot, 0x1971AB0), "data addresses are the expected ones");

    puts("Fail-safe");
    for (uint32_t at : { 0x9116C0u, 0x913DE6u, 0x9052C4u, 0x9150B0u, 0x90596Fu, 0x116EDE8u, 0x1172B81u, 0x912464u, 0x228E82u, 0x940F42u, 0x91000Cu }) {
        base[at] ^= 1;
        if (!FindGame(base)) { printf("        changed byte at %X was accepted\n", at); ++g_failures; }
        base[at] ^= 1;
    }
    Check(FindGame(base) == nullptr, "any changed function is rejected, restored code is accepted");
    const std::vector<uint8_t> before(base + 0x1000, base + 0x2076000);
    Check(InstallHook(), "hook installed");
    size_t changed = 0;
    for (size_t i = 0; i < before.size(); ++i) changed += before[i] != base[0x1000 + i] && (i + 0x1000) / 8 != 0x1971AB0 / 8;
    Check(changed == 0 && *g_game.processSlot == Ptr(&HookProcessMessage), "only one entry of the container menu's function table changed");

    const Game found = g_game;
    Check(FindGame(base) != nullptr, "a second mod doing the same is rejected");
    g_game = found;
    g_game.processMessage = &OriginalProcess;
    *g_game.player = g_player;
    *g_game.item3D = g_preview;
    At<void*>(g_player, 0) = g_playerVtable;
    std::fill(std::begin(g_playerVtable), std::end(g_playerVtable), Ptr(&Null));
    std::fill(std::begin(g_itemVtable), std::end(g_itemVtable), Ptr(&Null));
    g_playerVtable[0x2B0 / 8] = Ptr(&RemoveItem);
    g_container[0x1A] = 0x3D;
    At<int>(g_container, 0x28) = 1000;
    Stub(0xCF5A40, Ptr(&GetMember));
    Stub(0xCF6890, Ptr(&Release));
    Stub(0x17EBE0, Ptr(&LookupContainer));
    Stub(0x172D30, Ptr(&ExtraIsQuest));
    Stub(0x2292F0, Ptr(&Null));
    Stub(0x991A30, Ptr(&QuestMessage));
    Stub(0x941290, Ptr(&Null));
    Stub(0x940270, Ptr(&Nothing));
    Stub(0x905930, Ptr(&UpdateList));
    Stub(0x90FA80, Ptr(&Nothing));
    Stub(0x1F37B0, Ptr(&NoWeight));

    constexpr uint32_t kWeapons = 2, kIngredients = 0x40, kBooks = 0x80, kAll = 0x3FF, kContainer = 10;
    g_items = {
        { "salt", kIngredients, 12 }, { "iron sword", kWeapons, 1, 3 }, { "steel sword", kWeapons, 2 }, { "wheat", kIngredients, 1 },
        { "ice wraith teeth", kIngredients, 4, 0, true }, { "jarrin root", kIngredients, 1, 0, false, true }, { "book", kBooks, 1 },
        { "garlic in the chest", kIngredients << kContainer, 9 }, { "iron dagger", kWeapons, 1, 0, true }, { "deathbell", kIngredients, 300 },
    };

    puts("Storing one type");
    Build(kIngredients);
    const uint32_t result = Send(5, 'G');
    printf("        moved: %s\n", Moved().c_str());
    Check(Moved() == "12 salt, 1 wheat, 300 deathbell", "all ingredients are stored in full; favorites and quest items stay");
    Check(result == 0 && g_passedOn == 0, "the key press is marked as handled");
    Check(g_refreshes == 1 && g_refreshedList == g_list && g_refreshedFor == g_player && At<uint32_t>(g_menu, kMenuChangedCount) == 0,
        "the whole list is refreshed once, afterwards");
    Check(std::count(g_batchDuring.begin(), g_batchDuring.end(), 1) == 3 && *g_game.batchMove == 0, "refreshes are paused while moving, then back on");
    Check(g_questMessages == 0, "no \"cannot remove quest items\" message");
    const std::vector<Removed> ours = g_removed;
    Send(5, 'G');
    Check(g_removed.size() == 3, "pressing again before the refresh does nothing");

    Build(kWeapons);
    Send(5, 'G');
    Check(Moved() == "2 steel sword", "weapons: equipped and favorited ones stay");

    puts("Compared with the game's own Store button");
    Build(kIngredients);
    for (int row : { 0, 3, 9 }) {
        At<uint8_t>(g_list, kListUpdating) = 0;
        g_itemsList["selectedIndex"] = Num(row);
        MenuValue args[2] = { Num(g_items[row].count), Bool(false) };
        uint8_t call[0x38] = {};
        At<void*>(call, 0x18) = g_menu;
        At<void*>(call, 0x28) = args;
        reinterpret_cast<void(__fastcall*)(void*)>(base + 0x9116B0)(call);
    }
    Check(g_removed == ours, "same items, amounts, reason and destination");

    puts("Times it must do nothing");
    const auto quiet = [&](uint32_t type, uint32_t key) { Send(type, key); return g_removed.empty() && g_refreshes == 0; };
    Build(kAll);
    Check(quiet(5, 'G'), "\"All\" tab");
    Build(kIngredients << kContainer);
    Check(quiet(5, 'G'), "a tab of the container's side");
    Build(kAll << kContainer);
    Check(quiet(5, 'G'), "the container's \"All\" tab");
    Build(0);
    g_filterer = { { "iItemFilter", Num(4294967295.0) } };
    Check(quiet(5, 'G'), "no tab chosen yet");
    for (int mode : { 1, 2, 3 }) {
        Build(kIngredients);
        *g_game.containerMode = mode;
        Check(quiet(5, 'G'), mode == 1 ? "someone else's container" : mode == 2 ? "pickpocketing" : "follower");
    }
    Build(kIngredients);
    g_itemsList["bDisableInput"] = Bool(true);
    Check(quiet(5, 'G'), "amount slider open");
    Build(kIngredients);
    At<float>(g_preview, 0x150) = 1;
    Check(quiet(5, 'G') && g_passedOn == 1, "item zoomed in");
    At<float>(g_preview, 0x150) = 0;
    Build(kIngredients);
    Check(quiet(6, 'G') && quiet(5, 'R') && quiet(2, 'G') && g_passedOn == 3, "key release, other keys and mouse: passed on to the game");
    Build(kIngredients);
    Check(Send(5, 'G', 8) == 77 && g_removed.empty() && g_passedOn == 1, "other menu messages: passed on to the game");
    Build(kBooks);
    g_items[6].count = 0;
    Build(kBooks);
    Check(quiet(5, 'G'), "empty tab");
    Check(g_managed == 0, "every menu value that was read was released");

    puts("Settings file");
    wchar_t ini[MAX_PATH];
    SiblingPath(L"SkyrimQoL.ini", ini);
    const auto keyFrom = [&](const char* text) {
        DeleteFileW(ini);
        if (text) { HANDLE f = CreateFileW(ini, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); DWORD n; WriteFile(f, text, static_cast<DWORD>(strlen(text)), &n, nullptr); CloseHandle(f); }
        g_key = 'G';
        ReadSettings();
        DeleteFileW(ini);
        return g_key;
    };
    Check(keyFrom(nullptr) == 'G' && keyFrom("[StoreAll]\r\nKey=G\r\n") == 'G', "no file, or the default: G");
    Check(keyFrom("; note\r\n[StoreAll]\r\nKey = h \r\n") == 'H' && keyFrom("[StoreAll]\r\nKey=5") == '5', "another letter or digit is used");
    Check(keyFrom("[StoreAll]\r\nKey=F5\r\n") == 'G' && keyFrom("[StoreAll]\r\nKey=\r\n") == 'G', "anything else falls back to G");
    g_key = 'H';
    Build(kIngredients);
    Check(quiet(5, 'G') && (Send(5, 'H'), g_removed.size() == 3), "the chosen key stores, G no longer does");

    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
