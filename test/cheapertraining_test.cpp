// Trains with the real SkyrimSE.exe's own training menu code, and compares the price it shows with the gold it takes.
// Only the character, the trainer and the menu's pictures are replaced.
// The addresses are for game version 1.7.104.0; the DLL itself does not use them.
#include "image.h"
#include "../src/cheapertraining.h"

static uint8_t g_menu[0x100], g_player_[0x1000], g_trainer[0x10];
static float g_skill;
static int g_gold, g_taken, g_trained, g_refused, g_limit;
static double g_shown;

struct Value { void* iface; uint32_t type, pad; double number; };
static float SkillLevel(void*, uint32_t) { return g_skill; }
static void* Trainer(void*) { return g_trainer; }
static uint8_t TrainerLimit(void*) { return static_cast<uint8_t>(g_limit); }
static int Gold(void*) { return g_gold; }
static void Pay(void*, void*, int gold) { g_taken += gold; g_gold -= gold; }
static void Improve(void*, uint32_t, uint32_t levels) { g_trained += levels; g_skill += levels; }
static bool SetText(void*, void*, const char*, Value* v, bool) { if (v->type == 3) g_shown = v->number; return true; }
static void Refuse(const char*, const char*, bool) { ++g_refused; }
static void* Nothing() { return nullptr; }

static double Shown(int skill) {
    g_skill = static_cast<float>(skill);
    g_shown = -1;
    Real<void(void*)>(0x985C70)(g_menu);
    return g_shown;
}
static int Taken(int skill, int gold = 100000) {  // -1: refused
    g_skill = static_cast<float>(skill); g_gold = gold;
    g_taken = g_trained = g_refused = 0;
    At<uint32_t>(g_player_, 0x940) = 0;
    Real<void(void*)>(0x985A90)(g_menu);
    if (g_refused) return g_taken || g_trained ? -2 : -1;
    return g_trained == 1 && At<uint32_t>(g_player_, 0x940) == 1 ? g_taken : -3;
}
static bool Follows(int perLevel, int extra) {
    for (int skill = 1; skill < 100; ++skill)
        if (const int price = std::max(1, skill * perLevel + extra); Shown(skill) != price || Taken(skill) != price) {
            printf("        level %d: shown %.0f, taken %d, expected %d\n", skill, Shown(skill), Taken(skill), price);
            return false;
        }
    return true;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: cheapertraining_test <SkyrimSE.exe>"), 2;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    void* skills[] = { nullptr, reinterpret_cast<void*>(&SkillLevel), reinterpret_cast<void*>(&SkillLevel), reinterpret_cast<void*>(&SkillLevel) };
    At<void**>(g_player_, 0xB8) = skills;
    At<void*>(g_base, 0x3230778) = g_player_;
    At<float>(g_base, 0x20AA370) = 10.0f;  // Skyrim.esm raises this from the program's own 2
    At<void*>(g_menu, 0x38) = g_trainer;
    At<uint32_t>(g_menu, 0xC8) = 8;  // the text with the price; the menu's other texts are left out
    g_limit = 100;
    Stub(0x686640, &Trainer);
    Stub(0x3B2B10, &TrainerLimit);
    Stub(0x68BE50, &Gold);
    Stub(0x68A930, &Pay);
    Stub(0x749A20, &Improve);
    Stub(0xCF8350, &SetText);
    Stub(0x991A30, &Refuse);
    for (uint32_t rva : { 0x5E9AE0, 0x992170, 0x986760, 0x986520 }) Stub(rva, &Nothing);
    const std::vector<uint8_t> before(g_base + 0x1000, g_base + 0x1000 + 0x17C6000);

    puts("The original game");
    const int known[][2] = { { 15, 200 }, { 50, 550 }, { 51, 1580 }, { 75, 2300 }, { 76, 3850 }, { 80, 4050 }, { 89, 4500 } };
    bool same = true;
    for (auto& k : known) same &= Shown(k[0]) == k[1] && Taken(k[0]) == k[1];
    Check(same, "the prices everybody knows, such as 4050 gold at level 80");

    puts("With the change");
    uint8_t* const place = cheapertraining::FindGame(g_base);
    Check(place == g_base + 0x421C40, "found, at the expected address");
    if (!place) return 1;
    Check(cheapertraining::Install(place), "installed");
    size_t outside = 0;
    for (size_t i = 0; i < before.size(); ++i) outside += before[i] != g_base[0x1000 + i] && (i + 0x1000 < 0x421C40 || i + 0x1000 >= 0x421C4E);
    Check(!outside, "nothing else was changed");
    Check(Taken(15) == 150 && Taken(50) == 500 && Taken(80) == 800 && Taken(89) == 890, "150 gold at level 15, 500 at 50, 800 at 80, 890 at 89");
    Check(Follows(10, 0), "every level: the price shown is the gold taken");
    Check(Taken(80, 800) == 800 && g_gold == 0, "exactly enough gold is enough");
    Check(Taken(80, 799) == -1, "one gold too little: refused, nothing taken");
    g_limit = 50;
    Check(Taken(49) == 490 && Taken(50) == -1, "a trainer's own limit still counts");
    g_limit = 100;
    At<uint32_t>(g_player_, 0x940) = 5;
    g_taken = g_trained = g_refused = 0;
    g_skill = 20; g_gold = 100000;
    Real<void(void*)>(0x985A90)(g_menu);
    Check(g_refused == 1 && !g_taken && !g_trained, "still five times for each level of your character");

    puts("Other settings");
    cheapertraining::g_goldPerLevel = 5; cheapertraining::g_extraGold = 10;
    Check(Follows(5, 10), "half the price and 10 gold extra");
    cheapertraining::g_goldPerLevel = 100; cheapertraining::g_extraGold = 1000;
    Check(Follows(100, 1000), "the highest values");
    cheapertraining::g_goldPerLevel = 0; cheapertraining::g_extraGold = 0;
    Check(Follows(0, 0), "both 0: one gold");

    puts("Other games");
    Check(!cheapertraining::FindGame(g_base), "a second time: refused");
    memcpy(place, before.data() + 0x421C40 - 0x1000, 14);
    Check(cheapertraining::FindGame(g_base) == place, "restored code is accepted again");
    auto*& name = At<const char*>(g_base, 0x20AA378);
    name = "fSomethingElse";
    Check(!cheapertraining::FindGame(g_base), "other settings: refused");
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
