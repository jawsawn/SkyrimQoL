// Runs the game's own menu player with the game's real menus, without starting the game: presses the mouse button in one
// menu, opens a second one before letting go, and then clicks in the first again. First the original, then with the fix.
#include "menuplayer.h"
#include "../src/mousefix.h"
#include "../src/stuckbuttons.h"
using namespace menuplayer;

static uint8_t g_ui[0x200];
static void* g_open[8];
static void Open(std::initializer_list<Menu*> menus) {
    uint32_t n = 0;
    for (Menu* m : menus) g_open[n++] = m->object;
    At<void**>(g_ui, 0x110) = g_open;
    At<uint32_t>(g_ui, 0x120) = n;
}

static uint32_t Buttons(const Menu& m) {  // which buttons the menu thinks are down
    float x, y;
    uint32_t buttons = 99;
    m.Frames(1);
    Call<void>(m.movie, 0x170, 0u, &x, &y, &buttons);
    return buttons;
}

static size_t Pressed() {
    size_t n = 0;
    for (const std::string& line : g_told) n += line.rfind("buttonPress", 0) == 0;
    return n;
}

// The complaint itself: a button of a message box, whose press opens another menu, and then the same button again.
static void RealButton(bool fixed) {
    Menu below("Interface/messagebox.swf"), above("Interface/dialoguemenu.swf");
    below.Frames(5);
    below.Run("_root.MessageMenu.setupButtons", { Bool(false), Text("Yes"), Text("No") });
    below.Frames(3);
    above.Frames(5);
    Open({ &below });
    g_told.clear();
    below.Move(870, 612);
    below.Mouse(2, 870, 612);
    below.Frames(1);
    Check(Pressed() == 1, "a real button reacts to the press");
    Open({ &below, &above });
    above.Mouse(3, 870, 612);
    above.Frames(1);
    below.Frames(1);
    Check(Pressed() == 1, "letting go elsewhere does not count as a click");
    Open({ &below });
    below.Mouse(2, 870, 612);
    below.Frames(1);
    Check(Pressed() == (fixed ? 2u : 1u), fixed ? "the next press works" : "the next press does nothing");
    below.Mouse(3, 870, 612);
    below.Frames(1);
    below.Click(870, 612);
    Check(Pressed() == (fixed ? 3u : 2u), "and the one after that works");
}

static void Run(bool fixed) {
    RealButton(fixed);
    Menu below("Interface/dialoguemenu.swf"), above("Interface/messagebox.swf");
    below.Frames(5);
    above.Frames(5);
    Open({ &below });
    below.Move(400, 400);
    below.Mouse(2, 400, 400);
    below.Frames(1);
    Check(Buttons(below) == 1, "the button goes down in the first menu");
    Open({ &below, &above });
    above.Mouse(3, 410, 400);
    below.Frames(1);
    above.Frames(1);
    Check(Buttons(below) == (fixed ? 0u : 1u), fixed ? "let go in the second menu: the first knows it too" : "let go in the second menu: the first thinks it is still down");
    Check(Buttons(above) == 0, "nothing is down in the second");
    if (!fixed) return;
    above.Click(500, 500);
    Check(Buttons(below) == 0 && Buttons(above) == 0, "a normal click in the second menu");
    below.Mouse(2, 400, 400);
    Check(Buttons(below) == 1, "the next press in the first menu is noticed");
    Open({ &above });  // the first menu is closed while the button is down
    above.Mouse(3, 400, 400);
    Check(Buttons(below) == 1, "a menu that is no longer open is left alone");
    At<void**>(g_ui, 0x110) = nullptr;
    At<uint32_t>(g_ui, 0x120) = 0;
    below.Mouse(2, 400, 400);
    above.Mouse(3, 400, 400);
    Check(Buttons(below) == 1, "no menus open at all");
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: stuckbuttons_test <SkyrimSE.exe>"), 2;
    std::wstring folder = argv[1];
    folder.erase(folder.find_last_of(L"\\/") + 1);
    if (!ReadArchive(folder + L"Data\\Skyrim - Interface.bsa")) return puts("cannot read the interface files"), 2;
    g_threadData[0] = 0;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    Start();
    At<void*>(g_base, 0x219E5C0) = g_ui;
    puts("The original game");
    Run(false);
    puts("With the fix");
    uint8_t* place = nullptr;
    Check(stuckbuttons::FindGame(g_base, place) && place == g_base + 0x116EE07 && stuckbuttons::g_ui == reinterpret_cast<uint8_t**>(g_base + 0x219E5C0), "found");
    Check(stuckbuttons::Install(place), "changed");
    Run(true);
    puts("Together with the fix for clicks on the wrong row");
    mousefix::Places places;
    Check(!mousefix::FindGame(g_base, places) && mousefix::Install(places), "both can be on");
    Check(menuevents::g_before && menuevents::g_after, "and both are called");
    Run(true);
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
