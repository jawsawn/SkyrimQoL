// Lets the real SkyrimSE.exe save a list of used powers, before and after the change. Real game code: writing the list.
// Only putting the numbers into the save file is replaced. The addresses are for game version 1.7.104.0.
#include "image.h"
#include "../src/powercooldowns.h"
using namespace powercooldowns;

struct Used { void* power; float hours; Used* next; };
static std::vector<void*> g_powers;
static std::vector<float> g_hours;
static int g_count;
static void WriteForm(void*, void* form, int) { g_powers.push_back(form); }
static void WriteBytes(void*, void* data, uint32_t, uint32_t) {
    if (g_count < 0) g_count = At<int>(data, 0); else g_hours.push_back(At<float>(data, 0));
}
static void Save(void* character) {
    g_powers.clear(); g_hours.clear(); g_count = -1;
    static uint8_t file[0x100];
    Real<void(void*, void*)>(0x6D5380)(character, file);
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: powercooldowns_test <SkyrimSE.exe>"), 2;
    uint8_t* loop = FindGame(g_base);
    Check(loop == g_base + 0x6D5400, "found at the expected address");
    if (!loop) return 1;
    Stub(0x639B00, &WriteForm);
    Stub(0x639F00, &WriteBytes);
    int a, b, c;
    Used third{ &c, 3.5f, nullptr }, second{ &b, 12, &third }, first{ &a, 24, &second };
    static uint8_t character[0x400];
    At<Used*>(character, 0x188) = &first;
    puts("The original game");
    Save(character);
    Check(g_count == 3 && g_powers == std::vector<void*>{ &a, &a, &a }, "three used powers: the last one is saved three times");
    puts("With the change");
    const std::vector<uint8_t> before(loop - 0x100, loop + 0x100);
    Check(Install(loop), "installed");
    int bytes = 0;
    for (size_t i = 0; i < before.size(); ++i) bytes += before[i] != loop[i - 0x100];
    Check(bytes == 2, "two bytes changed");
    Save(character);
    Check(g_count == 3 && g_powers == std::vector<void*>{ &a, &b, &c }, "all three are saved");
    Check(g_hours == std::vector<float>{ 24, 12, 3.5f }, "each with its own time");
    At<Used*>(character, 0x188) = &third;
    Save(character);
    Check(g_count == 1 && g_powers == std::vector<void*>{ &c } && g_hours == std::vector<float>{ 3.5f }, "one power: as before");
    At<Used*>(character, 0x188) = nullptr;
    Save(character);
    Check(g_count == 0 && g_powers.empty() && g_hours.empty(), "none: as before");
    Check(!FindGame(g_base), "a second time: refused");
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
