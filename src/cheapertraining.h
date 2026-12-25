// Makes trainers cheaper, with one price rule for every skill level.
//
// The game multiplies the skill's level by 10, by 30 above level 50 and by 50 above 75, and adds 50. One function works
// this out, both for the price that the training menu shows and for the gold that is taken. It is replaced here.
#pragma once
#include "find.h"

namespace cheapertraining {

constexpr Logger Log{ "CheaperTraining" };

int g_goldPerLevel = 10, g_extraGold = 0;

float __fastcall HookPrice(uint32_t skill) {  // never free: the game is not made for taking no gold
    return std::max(1.0f, static_cast<float>(skill) * g_goldPerLevel + g_extraGold);
}

// Returns the function that works out the price, or null.
uint8_t* FindGame(uint8_t* base) {
    uint8_t* price = FindCode(base,
        "3B 0D ?? ?? ?? ?? B8 01 00 00 00 77 08 8B 05 ?? ?? ?? ?? EB 1D "                 // up to journeyman
        "3B 0D ?? ?? ?? ?? 77 08 8B 05 ?? ?? ?? ?? EB 0D "                                // up to expert
        "3B 0D ?? ?? ?? ?? 0F 46 05 ?? ?? ?? ?? 0F 57 C0 0F 57 C9 F3 48 0F 2A C0 8B C1 F3 48 0F 2A C8 "
        "F3 0F 59 05 ?? ?? ?? ?? F3 0F 59 C1 F3 0F 58 05 ?? ?? ?? ?? C3");
    if (!price) return nullptr;
    // The settings it reads have their names next to them.
    const struct { size_t at; const char* name; } settings[] = {
        { 0x02, "iTrainingJourneymanSkill" }, { 0x48, "fTrainingMultCost" }, { 0x54, "fTrainingBaseCost" } };
    for (const auto& s : settings) {
        uint8_t* const setting = Rip(price + s.at);
        if (!InsideImage(base, setting) || !InsideImage(base, setting + 15)) return nullptr;
        const auto* name = At<const uint8_t*>(setting, 8);
        if (!InsideImage(base, name) || strcmp(reinterpret_cast<const char*>(name), s.name) != 0) return nullptr;
    }
    return price;
}

bool Install(uint8_t* price) {
    uint8_t jump[14] = { 0xFF, 0x25, 0, 0, 0, 0 };  // jmp [rip+0], followed by the address
    float(__fastcall* const hook)(uint32_t) = &HookPrice;
    memcpy(jump + 6, &hook, 8);
    return WriteCode(price, jump, sizeof(jump));
}

void Start(uint8_t* base) {
    g_goldPerLevel = std::clamp(SettingInt(L"CheaperTraining", L"GoldPerLevel", 10), 0, 100);
    g_extraGold = std::clamp(SettingInt(L"CheaperTraining", L"ExtraGold", 0), 0, 1000);
    uint8_t* price = FindGame(base);
    if (price && Install(price)) Log("ACTIVE: training costs %d gold for each level of the skill, plus %d", g_goldPerLevel, g_extraGold);
    else Log("DISABLED: this game version is not recognised, or another mod changed the same code");
}

}  // namespace cheapertraining
