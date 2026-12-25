// Runs the parts of the real SkyrimSE.exe that give Speech experience for buying and selling, before and after the change.
// Real game code: both places in the trading function, the value of one item, and the value that the menu shows.
// Replaced: the item's price, its condition, its enchantment, and the function that takes the experience.
// The addresses are for game version 1.7.104.0.
#include "image.h"
#include "../src/speechstacks.h"
using namespace speechstacks;

static int g_price, g_enchantment;
static float g_experience;
static int g_skill, g_times;
static void* g_enchantTable[0x60];
static void** g_enchant = g_enchantTable;

static int Price(void*) { return g_price; }
static float Condition(void*) { return 1; }
static float WithCondition(float price, float condition) { return price * condition; }
static void* Enchantment(void*, void*) { return g_enchantment ? &g_enchant : nullptr; }
static float EnchantmentValue(void*, void*) { return static_cast<float>(g_enchantment); }
static int NotAWeapon(void*) { return 0; }
static void UseSkill(void*, int skill, float points, void*, int) { g_skill = skill; g_experience = points; ++g_times; }

// Enters the trading function where it gives the experience, and leaves it right after that.
static float Trade(uint32_t from, uint32_t to, int count) {
    static uint8_t* code = nullptr;
    if (!code) code = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    static int form;
    static void* entry[4] = { &form };
    std::vector<uint8_t> in = { 0x53, 0x56, 0x41, 0x54, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x48,  // push rbx, rsi, r12, r14 / sub rsp, 48h
        0x49, 0x89, 0xCC, 0x41, 0x89, 0xD6, 0x41, 0xFF, 0xE0 };                                // mov r12, rcx / mov r14d, edx / jmp r8
    const uint8_t out[] = { 0x48, 0x83, 0xC4, 0x48, 0x41, 0x5E, 0x41, 0x5C, 0x5E, 0x5B, 0xC3 };
    memcpy(code, in.data(), in.size());
    memcpy(code + 0x100, out, sizeof(out));
    uint8_t kept[12];
    memcpy(kept, g_base + to, 12);
    Stub(to, code + 0x100);
    g_times = 0;
    g_experience = -1;
    reinterpret_cast<void(*)(void*, int, void*)>(code)(entry, count, g_base + from);
    memcpy(g_base + to, kept, 12);
    return g_times == 1 && g_skill == 17 ? g_experience : -1;  // 17 is Speech
}
static float Buy(int count) { return Trade(0x9015A4, 0x9015D1, count); }
static float Sell(int count) { return Trade(0x901691, 0x9016BE, count); }

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: speechstacks_test <SkyrimSE.exe>"), 2;
    Places places;
    const char* missing = FindGame(g_base, places);
    Check(!missing, missing ? missing : "everything found");
    if (missing) return 1;
    Check(places.calls[0] == g_base + 0x9015B1 && places.calls[1] == g_base + 0x90169E &&
        reinterpret_cast<uint8_t*>(g_value) == g_base + 0x2289C0, "at the expected addresses");
    Stub(0x1F3560, &Price);
    Stub(0x2287C0, &Condition);
    Stub(0x1648C0, &Condition);
    Stub(0x4214F0, &WithCondition);
    Stub(0x1E1FD0, &Enchantment);
    Stub(0x151780, &EnchantmentValue);
    g_enchantTable[0x2A8 / 8] = reinterpret_cast<void*>(&NotAWeapon);
    static void* playerTable[0x100];
    static void* player[4] = { playerTable };
    playerTable[0x7B8 / 8] = reinterpret_cast<void*>(&UseSkill);
    At<void*>(g_base, 0x3230778) = player;

    puts("The original game");
    g_price = 10;
    Check(Buy(1) == 10 && Sell(1) == 10, "one iron dagger: 10");
    Check(Sell(100) == 10 && Buy(100) == 10, "a hundred iron daggers: 10 as well");
    g_price = 50, g_enchantment = 450;
    Check(Sell(1) == 50, "a robe worth 500 with its enchantment: 50");

    puts("With the change");
    const std::vector<uint8_t> before(g_base + 0x9014E0, g_base + 0x901830);
    Check(Install(places), "installed");
    size_t changed = 0;
    for (size_t i = 0; i < before.size(); ++i) {
        const uint32_t at = static_cast<uint32_t>(0x9014E0 + i);
        changed += before[i] != g_base[at] && !(at >= 0x9015B2 && at < 0x9015B6) && !(at >= 0x90169F && at < 0x9016A3);
    }
    Check(!changed, "nothing else changed in the trading function");
    g_price = 10, g_enchantment = 0;
    Check(Buy(1) == 10 && Sell(1) == 10, "one iron dagger: 10, as before");
    Check(Sell(100) == 1000 && Buy(100) == 1000, "a hundred iron daggers: 1000");
    g_price = 50, g_enchantment = 450;
    Check(Sell(1) == 500 && Buy(1) == 500, "the robe: 500");
    Check(Sell(3) == 1500, "three of them: 1500");
    g_price = g_enchantment = 0;
    Check(Sell(5) == 0, "worthless things: nothing");
    g_price = 100000;
    Check(Sell(100000) == 1e10f, "huge numbers do not overflow");
    Check(FindGame(g_base, places) != nullptr, "a second time: refused");
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
