// Waits with the real SkyrimSE.exe's own menu code, frame by frame, and counts how long it takes and how many hours pass.
// Only what an hour does to the world, and the menu's pictures, are replaced.
// The addresses are for game version 1.7.104.0; the DLL itself does not use them.
#include "image.h"
#include "../src/fastwait.h"

static uint8_t g_menu[0x100], g_player_[0x1000], g_ui[0x400];
static int g_hours, g_slider, g_closed;

static void HourPasses(void* player) {
    ++g_hours;
    uint32_t& left = At<uint32_t>(player, 0x8F4);
    left = left > 3600 ? left - 3600 : 0;
}
struct Result { void* iface; uint32_t type, pad; double number; };
static bool MenuCall(void*, void*, Result* result, const char* name, Result* args, size_t, bool) {
    if (!strcmp(name, "getSliderValue")) { result->type = 3; result->number = g_slider; }
    if (!strcmp(name, "modifySliderValue")) g_slider += static_cast<int>(args->number);
    return true;
}
static void Message(void*, void*, int message, void*) { if (message == 3) ++g_closed; }
static void Nothing() {}

struct Took { double seconds; int hours, closed; };
static Took Wait(int hours, double fps, int cancelAfter = 0) {
    memset(g_menu, 0, sizeof(g_menu));
    At<uint32_t>(g_menu, 0x40) = 8;
    g_menu[0x51] = 1;
    g_slider = hours; g_hours = g_closed = 0;
    At<uint32_t>(g_player_, 0x8F4) = hours * 3600;
    At<float>(g_base, 0x3275608) = static_cast<float>(1 / fps);
    uint8_t update[0x18] = {};
    int frames = 0;
    while (g_menu[0x51] && frames < 100000) {
        Real<int(void*, void*)>(0x974E00)(g_menu, update);
        ++frames;
        if (cancelAfter && g_hours == cancelAfter) break;
    }
    return { frames / fps, g_hours, g_closed };
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: fastwait_test <SkyrimSE.exe>"), 2;
    g_threadData[0] = 0;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    At<void*>(g_base, 0x3230778) = g_player_;
    At<void*>(g_base, 0x21A05C8) = g_ui;
    Stub(0x749560, &HourPasses);
    Stub(0xCF6160, &MenuCall);
    Stub(0x1B47F0, &Message);
    for (uint32_t rva : { 0x975470, 0x975B40, 0x975900 }) Stub(rva, &Nothing);
    const std::vector<uint8_t> before(g_base + 0x1000, g_base + 0x1000 + 0x17C6000);

    puts("The original game");
    Took t = Wait(24, 60);
    printf("        24 hours took %.1f seconds\n", t.seconds);
    Check(t.hours == 24 && t.closed == 1 && t.seconds > 23.5 && t.seconds < 25, "one second for each hour, then the menu closes");

    puts("With the change");
    uint8_t* const place = fastwait::FindGame(g_base);
    Check(place == g_base + 0x974FD3, "found, at the expected address");
    if (!place) return 1;
    Check(fastwait::Install(place, 500), "installed");
    size_t outside = 0;
    for (size_t i = 0; i < before.size(); ++i) outside += before[i] != g_base[0x1000 + i] && (i + 0x1000 < 0x974FD3 || i + 0x1000 >= 0x974FD7);
    Check(!outside && At<float>(g_base, 0x1B5BE28) == 1.0f, "nothing else was changed, the number that the rest of the game uses is still 1");
    for (double fps : { 120.0, 60.0, 30.0 }) {
        t = Wait(24, fps);
        printf("        24 hours took %.1f seconds at %.0f FPS\n", t.seconds, fps);
        Check(t.hours == 24 && t.closed == 1 && t.seconds > 4.5 && t.seconds < 6, "every hour passes once, about five times as fast");
    }
    t = Wait(1, 120);
    Check(t.hours == 1 && t.closed == 1, "one hour");
    t = Wait(24, 120, 5);
    Check(t.hours == 5 && g_slider == 19, "can still be stopped halfway, the slider follows");
    t = Wait(24, 3);
    Check(t.hours == 24 && t.closed == 1 && t.seconds > 7, "at a very low frame rate: one hour per frame, none skipped");

    puts("Other games");
    Check(!fastwait::FindGame(g_base), "a second time: refused");
    memcpy(place, before.data() + 0x974FD3 - 0x1000, 4);
    Check(fastwait::FindGame(g_base) == place && fastwait::Install(place, 2000), "restored code is accepted again");
    t = Wait(24, 120);
    printf("        24 hours took %.1f seconds at 2000%%\n", t.seconds);
    Check(t.hours == 24 && t.seconds < 1.5, "the highest speed");
    memcpy(place, before.data() + 0x974FD3 - 0x1000, 4);
    fastwait::FindGame(g_base) && fastwait::Install(place, 100);
    t = Wait(24, 60);
    Check(t.hours == 24 && t.seconds > 23.5 && t.seconds < 25, "100% is the original speed");
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
