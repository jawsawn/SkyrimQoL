// Asks the real SkyrimSE.exe whether the drain's big damage counts, for different targets, with and without Serana.
// Real game code: looking up records, going through a list of conditions, asking one condition, and "is this a follower?".
// Only "is Serana following?" is replaced, because it needs the game's running scripts.
// The addresses are for game version 1.7.104.0; the DLL itself does not use them.
#include "gamedata.h"
#include "../src/drainfix.h"
using namespace drainfix;

static double g_following;
static int g_asked;
static uint8_t g_quest[0x300], g_damage[0x200], g_heal[0x200];

static bool QuestVariable(void*, void* quest, const char** name, double* result) {
    ++g_asked;
    *result = quest == g_quest && name && !_stricmp(*name, "::IsFollowing_var") ? g_following : 0;
    return true;
}

struct Spell { uint8_t* record; uint8_t* big; Condition* condition; float damage; };
static Spell Make(uint32_t id, float heal, float damage, const char* variable = "::IsFollowing_var") {
    auto* spell = static_cast<uint8_t*>(calloc(1, 0x100));
    At<void*>(spell, 0) = g_base + 0x17E5A08;
    At<uint8_t>(spell, 0x1A) = kSpellType;
    auto** effects = static_cast<uint8_t**>(calloc(4, 8));
    for (int i = 0; i < 4; ++i) {
        effects[i] = static_cast<uint8_t*>(calloc(1, 0x30));
        At<float>(effects[i], 0) = i == 3 ? damage : heal;
        At<void*>(effects[i], 0x10) = i == 3 ? g_damage : g_heal;
    }
    auto* c = static_cast<Condition*>(calloc(1, sizeof(Condition)));
    c->function = kQuestVariable;
    c->params[0] = g_quest;
    c->params[1] = new const char*(variable);
    At<Condition*>(effects[3], 0x20) = c;
    At<void*>(spell, 0x58) = effects;
    At<uint32_t>(spell, 0x68) = 4;
    if (id) Add(kFile, id, spell);
    return { spell, effects[3], c, damage };
}
static uint8_t* Person(bool follower) {
    auto* who = static_cast<uint8_t*>(calloc(1, 0x400));
    At<uint8_t>(who, 0x1A) = 0x3E;
    At<uint32_t>(who, 0x28) = 1000;
    At<uint32_t>(who, 0xE8) = follower ? 1u << 26 : 0;
    return who;
}
static float Damage(const Spell& s, void* target, void* player) {
    return Real<bool(void*, void*, void*)>(0x4A6E20)(s.big + 0x20, target, player) ? s.damage : 0;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: drainfix_test <SkyrimSE.exe>"), 2;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    puts("Finding the game code");
    const char* missing = FindGame(g_base);
    Check(!missing, missing ? missing : "everything found");
    if (missing) return 1;
    Check(reinterpret_cast<uint8_t*>(g_spellTable) == g_base + 0x17E5A08, "at the expected address");
    const std::vector<uint8_t> before(g_base + 0x1000, g_base + 0x1000 + 0x17C6000);
    Stub(0x3320A0, &QuestVariable);
    StartData();
    OnUpdate(nullptr);
    Check(!g_off, "nothing happens before the game has loaded its data");
    *records::g_records = g_data;
    for (const char* name : { "Skyrim.esm", "Update.esm", "Dawnguard.esm" }) File(name);
    Add(kFile, kBigDamage, g_damage);
    Add(kFile, kSeranaQuest, g_quest);
    const float big[] = { 50, 70, 90, 120, 150 };
    std::vector<Spell> spells;
    for (int i = 0; i < 5; ++i) spells.push_back(Make(kSpells[i], 15 + 2.5f * i, big[i]));
    uint8_t *player = Person(false), *enemy = Person(false), *serana = Person(true), *lydia = Person(true);
    const auto all = [&](void* target, bool full) {
        for (const Spell& s : spells) if (Damage(s, target, player) != (full ? s.damage : 0)) return false;
        return true;
    };

    puts("The original game");
    g_following = 0;
    Check(all(enemy, true) && g_asked == 5, "without Serana: enemies take the big damage");
    Check(all(lydia, true), "and so do other followers in the blast");
    g_following = 1;
    Check(all(enemy, false), "with Serana: enemies do not take it, at any of the five strengths");

    puts("With the change");
    g_wait = 0;
    OnUpdate(nullptr);
    Check(!g_off, "all five spells corrected");
    g_asked = 0;
    Check(all(enemy, true), "with Serana: enemies take the big damage");
    Check(all(serana, false) && all(lydia, false), "Serana and other followers in the blast do not");
    g_following = 0;
    Check(all(enemy, true) && all(lydia, false), "without Serana: enemies do, followers do not");
    Check(!g_asked, "the quest is no longer asked");
    bool rest = true;
    for (const Spell& s : spells) for (int i = 0; i < 3; ++i) {
        void** effects = At<void**>(s.record, 0x58);
        rest &= !At<void*>(effects[i], 0x20) && At<void*>(effects[i], 0x10) == g_heal && At<float>(s.big, 0) == s.damage;
    }
    Check(rest, "strengths and the other effects are as before");
    uint8_t stub[12];
    memcpy(stub, g_base + 0x3320A0, 12);
    memcpy(g_base + 0x3320A0, before.data() + 0x3320A0 - 0x1000, 12);
    size_t code = 0;
    for (size_t i = 0; i < before.size(); ++i) code += before[i] != g_base[0x1000 + i] && !(i + 0x1000 >= 0xCE3250 && i + 0x1000 < 0xCE3520);
    Check(!code, "none of the game's code was changed");
    memcpy(g_base + 0x3320A0, stub, 12);

    puts("Later");
    for (int i = 0; i < 200; ++i) OnUpdate(nullptr);
    Check(!g_off && all(enemy, true), "looking again changes nothing");
    spells[2].condition->function = kQuestVariable;  // as after the game has read its data files again
    spells[2].condition->params[0] = g_quest;
    spells[2].condition->params[1] = new const char*("::isfollowing_var");
    g_following = 1;
    Check(!all(enemy, true), "the original condition is back");
    for (int i = 0; i < 61; ++i) OnUpdate(nullptr);
    Check(all(enemy, true), "corrected again about half a second later");

    puts("Changed by other mods");
    Spell s = Make(0, 15, 50);
    At<void*>(s.big, 0x20) = nullptr;
    Check(Fix(s.record, g_damage, g_quest) == Result::Already, "no condition: nothing to do");
    s = Make(0, 15, 50, "::Something_var");
    Check(Fix(s.record, g_damage, g_quest) == Result::Different && s.condition->function == kQuestVariable, "another variable: left alone");
    s = Make(0, 15, 50);
    s.condition->next = s.condition;
    Check(Fix(s.record, g_damage, g_quest) == Result::Different, "more than one condition: left alone");
    s = Make(0, 15, 50);
    s.condition->flags = 0x20;
    Check(Fix(s.record, g_damage, g_quest) == Result::Different, "another comparison: left alone");
    s = Make(0, 15, 50);
    At<void*>(s.big, 0x10) = g_heal;
    Check(Fix(s.record, g_damage, g_quest) == Result::Different, "without the big damage: left alone");
    Check(Fix(nullptr, g_damage, g_quest) == Result::Missing && Fix(s.record, nullptr, g_quest) == Result::Missing, "no such record: nothing happens");
    At<void*>(s.record, 0) = nullptr;
    Check(Fix(s.record, g_damage, g_quest) == Result::Different, "not a spell: left alone");
    auto*& name = At<const char*>(g_base, 0x2087820);
    name = "GetSomethingElse";
    Check(FindGame(g_base) != nullptr, "a game with other condition functions: refused");
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
