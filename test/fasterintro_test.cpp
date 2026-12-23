// Runs the game's own clock, sound group and playback speed code from the real SkyrimSE.exe through a whole cart ride.
// Only looking up records is replaced, as no game data is loaded.
// The addresses are for game version 1.7.104.0; the DLL itself does not use them.
#include "image.h"
#include "../src/fps.h"
#include "../src/fasterintro.h"
using namespace fasterintro;

static uint8_t g_player_[0x1000], g_quest[0x400], g_voices[0x100], g_parent[0x100], g_sound[0x200];
static float g_history[8];
static float g_titleSeconds;
static bool g_wrongRecord;
static uint8_t* g_clock;  // the game's real one
static uint32_t g_now;

static void* FindFile(void*, const char* name) { return strcmp(name, "Skyrim.esm") ? nullptr : g_player_; }
static bool IsLoaded(void*) { return true; }
static void ToLoadedId(void*, uint32_t*) {}
static void* FindById(uint32_t id) { return g_wrongRecord ? g_player_ : id == 0x3372B ? g_quest : id == 0x876BD ? g_voices : nullptr; }
static void Titles(void*, float seconds, uint32_t) { g_titleSeconds = seconds; }

struct Second { float game, real, milliseconds, longest; };
static Second Run(int fps, int stage) {  // one second at this frame rate, through the call in the game's main loop
    At<uint16_t>(g_quest, 0x228) = static_cast<uint16_t>(stage);
    Second s{};
    double at = g_now;
    auto* call = g_base + 0x659D80;
    const auto tick = reinterpret_cast<void(__fastcall*)(void*, uint32_t)>(call + 5 + At<int32_t>(call, 1));
    for (int i = -20; i < fps; ++i) {  // the first ones fill the game's smoothing
        at += 1000.0 / fps;
        g_now = static_cast<uint32_t>(at);
        const uint32_t before = At<uint32_t>(g_clock, 0x20);
        tick(g_clock, g_now);
        if (i < 0) continue;
        s.game += At<float>(g_clock, 0x18);
        s.real += At<float>(g_clock, 0x1C);
        s.milliseconds += At<uint32_t>(g_clock, 0x20) - before;
        s.longest = std::max(s.longest, At<float>(g_clock, 0x18));
    }
    printf("        %3d FPS, stage %2d: the game moved on %.2f s, menus %.2f s, scripts %.0f ms, longest tick %.1f ms\n",
        fps, stage, s.game, s.real, s.milliseconds, s.longest * 1000);
    return s;
}
static bool Near(float a, float b, float by = 0.04f) { return a > b - by && a < b + by; }
// The game's script clock drops fractions of a millisecond, so even unchanged it runs up to 7% slow.
static bool All(const Second& s, float speed) {
    return Near(s.game, speed) && Near(s.real, speed) && s.milliseconds > 930 * speed && s.milliseconds < 1010 * speed;
}
static float NewLineSpeed() { return Real<float(void*)>(0xCD5CC0)(g_sound); }  // what the game gives to XAudio2

