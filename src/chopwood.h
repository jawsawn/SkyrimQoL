// Firewood by swinging a woodcutter's axe at a chopping block, next to the normal way of sitting down to chop.
//
// When a swing hits something that is not a character, the game reports what was hit, by whom and with what, so that
// scripts can react to it. Ore veins have such a script, chopping blocks do not. This looks at each of these reports
// before the game passes it on. Arrows and spells are reported from other places and do not count.
// The firewood is added with the function behind the scripts' AddItem, which also shows the usual message.
#pragma once
#include "horse.h"
#include "records.h"
#include <random>

namespace chopwood {

constexpr Logger Log{ "ChopWood" };

struct Hit { void* target; void* attacker; uint32_t weapon, projectile; uint8_t flags; };
struct Id { const char* file; uint32_t id; };
constexpr Id kAxe{ "Skyrim.esm", 0x2F2F4 }, kFirewood{ "Skyrim.esm", 0x6F993 };
constexpr Id kBlocks[] = { { "Skyrim.esm", 0x7022E }, { "Skyrim.esm", 0xA91BF }, { "Dragonborn.esm", 0x3828B } };  // plain, snow, ash

int g_chance = 33;  // percent, for each swing
int g_amount = 1;   // when it succeeds
volatile LONG g_swings = 0;  // that hit a block, but have not been counted yet
void(__fastcall* g_report)(void* receivers, Hit* hit) = nullptr;
void(__fastcall* g_addItem)(void* to, void* item, uint32_t count, bool silent, uint32_t stack, void* scripts) = nullptr;

bool Is(void* record, const Id& id) { return record && record == records::Find(id.file, id.id); }

bool IsBlock(void* object) {
    void* base = object ? At<void*>(object, horse::kBase) : nullptr;
    for (const Id& block : kBlocks) if (Is(base, block)) return true;
    return false;
}

void __fastcall HookReport(void* receivers, Hit* hit) {
    if (hit->attacker && hit->attacker == *horse::g_player && IsBlock(hit->target)) {
        if (Is(records::g_findRecord(hit->weapon), kAxe)) InterlockedIncrement(&g_swings);
        else if (static bool told = false; !told) {
            told = true;
            Log("Hit a chopping block with %08X, which is not the woodcutter's axe", hit->weapon);
        }
    }
    g_report(receivers, hit);
}

void __fastcall OnUpdate(void* player) {  // on the main thread, where scripts give items too
    const LONG swings = InterlockedExchange(&g_swings, 0);
    if (!swings) return;
    static std::mt19937 random(static_cast<uint32_t>(GetTickCount64()));
    int hits = 0;
    for (LONG i = 0; i < swings; ++i) hits += std::uniform_int_distribution<int>(1, 100)(random) <= g_chance;
    if (!hits) return;
    void* firewood = records::Find(kFirewood.file, kFirewood.id);
    if (!firewood) return;
    g_addItem(player, firewood, static_cast<uint32_t>(hits * g_amount), false, 0, nullptr);
    if (static bool told = false; !told) {
        told = true;
        Log("Chopped the first firewood with a swing");
    }
}

const char* FindGame(uint8_t* base, CallHook& report) {  // returns null, or what could not be recognised
    if (!horse::Find(base)) return "the player";
    if (!records::Install(base)) return "finding a record";
    // Fills in the last parts of the report, with no projectile, and sends it.
    uint8_t* site = FindCode(base, "48 89 7D 28 44 89 75 30 C7 45 34 00 00 00 00 80 65 38 F0 48 81 C1 ?? ?? 00 00 48 8D 55 20 E8 ?? ?? ?? ?? 90");
    if (!site || !InsideImage(base, Rip(site + 0x1F))) return "hitting an object";
    uint8_t* give = FindCode(base, "48 89 44 24 28 89 4C 24 20 44 0F B6 4F 1C 44 8B 47 18 49 8B D6 48 8B CB E8");
    if (!give) return "adding an item";
    uint8_t* add = Rip(give + 0x19);
    if (!InsideImage(base, add) || !Pattern("44 88 4C 24 20 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 E9 48 81 EC A0 00 00 00 "
        "48 C7 45 0F FE FF FF FF 48 89 9C 24 E0 00 00 00 45 8B F0 48 8B F2 4C 8B F9").Matches(add)) return "adding an item";
    report = { site + 0x1E, reinterpret_cast<void*>(&HookReport) };
    g_report = reinterpret_cast<decltype(g_report)>(Rip(site + 0x1F));
    g_addItem = reinterpret_cast<decltype(g_addItem)>(add);
    return nullptr;
}

bool Install(uint8_t* base, CallHook& report) { return report.Prepare() && player::OnUpdate(base, &OnUpdate) && report.Apply(); }

void Start(uint8_t* base) {
    g_chance = std::clamp(SettingInt(L"ChopWood", L"Chance", 33), 1, 100);
    g_amount = std::clamp(SettingInt(L"ChopWood", L"Amount", 1), 1, 100);
    CallHook report;
    if (const char* missing = FindGame(base, report))
        Log("DISABLED: this game version is not recognised, or another mod changed the same code (%s)", missing);
    else if (!Install(base, report)) Log("DISABLED: could not change the game code");
    else Log("ACTIVE: hitting a chopping block with a woodcutter's axe has a %d%% chance to give %d firewood", g_chance, g_amount);
}

}  // namespace chopwood
