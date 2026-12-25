// Lets the real SkyrimSE.exe update an effect frame by frame and counts how often it asks the effect's conditions.
// Real game code: the whole function that decides and asks. Only the conditions themselves are replaced.
// The addresses are for game version 1.7.104.0.
#include "image.h"
#include "../src/effecttimer.h"
using namespace effecttimer;

static int g_asked;
static bool g_answer = true;
static bool Conditions(void*, void*, void*) { ++g_asked; return g_answer; }
static void* Self(void* p) { return p; }
static void NoCaster(void*, void*) {}
static void* g_table[16];
static void* g_target[4] = { g_table };
static uint8_t g_item[0x40];

struct Effect { uint8_t bytes[0x100]; };
static void Prepare(Effect& e, float age) {
    memset(&e, 0, sizeof(e));
    At<void*>(&e, 0x48) = g_item;
    At<void*>(&e, 0x50) = g_target;
    At<uint32_t>(&e, 0x7C) = 0x80;
    At<float>(&e, kAge) = age;
}
static void Update(Effect& e, float seconds, bool now = false) {  // as the game does: ask, then get older
    Real<void(void*, float, bool)>(0x5BB470)(&e, seconds, now);
    At<float>(&e, kAge) += seconds;
}
static int Asked(float age, float fps, float seconds) {
    static Effect e;
    Prepare(e, age);
    Update(e, 1 / fps, true);
    g_asked = 0;
    for (int i = 0, n = static_cast<int>(seconds * fps); i < n; ++i) Update(e, 1 / fps);
    return g_asked;
}
static bool About(int n, int wanted) { return n >= wanted - 1 && n <= wanted + 1; }

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: effecttimer_test <SkyrimSE.exe>"), 2;
    uint8_t* code = FindGame(g_base);
    Check(code == g_base + 0x5BB4FF, "found at the expected address");
    if (!code) return 1;
    for (void*& f : g_table) f = reinterpret_cast<void*>(&Self);
    Check(reinterpret_cast<const uint8_t*>(g_perSecond) == g_base + 0x3211400, "and how often to ask");
    At<float>(g_base, 0x3211400) = 1;  // set when the game first gets here
    At<int>(g_base, 0x3211404) = INT_MIN;
    Stub(0x4A6E20, &Conditions);
    Stub(0x2676C0, &NoCaster);
    Stub(0x5D2ED0, &NoCaster);
    const float hour = 3600;

    puts("The original game");
    Check(About(Asked(100, 120, 20), 20), "a new effect asks once a second");
    const int late = Asked(70 * hour, 60, 20);
    Check(late >= 17 && late <= 20, "after 70 hours at 60 FPS it still asks, a little late");
    Check(Asked(73 * hour, 120, 20) == 0, "after 73 hours at 120 FPS it never asks again");
    Check(Asked(146 * hour, 60, 20) == 0, "after 146 hours at 60 FPS neither");

    puts("With the change");
    const std::vector<uint8_t> before(code - 0x100, code + 0x200);
    Check(Install(code), "installed");
    bool rest = true;
    for (size_t i = 0; i < before.size(); ++i) rest &= before[i] == code[i - 0x100] || (i >= 0x100 && i < 0x100 + kReplaced);
    Check(rest, "nothing around it changed");
    bool same = true;
    for (float fps : { 30.0f, 60.0f, 120.0f }) for (float age : { 0.0f, 100.0f, 4 * hour }) same &= About(Asked(age, fps, 20), 20);
    Check(same, "new effects ask once a second, as before");
    bool old = true;
    for (float fps : { 30.0f, 60.0f, 120.0f, 144.0f }) for (float age : { 4.6f, 40.0f, 73.0f, 146.0f, 500.0f, 3000.0f }) {
        const int n = Asked(age * hour, fps, 20);
        if (!About(n, 20)) { old = false; printf("        %.0f hours at %.0f FPS: %d\n", age, fps, n); }
    }
    Check(old, "old effects too, from 4.6 to 3000 hours, at 30 to 144 FPS");

    static Effect many[300];
    for (Effect& e : many) Prepare(e, 100 * hour);
    g_asked = 0;
    for (Effect& e : many) Update(e, 1 / 120.0f);
    Check(g_asked == 300, "after loading a game, every old effect asks at once");
    g_asked = 0;
    for (int i = 0; i < 1200; ++i) for (Effect& e : many) Update(e, 1 / 120.0f);
    Check(g_asked >= 300 * 9 && g_asked < 300 * 120, "300 old effects at a time all keep asking");
    printf("        %d times in 10 seconds, 3000 wanted\n", g_asked);

    Effect& e = many[0];
    g_answer = false;
    for (int i = 0; i < 130; ++i) Update(e, 1 / 120.0f);
    Check(At<int>(&e, 0x80) == 0, "conditions no longer met: the effect hears of it within a second");
    g_answer = true;
    for (int i = 0; i < 130; ++i) Update(e, 1 / 120.0f);
    Check(At<int>(&e, 0x80) == 1, "met again: the same");
    g_asked = 0;
    Update(e, 0.001f, true);
    Check(g_asked == 1, "when the game wants to know now, it asks now");
    At<int>(&e, 0x80) = -1;
    for (int i = 0; i < 300; ++i) Update(e, 1 / 120.0f);
    Check(g_asked == 1, "effects without conditions are left alone");
    Check(!FindGame(g_base), "a second time: refused");
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