static float g_step, g_delta;
static void Physics(float delta, bool, bool) { g_delta = delta; g_step = *fps::g_game.maxTime; }

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: fasterintro_test <SkyrimSE.exe>"), 2;
    g_threadData[0] = 0;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    puts("Finding the game code");
    Places places;
    const char* missing = FindGame(g_base, places);
    if (missing) printf("        not found: %s\n", missing);
    Check(!missing && places.tick.call == g_base + 0x659D80 && reinterpret_cast<uint8_t*>(g_tick) == g_base + 0xCE36B0 &&
        *places.titles == g_base + 0x116EE30, "found, at the expected addresses");
    if (missing) return 1;
    Check(reinterpret_cast<uint8_t*>(g_soundGroupTable) == g_base + 0x1834E30 && reinterpret_cast<uint8_t*>(g_questTable) == g_base + 0x1860910, "quests and sound groups");
    Check(Real<uint32_t(void*)>(0x3D1220)((At<uint16_t>(g_quest, 0x228) = 35, g_quest)) == 35, "the game reads a quest's stage from the same place");

    g_clock = g_base + 0x32755F0;
    At<void*>(g_clock, 0) = g_history;
    At<uint8_t>(g_clock, 0x38) = 8;
    void* player = g_player_;
    horse::g_player = &player;
    At<void*>(g_player_, 0x60) = g_player_;
    At<void*>(g_quest, 0) = g_questTable;
    static uint8_t* recordsPointer = g_player_;
    records::g_records = &recordsPointer;
    records::g_findFile = &FindFile; records::g_isLoaded = &IsLoaded; records::g_toLoadedId = &ToLoadedId; records::g_findRecord = &FindById;
    for (auto* group : { g_voices, g_parent }) {  // the voice group and the one above it, with the game's own functions
        At<void*>(group, 0) = g_soundGroupTable;
        At<void*>(group, 0x30) = g_base + 0x1835048;
        At<float>(group, 0x30 + 0x24) = 1.0f;
    }
    At<void*>(g_voices, 0x30 + 0x10) = g_parent;
    At<uint8_t>(g_sound, 0xC0) = 100;  // percent
    At<void*>(g_sound, 0xB0) = g_voices + 0x30;

    puts("The original game");
    Check(All(Run(144, 20), 1.0f), "one second takes one second");
    Check(NewLineSpeed() == 1.0f, "people talk at normal speed");

    puts("With the change, only for the cart ride");
    g_untilDragon = false;
    g_titles = &Titles;
    *places.titles = reinterpret_cast<void*>(&Titles);
    Check(Install(places), "installed");
    const auto titles = [] { reinterpret_cast<void(__fastcall*)(void*, float, uint32_t)>(At<void*>(g_base, 0x1980E48 + 5 * 8))(nullptr, 0.01f, 0); return g_titleSeconds; };
    At<void*>(g_player_, 0x60) = nullptr;
    Check(All(Run(144, 20), 1.0f), "nothing happens before there is a world");
    At<void*>(g_player_, 0x60) = g_player_;
    g_wrongRecord = true;
    Check(All(Run(144, 20), 1.0f), "nothing happens if the quest is not what it should be");
    g_wrongRecord = false;
    Check(All(Run(144, 0), 1.0f) && All(Run(144, 12), 1.0f), "normal speed while everyone is put on the carts");
    Check(NewLineSpeed() == 1.0f && titles() == 0.01f, "with normal voices and titles");
    Check(All(Run(144, 15), 2.0f), "twice as fast once the ride begins: game, menus and scripts alike");
    Check(NewLineSpeed() == 2.0f, "people talk twice as fast");
    Check(Near(titles(), 0.02f, 0.0001f), "the opening titles keep up");
    bool all = true;
    for (int stage : { 20, 22, 25, 30, 32, 35, 37, 40 }) all &= All(Run(144, stage), 2.0f);
    Check(all, "all the way into Helgen");
    At<uint32_t>(g_clock, 0x34) = 1;
    Second s = Run(144, 37);
    Check(s.game == 0 && s.real == 0, "stands still while paused");
    At<uint32_t>(g_clock, 0x34) = 0;
    At<uint32_t>(g_clock, 0x24) = g_now;

    puts("Slow computers");
    s = Run(60, 37);
    Check(All(s, 2.0f) && s.longest < 0.0345f, "60 FPS still reaches double speed");
    s = Run(45, 37);
    Check(All(s, 1.5f) && s.longest < 0.035f, "45 FPS: 1.5 times, because a tick must not get longer than at 30 FPS");
    Check(Near(NewLineSpeed(), 1.5f), "voices follow");
    Check(All(Run(24, 37), 1.0f), "24 FPS: left alone");

    puts("Physics with the FPS feature");
    Check(fps::ResolveGame(g_base), "found");
    fps::g_origSetPhysicsTime = &Physics;
    all = true;
    for (int rate : { 60, 90, 120, 144, 240 }) {
        Run(rate, 37);
        fps::HookSetPhysicsTime(At<float>(g_clock, 0x18), false, false);
        printf("        %3d FPS: %.2f ms of game time in steps of %.2f ms\n", rate, g_delta * 1000, g_step * 1000);
        all &= g_step <= 1.0f / 60 + 1e-6f && g_step <= g_delta + 1e-6f;
    }
    Check(all, "steps never get bigger than the original game's");

    puts("Four times as fast");
    const auto voiceLimit = [&] { return At<float>(Rip(places.voiceLimit), 0); };
    Check(places.voiceLimit == g_base + 0xCD787E && voiceLimit() == 2.0f, "at double speed the game's own voice limit is left alone");
    g_wanted = 4.0f;
    Check(RaiseVoiceLimit(places.voiceLimit) && voiceLimit() == 4.0f && At<float>(g_base, 0x1B5BE44) == 2.0f, "raised for sounds, and for nothing else");
    s = Run(144, 37);
    Check(All(s, 4.0f) && s.longest < 0.0345f && NewLineSpeed() == 4.0f, "144 FPS: four times, voices too");
    s = Run(125, 37);
    Check(All(s, 4.0f) && s.longest < 0.0345f, "125 FPS as well");
    s = Run(100, 37);
    Check(All(s, 3.333f) && Near(NewLineSpeed(), 3.333f), "100 FPS: 3.3 times");
    Check(All(Run(60, 37), 2.0f), "60 FPS: twice");
    all = true;
    for (int rate : { 60, 100, 120, 144, 240 }) {
        Run(rate, 37);
        fps::HookSetPhysicsTime(At<float>(g_clock, 0x18), false, false);
        printf("        %3d FPS: %.2f ms of game time in steps of %.2f ms\n", rate, g_delta * 1000, g_step * 1000);
        all &= g_step <= 1.0f / 60 + 1e-6f && g_delta <= 3 * g_step;
    }
    Check(all, "physics keeps up: never more than the 3 steps per frame the game allows");
    g_wanted = 2.0f;

    puts("The end of the ride");
    Check(All(Run(144, 39), 1.0f) && NewLineSpeed() == 1.0f && titles() == 0.01f, "normal speed when the second cart has stopped");
    Check(All(Run(144, 40), 1.0f), "and it stays that way");
    all = true;
    for (int stage : { 41, 42, 43, 50, 54, 70, 75, 80, 100, 160, 200, 255, 900, 1000 }) all &= All(Run(144, stage), 1.0f);
    Check(all, "through getting off, making your character and the rest of the game");
    Check(All(Run(144, 0), 1.0f) && All(Run(144, 15), 2.0f), "another new game is sped up again");
    Check(All(Run(144, 41), 1.0f), "also ends when the first cart stops first");
    Check(All(Run(144, 1000), 1.0f), "loading an old save changes nothing");
    At<uint8_t>(g_clock, 0x38) = 0;
    Run(144, 0);
    Check(Near(Run(144, 20).game, 1.0f), "left alone if the game's frame smoothing is off");
    At<uint8_t>(g_clock, 0x38) = 8;
    g_wanted = 1.5f;
    Run(144, 0);
    Check(All(Run(144, 20), 1.5f) && NewLineSpeed() == 1.5f, "Speed=150 gives 1.5 times");

    puts("Until the dragon attacks");
    g_wanted = 4.0f;
    g_untilDragon = true;
    all = true;
    for (int stage : { 0, 12 }) all &= All(Run(144, stage), 1.0f);
    for (int stage : { 15, 25, 37, 39, 40, 41, 42, 50, 54, 60, 65, 67, 70 }) all &= All(Run(144, stage), 4.0f);
    Check(all, "fast from the ride to the calling of the names");
    all = true;
    for (int stage : { 75, 79 }) all &= All(Run(144, stage), 1.0f) && NewLineSpeed() == 1.0f;
    Check(all, "normal while you make your character");
    all = true;
    for (int stage : { 80, 81, 82, 84, 85, 90, 95 }) all &= All(Run(144, stage), 4.0f);
    Check(all && NewLineSpeed() == 4.0f, "fast again on the way to the block");
    Check(fps::g_atLeast == 0 && *g_steps == 3 && *g_stepsComplex == 1, "up to 400% the frame rate limit and physics are left alone");
    all = true;
    for (int stage : { 100, 120, 130, 140, 145, 150, 160, 200, 255, 900, 1000 }) all &= All(Run(144, stage), 1.0f) && NewLineSpeed() == 1.0f;
    Check(all, "normal from the dragon's attack on");

    puts("Ten times as fast");
    g_wanted = 10.0f;
    // The game's own physics timing. Time it can't handle in this frame is carried over, so what is left must not grow.
    const auto left = [&](bool complex) {
        float& carried = At<float>(g_base, 0x3336518);
        carried = 0;
        const auto physics = Real<void(float, bool, bool)>(0x104AB70);
        fps::g_origSetPhysicsTime = reinterpret_cast<fps::SetPhysicsTime_t>(physics);
        for (int i = 0; i < 100; ++i) fps::HookSetPhysicsTime(1.0f / 12, complex, false);
        printf("        ticks of 12 FPS%s: %.2f s behind after 100 of them\n", complex ? ", complex" : "", carried);
        return carried;
    };
    Check(left(false) > 1.0f && left(true) > 1.0f, "the game's own number of physics steps would fall behind");
    s = Run(300, 37);
    Check(s.game > 9.0f && s.longest < 0.0405f, "300 FPS: ticks are hardly longer than at 30 FPS");
    s = Run(200, 37);
    Check(Near(s.game, 10.0f, 0.1f) && s.longest < 0.051f, "200 FPS: ten times");
    s = Run(125, 37);
    Check(Near(s.game, 10.0f, 0.1f) && s.longest < 0.0835f && Near(NewLineSpeed(), 10.0f, 0.1f), "125 FPS too, with voices");
    s = Run(60, 37);
    Check(Near(s.game, 5.0f, 0.1f) && s.longest < 0.0835f, "60 FPS: five times");
    Check(*g_steps == 5 && *g_stepsComplex == 3 && left(false) < 0.02f && left(true) < 0.04f, "physics keeps up with the extra steps");
    Check(fps::g_atLeast == 300, "the frame rate may go up to 300");
    LARGE_INTEGER hz, from, to;
    QueryPerformanceFrequency(&hz);
    fps::g_qpcFreq = hz.QuadPart;
    const auto measure = [&] {
        fps::LimitFrameRate();
        QueryPerformanceCounter(&from);
        for (int i = 0; i < 60; ++i) fps::LimitFrameRate();
        QueryPerformanceCounter(&to);
        const float rate = 60.0f * hz.QuadPart / (to.QuadPart - from.QuadPart);
        printf("        limited to %.0f FPS\n", rate);
        return rate;
    };
    Check(Near(measure(), 300, 12), "and the limiter follows");
    Check(All(Run(144, 75), 1.0f) && *g_steps == 3 && *g_stepsComplex == 1 && fps::g_atLeast == 0 && Near(measure(), 120, 5),
        "making your character puts speed, physics and the frame rate limit back");
    Check(Near(Run(144, 80).game, 10.0f, 0.15f) && *g_steps == 5, "fast again after it");
    Check(All(Run(144, 100), 1.0f) && *g_steps == 3 && *g_stepsComplex == 1 && fps::g_atLeast == 0, "the dragon's attack puts everything back");

    Check(FindGame(g_base, places) != nullptr, "refuses to change the clock a second time");
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
