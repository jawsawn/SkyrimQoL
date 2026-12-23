// Loads the game's real container menu into the game's own menu player and checks the "[V] Store All" hint.
// The addresses are for game version 1.7.104.0; the DLL itself does not use them.
#include "menuplayer.h"
#include "../src/storeallhint.h"
using namespace menuplayer;

static const std::string kMenu = "_root.Menu_mc.", kLists = kMenu + "InventoryLists_mc.", kList = kLists + "ItemsListHolder.List_mc",
    kBar = kMenu + "BottomBar_mc.", kTabs = kLists + "CategoriesListHolder.List_mc.";
static int g_held;
static decltype(g_getMember) g_realGet;
static decltype(g_release) g_realRelease;
static decltype(g_callObject) g_realCall;
static int g_calls;

struct Container : Menu {
    uint8_t self[0x200] = {}, list[0x80] = {};
    explicit Container(const char* file = "Interface/containermenu.swf", int platform = 0) : Menu(file) {
        Run(kMenu + "InitExtensions");
        Run(kMenu + "SetPlatform", { Num(platform), Bool(false) });
        Run(kLists + "SetCategoriesList", { Text("Theirs"), Num(1023 << 10), Bool(true), Text(""), Num(0), Bool(true), Text("All"), Num(1023), Bool(true),
            Text("Weapons"), Num(2), Bool(true), Text("Ingredients"), Num(64), Bool(true) });
        for (int i = 0; i < 6; ++i) {
            const std::string at = kList + ".EntriesA." + std::to_string(i);
            Object(at);
            Set(at + ".text", Text("Item"));
            Set(at + ".count", Num(1));
            Set(at + ".filterFlag", Num(i < 2 ? 2 : i < 4 ? 64 : 2 << 10));
            Set(at + ".enabled", Bool(true));
            Set(at + ".equipState", Num(0));
        }
        Object("_root.info");
        Set("_root.info.type", Num(2));
        Set("_root.info.damage", Num(9));
        Set("_root.info.name", Text("Item"));
        Run(kLists + "InvalidateListData");
        Run(kLists + "ShowCategoriesList", { Bool(false) });
        At<void*>(self, 0x10) = movie;
        At<void*>(self, storeall::kMenuItemList) = list;
        *storeall::g_game.containerMode = 0;
    }
    void Object(const std::string& path) {
        MenuValue v{};
        Call<void>(movie, 0x68, &v, static_cast<const char*>(nullptr), static_cast<const MenuValue*>(nullptr), 0u);
        Set(path, v);
    }
    void Frame(int n = 1) {  // as the game does: through the menu's function table
        while (n--) {
            At<MenuValue>(list, storeall::kListObject) = Get(kList);
            reinterpret_cast<void(__fastcall*)(void*, float, uint32_t)>(*storeallhint::g_slot)(self, 1 / 120.0f, 0);
        }
    }
    void Select() { Run(kMenu + "UpdateItemCardInfo", { Get("_root.info") }); }  // what the game sends for each selected item
    void Tab(int tab) {
        Set(kTabs + "selectedIndex", Num(tab));
        Run(kLists + "ShowItemsList");
        Frame(120);
        Select();
        Frame(2);
    }
    std::string String(const std::string& path) const {
        const MenuValue v = Get(path);
        if ((v.type & kTypeMask) != kString) return "";
        return v.type & kManaged ? *static_cast<const char* const*>(v.object) : static_cast<const char*>(v.object);
    }
    std::string Shown() const {
        std::string all;
        for (int i = 0; i < Number(kBar + "Buttons.length"); ++i) {
            const std::string button = kBar + "Buttons." + std::to_string(i) + ".";
            if (Number(button + "_visible") != 1) continue;
            all += (all.empty() ? "[" : "  [") + String(button + "PCButton") + "] " + String(button + "textField.text");
        }
        return all;
    }
};

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) return puts("usage: storeallhint_test <SkyrimSE.exe>"), 2;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    if (!MapImage(argv[1])) return puts("cannot read the exe"), 2;
    std::wstring folder = argv[1];
    folder.erase(folder.find_last_of(L"\\/") + 1);
    if (!ReadArchive(folder + L"Data\\Skyrim - Interface.bsa")) return puts("cannot read the menu files"), 2;

    puts("Finding the game's code");
    Check(!storeall::FindGame(g_base), "store all recognised");
    const char* missing = storeallhint::FindGame(g_base);
    Check(!missing, missing ? missing : "everything recognised");
    if (missing) return 1;
    Check(reinterpret_cast<uint8_t*>(storeallhint::g_advance) == g_base + 0x116EE30 && reinterpret_cast<uint8_t*>(storeallhint::g_slot) == g_base + 0x1971AB8 &&
        reinterpret_cast<uint8_t*>(g_callObject) == g_base + 0xCF6160, "they are the expected places");
    g_base[0x116EE45] ^= 1;
    Check(storeallhint::FindGame(g_base) != nullptr, "a changed function is rejected");
    g_base[0x116EE45] ^= 1;
    Check(SwapSlot(storeallhint::g_slot, reinterpret_cast<void*>(&storeallhint::HookAdvance)), "installed");
    Check(storeallhint::FindGame(g_base) != nullptr, "a second time is rejected");

    g_threadData[0] = 0;
    Start();
    g_realGet = g_getMember;
    g_realRelease = g_release;
    g_realCall = g_callObject;
    g_getMember = [](void* i, void* o, const char* n, MenuValue* out, bool d) { const bool ok = g_realGet(i, o, n, out, d); g_held += (out->type & kManaged) != 0; return ok; };
    g_release = [](void* i, MenuValue* v, void* o) { --g_held; g_realRelease(i, v, o); };
    g_callObject = [](void* i, void* o, MenuValue* r, const char* n, const MenuValue* a, size_t c, bool d) {
        ++g_calls;
        const bool ok = g_realCall(i, o, r, n, a, c, d);
        if (r) g_held += (r->type & kManaged) != 0;
        return ok;
    };

    puts("The real container menu");
    const auto shows = [](const Container& m, const std::string& expected, const char* what) {
        const std::string got = m.Shown();
        Check(got == expected, (std::string(what) + ": " + got).c_str());
        if (got != expected) printf("        expected %s\n", expected.c_str());
    };
    const std::string kOwn = "[E] $Equip  [R] $Store  [F] $Favorite", kWith = kOwn + "  [V] Store All", kTheirs = "[E] $Take  [R] $Take All";
    {
        Container m;
        m.Frame(5);
        Check(m.Number(kBar + "Buttons.length") == 4 && g_calls == 0, "just opened: nothing is added yet");
        m.Tab(0);
        shows(m, kTheirs, "the container's side");
        m.Tab(2);
        shows(m, kOwn, "your All tab");
        Check(m.Number(kBar + "Buttons.length") == 4 && g_calls == 0, "still nothing added");

        // Every single frame from here until the hint is up
        m.Set(kTabs + "selectedIndex", Num(3));
        m.Run(kLists + "ShowItemsList");
        bool placeholder = false;
        for (int i = 0; i < 200; ++i) {
            if (i == 100) m.Select();
            m.Frame();
            placeholder = placeholder || m.Shown().find("TEXT") != std::string::npos;
        }
        shows(m, kWith, "your Weapons tab");
        Check(!placeholder, "no frame shows a placeholder text");
        const double art = m.Number(kBar + "StoreAllHint.ButtonArt._width"), x = m.Number(kBar + "StoreAllHint._x"), before = m.Number(kBar + "Button3._x"),
            end = x + m.Number(kBar + "StoreAllHint.textField.textWidth");
        printf("        Favorite at %g, Store All from %g to %g, carry weight from 470\n", before, x, end);
        Check(art == m.Number(kBar + "Button3.ButtonArt._width") && m.Number(kBar + "StoreAllHint._y") == m.Number(kBar + "Button3._y"), "key picture as large and as high as the others");
        Check(x > before + m.Number(kBar + "Button3.textField.textWidth") && end < 470, "it overlaps nothing");
        const int calls = g_calls;
        m.Frame(600);
        Check(g_calls == calls, "nothing is redone while it stays up");
        for (int i = 0; i < 20; ++i) { m.Select(); m.Frame(); if (m.Shown() != kWith) break; }
        shows(m, kWith, "after choosing 20 items");
        m.Tab(4);
        shows(m, kWith, "your Ingredients tab");
        m.Tab(2);
        shows(m, kOwn, "back to All");
        m.Tab(0);
        shows(m, kTheirs, "back to the container's side");
        m.Tab(3);
        shows(m, kWith, "Weapons again");
        Check(m.Number(kBar + "Buttons.length") == 5, "there is still only one");

        m.Run(kBar + "HideButtons");
        m.Frame(2);
        shows(m, "", "the menu hides its hints");
        m.Run(kBar + "ShowButtons");
        m.Frame(2);
        shows(m, kWith, "and shows them again");
        for (int mode : { 1, 2, 3 }) {
            *storeall::g_game.containerMode = mode;
            m.Select();
            m.Frame(2);
            Check(m.Shown().find("Store All") == std::string::npos, mode == 1 ? "someone else's container: no hint" : mode == 2 ? "pickpocketing: no hint" : "follower: no hint");
        }
        *storeall::g_game.containerMode = 0;
        m.Select();
        m.Frame(2);
        shows(m, kWith, "a normal container");
        m.Run(kMenu + "SetPlatform", { Num(1), Bool(false) });
        m.Select();
        m.Frame(2);
        Check(m.Shown().find("Store All") == std::string::npos && m.Shown().find("Store") != std::string::npos, "controller: no hint");
        m.Run(kMenu + "SetPlatform", { Num(0), Bool(false) });
        m.Select();
        m.Frame(2);
        Check(m.Shown().find("[V] Store All") != std::string::npos, "keyboard again: hint is back");
        At<void*>(m.self, storeall::kMenuItemList) = nullptr;
        m.Frame();
        Check(true, "a menu without a list yet is left alone");
    }
    storeall::g_key = 'H';
    {
        Container m;
        m.Tab(3);
        shows(m, kOwn + "  [H] Store All", "opened again, with another key chosen");
        Check(m.Number(kBar + "StoreAllHint.ButtonArt._width") == 26, "which has its picture");
    }
    int pictures = 0;
    for (const char* c = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"; *c; ++c) {
        storeall::g_key = *c;
        Container m;
        m.Tab(3);
        const bool ok = m.Number(kBar + "StoreAllHint.ButtonArt._width") > 10;
        pictures += ok;
        if (!ok) printf("        no picture for %c\n", *c);
    }
    Check(pictures == 36, "all letters and digits have a picture");
    storeall::g_key = 'V';
    {
        Container m("Interface/containermenu.swf", 1);
        m.Tab(3);
        Check(m.Number(kBar + "Buttons.length") == 4, "opened with a controller: nothing is added");
    }
    {
        Container m;  // as if another mod's menu had a fifth button of its own
        m.Run(kBar + "Button3.duplicateMovieClip", { Text("Button4"), Num(50) });
        m.Tab(3);
        const int calls = g_calls;
        m.Frame(20);
        Check(m.Get(kBar + "StoreAllHint").type == 0 && storeallhint::g_failed && g_calls == calls, "another mod's menu: left alone, said once");
        storeallhint::g_failed = false;
    }
    Check(g_held == 0, "every menu value that was read was released");
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
