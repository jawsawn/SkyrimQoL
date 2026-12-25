// Keeps the Vampire Lord's drain at full strength while Serana is with you.
//
// The spell has two parts that take health: a small one that heals you and a big one, up to 150, that only does damage.
// The big one has a condition, "Serana is not following", probably so that the blast does not hurt her. But that is asked
// about the world, not about who is hit, so with her along nobody takes that damage.
//
// Here the condition becomes "whoever is hit is not one of your followers", which the game itself uses for the Bloodskal
// Blade. It is changed in the game's five records of the spell, in memory. No code is changed and nothing gets into saves.
#pragma once
#include "player.h"
#include "records.h"

namespace drainfix {

constexpr Logger Log{ "VampireDrainFix" };

constexpr char kFile[] = "Dawnguard.esm";
constexpr uint32_t kSpells[] = { 0x019324, 0x019326, 0x019AD5, 0x019AD6, 0x019AD7 };  // up to level 10, 20, 30, 40 and above
constexpr uint32_t kBigDamage = 0x019325, kSeranaQuest = 0x002B6E;
constexpr char kFollowing[] = "::IsFollowing_var";
constexpr uint8_t kSpellType = 0x16;
constexpr uint16_t kQuestVariable = 0x275, kTeammate = 0x1C5;  // GetVMQuestVariable and GetPlayerTeammate
constexpr int kEvery = 60;  // updates of the player between two looks

struct Condition {
    Condition* next;
    float value;
    uint32_t pad;
    uint32_t reference, data;
    uint16_t function;
    void* params[2];
    uint8_t flags, about;  // flags: how to compare, "or"; about: 0 whoever is hit
};
static_assert(offsetof(Condition, function) == 0x18 && offsetof(Condition, params) == 0x20 && offsetof(Condition, flags) == 0x30);

void** g_spellTable = nullptr;
int g_wait = 0;
bool g_off = false;

enum class Result { Changed, Already, Missing, Different };

Result Fix(void* spell, const void* damage, const void* quest) {
    if (!spell || !damage || !quest) return Result::Missing;
    if (At<void**>(spell, 0) != g_spellTable || At<uint8_t>(spell, 0x1A) != kSpellType) return Result::Different;
    void** effects = At<void**>(spell, 0x58);
    const uint32_t count = At<uint32_t>(spell, 0x68);
    if (!effects || count > 32) return Result::Different;
    for (uint32_t i = 0; i < count; ++i) {
        if (!effects[i] || At<void*>(effects[i], 0x10) != damage) continue;
        auto* c = At<Condition*>(effects[i], 0x20);
        if (!c) return Result::Already;  // another mod took the condition away
        if (c->next || c->flags || c->about || c->value != 0) return Result::Different;
        if (c->function == kTeammate) return Result::Already;
        if (c->function != kQuestVariable || c->params[0] != quest || !c->params[1]) return Result::Different;
        const char* name = *static_cast<const char**>(c->params[1]);
        if (!name || _stricmp(name, kFollowing) != 0) return Result::Different;
        c->function = kTeammate;  // in this order, the condition is met at every moment in between
        c->params[0] = c->params[1] = nullptr;
        return Result::Changed;
    }
    return Result::Different;
}

void __fastcall OnUpdate(void*) {
    if (g_off || !*records::g_records || g_wait-- > 0) return;
    g_wait = kEvery;  // the game reads its data files again when creations are switched on or off
    const void* damage = records::Find(kFile, kBigDamage);
    const void* quest = records::Find(kFile, kSeranaQuest);
    int results[4] = {};
    for (const uint32_t id : kSpells) ++results[static_cast<int>(Fix(records::Find(kFile, id), damage, quest))];
    const int changed = results[static_cast<int>(Result::Changed)], different = results[static_cast<int>(Result::Different)];
    if (changed) Log("%d of the Vampire Lord's 5 drain spells corrected", changed);
    if (different) Log("%d drain spells are not as expected, probably because of another mod, and were left alone", different);
    g_off = different || results[static_cast<int>(Result::Missing)];
}

// Null on success, otherwise what was not found.
const char* FindGame(uint8_t* base) {
    if (!records::Install(base)) return "looking up records";
    g_spellTable = FindFunctionTable(base, ".?AVSpellItem@@");
    // Goes through the effects of a spell: how many, where they are, and what kind each one is.
    if (!g_spellTable || !FindCode(base, "44 8B 41 68 33 C0 44 8B D2 45 85 C0 74 28 4C 8B 49 58 49 8B 0C C1 48 85 C9 74 14 48 8B 49 10 8B 51 68 "
            "41 85 D2 74 08 C1 EA 18 F6 C2 01 74 0A FF C0 41 3B C0 72 DC 32 C0 C3")) return "the effects of a spell";
    // Asks the conditions of one effect, about the one who is hit.
    if (!FindCode(base, "48 8B 4F 50 48 8B 5F 48 48 8B 01 FF 50 10 48 8B D0 48 8D 4B 20 48 8B 9C 24 88 00 00 00 4C 8B C3 E8 ?? ?? ?? ?? "
            "84 C0 74 43")) return "the conditions of an effect";
    // Asks one condition: its function is a number in a table.
    uint8_t* params = FindCode(base, "4C 8D 6E 18 49 8B 75 08 49 8B 5D 10 8B C1 D1 E8 A8 01 0F 84");
    uint8_t* ask = FindCode(base, "41 0F B7 45 00 48 8D 0C 80 48 03 C9 48 8D 15 ?? ?? ?? ?? 48 8B 84 CA ?? ?? ?? ?? 48 85 C0 74 68 "
        "80 BC CA ?? ?? ?? ?? 00 74 05 48 85 FF 74 59 4C 8D 4D A7 4C 8B C3 48 8B D6 48 8B CF FF D0 84 C0 74 46 4C 8B 45 67 "
        "49 8B 50 08 48 85 D2 74 15 41 0F BE 48 30 8B C1 C1 E8 02 A8 01");
    if (!params || !ask || ask < params || ask - params > 0x600 || Rip(ask + 15) != base) return "conditions";
    uint8_t* const table = base + At<int32_t>(ask, 23) - 0x40;
    const auto is = [&](uint16_t function, const char* name) {
        uint8_t* entry = table + function * 0x50;
        if (!InsideImage(base, entry) || !InsideImage(base, entry + 0x4F)) return false;
        const auto* text = At<const uint8_t*>(entry, 0);
        return InsideImage(base, text) && strcmp(reinterpret_cast<const char*>(text), name) == 0;
    };
    if (!is(kQuestVariable, "GetVMQuestVariable") || !is(kTeammate, "GetPlayerTeammate")) return "the functions of conditions";
    return nullptr;
}

void Start(uint8_t* base) {
    if (const char* missing = FindGame(base)) return Log("DISABLED: not recognised in this game version, or changed by another mod: %s", missing);
    if (!player::OnUpdate(base, &OnUpdate)) return Log("DISABLED: the player's update was not recognised");
    Log("ACTIVE: the Vampire Lord's drain does its full damage with Serana along");
}

}  // namespace drainfix
