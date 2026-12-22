// Runs the game's own menu player with the game's real dialogue, container and inventory menus, without
// starting the game, and clicks in them: first in the original, then with the mouse fix installed.
// What counts is what the menu tells the game afterwards, for example "TopicClicked" with the topic's number.
#include "menuplayer.h"
#include "../src/mousefix.h"
using namespace menuplayer;

namespace {

constexpr float kX = 1300, kBeside = 400;  // over the dialogue lines, and to the left of them

int LastTold(const char* what, size_t value) {  // the given number of the last message with this name, or -1
    int found = -1;
    for (const auto& line : g_told) {
        if (line.compare(0, strlen(what), what) != 0) continue;
        const char* p = line.c_str() + strlen(what);
        double n = -1;
        for (size_t i = 0; i <= value && p; ++i) {
            p = strchr(p, ' ');
            if (p) n = atof(++p);
        }
        found = static_cast<int>(n);
    }
    return found;
}

// ---- dialogue
const std::string kDialogue = "_root.DialogueMenu_mc.", kTopics = kDialogue + "TopicList.";

struct Dialogue : Menu {
    explicit Dialogue(int platform = 0) : Menu("Interface/dialoguemenu.swf") {
        Run(kDialogue + "InitExtensions");
        Run(kDialogue + "SetPlatform", { Num(platform), Bool(false) });
        g_told.clear();
        g_note = nullptr;
    }
    void Show(int count, double restore = -1) {
        static const char* const kText[] = { "Zero", "One", "Two", "Three", "Four", "Five" };
        std::vector<MenuValue> list;
        for (int i = 0; i < count; ++i) { list.push_back(Text(kText[i])); list.push_back(Bool(true)); list.push_back(Num(100 + i)); }
        list.push_back(Num(restore));
        Run(kDialogue + "PopulateDialogueLists", list);
        Run(kDialogue + "DoShowDialogueList", { Bool(true), Bool(false) });
        Frames(40);
        Run(kDialogue + "OnVoiceReady");
        Frames(30);
    }
    int Pick(float x, float y) {  // clicks; returns the topic the game was told
        g_told.clear();
        Click(x, y);
        return LastTold("TopicClicked", 1) - 100;
    }
};

// ---- container and inventory
const std::string kItemMenu = "_root.Menu_mc.", kLists = kItemMenu + "InventoryLists_mc.", kItems = kLists + "ItemsListHolder.List_mc.";

struct ItemMenu : Menu {
    ItemMenu(const char* file, int platform) : Menu(file) {
        Run(kItemMenu + "InitExtensions");
        Run(kItemMenu + "SetPlatform", { Num(platform), Bool(false) });
        Run(kLists + "SetCategoriesList", { Text("All"), Num(1023), Bool(true), Text("Weapons"), Num(2), Bool(true), Text(""), Num(0), Bool(true), Text("Mine"), Num(1023 << 10), Bool(true) });
        static const char* const kText[] = { "Item 0", "Item 1", "Item 2", "Item 3", "Item 4", "Item 5", "Item 6", "Item 7" };
        for (int i = 0; i < 8; ++i) {
            MenuValue item{};
            Call<void>(movie, 0x68, &item, static_cast<const char*>(nullptr), static_cast<const MenuValue*>(nullptr), 0u);
            const std::string path = kItems + "EntriesA." + std::to_string(i);
            Set(path, item);
            Set(path + ".text", Text(kText[i]));
            Set(path + ".count", Num(1));
            Set(path + ".filterFlag", Num(2));
            Set(path + ".enabled", Bool(true));
            Set(path + ".equipState", Num(0));
        }
        Run(kLists + "InvalidateListData");
        Run(kLists + "ShowCategoriesList", { Bool(false) });
        Frames(40);
        g_told.clear();
        g_note = [this] { return " row " + std::to_string(static_cast<int>(Number(kItems + "iSelectedIndex"))); };
    }
    ~ItemMenu() { g_note = nullptr; }
    void Show() { Run(kLists + "ShowItemsList"); Frames(40); }
    // Clicks the way the game does for these menus: it sends "AttemptEquip". The call goes to wherever the
    // game's own call instruction leads. Returns the row the game was told to use.
    int Pick(uint8_t* gamesCall) {
        struct Args {
            virtual void* Destroy(unsigned) { return this; }
            virtual uint32_t Get(MenuValue** out) { *out = values; return 2; }
            MenuValue values[2] = { {}, Num(1) };
        } args;
        g_told.clear();
        reinterpret_cast<void(*)(void*, const char*, void*)>(Rip(gamesCall + 1))(movie, "AttemptEquip", &args);
        for (const auto& line : g_told)
            for (const char* told : { "ItemTransfer", "ItemSelect", "EquipItem" })
                if (line.compare(0, strlen(told), told) == 0) return atoi(line.c_str() + line.find(" row ") + 5);
        return -1;
    }
};

void Expect(const char* what, int cursor, int picked, int expected) {
    char text[200], cursorText[32] = "on no line";
    if (cursor >= 0) sprintf_s(cursorText, "on %d", cursor);
    sprintf_s(text, "%s: cursor %s, picked %d", what, cursorText, picked);
    Check(picked == expected, text);
}

void RunMenus(const mousefix::Places& places, bool fixed) {
    puts("Dialogue");
    {
        Dialogue m;
        m.Move(kX, 740);
        m.Show(6);
        const int row = static_cast<int>(m.RowUnderCursor());
        Check(row == 1, "new lines appear under a mouse that does not move");
        Expect("  click", row, m.Pick(kX, 740), fixed ? 1 : 0);
    }
    {
        Dialogue m;
        m.Move(kX, 790);
        m.Show(6, 100);
        const int row = static_cast<int>(m.RowUnderCursor());
        Expect("back to the same lines, mouse not moved", row, m.Pick(kX, 790), fixed ? row : 0);
    }
    {
        Dialogue m(1);
        m.Show(6);
        m.Move(kX, 740);
        Expect("controller in use: an unused cursor changes nothing", static_cast<int>(m.RowUnderCursor()), m.Pick(kX, 740), 0);
    }
    for (int row = 0; row < 4; ++row) {
        const float y = 690.0f + 48 * row;
        Dialogue m;
        m.Show(6);
        m.Move(kX, y);
        const int under = static_cast<int>(m.RowUnderCursor());
        Expect("normal use: move to a line and click", under, m.Pick(kX, y), row);
    }
    {
        Dialogue m;
        m.Show(6);
        m.Move(kX, 740);
        m.Mouse(4, kX, 740, -1);
        m.Frames(10);
        const int under = static_cast<int>(m.RowUnderCursor());
        Expect("after the mouse wheel", under, m.Pick(kX, 740), 2);
    }
    {
        Dialogue m;
        m.Show(6);
        m.Move(kX, 740);
        m.Move(kBeside, 740);
        Expect("click beside the lines, as in the original", static_cast<int>(m.RowUnderCursor()), m.Pick(kBeside, 740), 1);
    }

    uint8_t* const call = places.equip.front();
    for (const char* file : { "Interface/containermenu.swf", "Interface/inventorymenu.swf" }) {
        puts(file + 10);
        const float x = 540;
        float y = 0;  // the middle of item 3
        {
            ItemMenu m(file, 0);
            m.Show();
            for (float at = 500; at < 1000 && !y; at += 10) { m.Move(x, at); if (m.RowUnderCursor() == 3) y = at + 10; }
        }
        {
            ItemMenu m(file, 0);
            m.Show();
            m.Move(x, y - 60);
            m.Set(kItems + "bDisableInput", Bool(true));  // as the game does while it asks how many
            m.Move(x, y);
            const int none = m.Pick(call);
            Check(none == -1 && m.Number(kItems + "iSelectedIndex") == 2, "while the \"how many\" window is open, a click does nothing to the list");
            m.Set(kItems + "bDisableInput", Bool(false));
            m.Frames(5);
            Expect("mouse moved while that window was open, then click", static_cast<int>(m.RowUnderCursor()), m.Pick(call), fixed ? 3 : 2);
        }
        {
            ItemMenu m(file, 0);
            m.Show();
            m.Move(x, y);
            m.Run(kItems + "moveSelectionUp");
            m.Frames(5);
            Expect("highlight moved with the arrow key, then click", static_cast<int>(m.RowUnderCursor()), m.Pick(call), fixed ? 3 : 2);
        }
        {
            ItemMenu m(file, 0);
            m.Show();
            m.Move(x, y);
            Expect("normal use: move to an item and click", static_cast<int>(m.RowUnderCursor()), m.Pick(call), 3);
        }
        {
            ItemMenu m(file, 0);
            m.Show();
            m.Move(x, y);
            m.Mouse(4, x, y, -1);
            m.Frames(10);
            Expect("after the mouse wheel", static_cast<int>(m.RowUnderCursor()), m.Pick(call), 4);
        }
        {
            ItemMenu m(file, 1);
            m.Show();
            m.Move(x, y);
            m.Run(kItems + "moveSelectionUp");
            m.Frames(5);
            Expect("controller in use: an unused cursor changes nothing", static_cast<int>(m.RowUnderCursor()), m.Pick(call), 0);
        }
    }
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: mousefix_test <SkyrimSE.exe>"), 2;
    setvbuf(stdout, nullptr, _IONBF, 0);
    const std::wstring exe = argv[1];
    if (!ReadArchive(exe.substr(0, exe.find_last_of(L"/\\")) + L"/Data/Skyrim - Interface.bsa")) return puts("cannot read the game's menu files"), 2;
    menuplayer::Start();

    puts("Finding the code");
    mousefix::Places places;
    Check(mousefix::FindGame(g_base, places) == nullptr, "everything was recognised");
    const auto is = [](auto* fn, uint32_t rva) { return reinterpret_cast<uint8_t*>(fn) == g_base + rva; };
    Check(is(places.event, 0x116EE07) && places.equip.size() == 6 && is(mousefix::g_callMovie, 0xD4B150) && is(mousefix::g_callObject, 0xCF6160) &&
        is(mousefix::g_callMenu, 0x117A9D0) && is(g_getMember, 0xCF5A40) && is(g_release, 0xCF6890), "at the right places, six equip commands");

    puts("\n===== The original game (wrong picks are expected here)");
    RunMenus(places, false);

    puts("\n===== With the mouse fix");
    Check(mousefix::Install(places), "installed");
    mousefix::Places again;
    Check(mousefix::FindGame(g_base, again) != nullptr, "a second copy would refuse");
    uint8_t* const hook = Rip(places.equip[0] + 1);
    Check(std::all_of(places.equip.begin(), places.equip.end(), [&](uint8_t* c) { return *c == 0xE8 && Rip(c + 1) == hook; }), "all six equip commands go through it");
    RunMenus(places, true);

    puts("Cleaning up");
    Dialogue m;
    m.Show(6);
    m.Move(kX, 740);
    const MenuValue clip = m.Get(kTopics + "Entry5"), list = m.Get(kDialogue + "TopicList");
    const int clipRefs = *static_cast<int*>(clip.object), listRefs = *static_cast<int*>(list.object);
    const LONGLONG t = [] { LARGE_INTEGER n; QueryPerformanceCounter(&n); return n.QuadPart; }();
    for (int i = 0; i < 2000; ++i) {
        m.Set(kTopics + "iSelectedIndex", Num(i % 2 ? 0 : -1));
        mousefix::SelectUnderCursor(m.movie);
    }
    LARGE_INTEGER now, rate;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&rate);
    Check(m.Number(kTopics + "iSelectedIndex") == 1, "2000 corrections end on the right line");
    Check(*static_cast<int*>(clip.object) == clipRefs && *static_cast<int*>(list.object) == listRefs, "and leave nothing behind in the menu");
    printf("        one correction takes %.3f ms\n", (now.QuadPart - t) * 1000.0 / rate.QuadPart / 2000);
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
