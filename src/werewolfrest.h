// Lets a werewolf get the bonuses for sleeping: Rested, Well Rested, and those of your spouse and children.
//
// The game's own scripts for this ask "does the player have beast blood?": PlayerSleepQuestScript twice, and
// Survival_NeedExhaustion, which does the same job in Survival Mode, once. A few bytes of them are changed on their way
// from the game's files into memory, so that they carry on as for everyone else. Nothing is changed on disk or in a save.
// A version of a script that differs from the original is left alone.
#pragma once
#include "find.h"

namespace werewolfrest {

constexpr Logger Log{ "WerewolfRest" };

constexpr size_t kGetSize = 1, kRead = 4, kPosition = 0x20;  // of the object that reads a script file

struct Change { uint32_t at; uint64_t before; uint8_t from, to; };  // `before`: a checksum of everything up to there
constexpr Change kSleep[] = {
    // hasBlood = CHScript.PlayerHasBeastBlood; yes = true; same = hasBlood == yes; if same: "Your beast blood..." and no bonus
    { 0x9F2, 0x64F3B56C90674C34, 0x01, 0x00 },  // yes = false
    { 0x9F6, 0xEE87442DF1DD0D29, 0x3D, 0x3C },  // the answer goes to hasBlood, which is not used again, so `same` stays false
    // if not (CHScript.PlayerHasBeastBlood == true): the bonus from your children
    { 0xD80, 0xF1F1D0B0521A7D13, 0x19, 0x01 },  // "if not, skip 25 steps": 1 step, the next one
};
constexpr Change kSurvival[] = {
    // hasBlood = CHScript.PlayerHasBeastBlood; if hasBlood: "Your beast blood..." and no bonus
    { 0x2BD0, 0x5EBDB267C4E27F44, 0xDB, 0xDD },  // looks at another variable, which has no value yet and so counts as false
};
struct File { uint32_t size; const Change *first, *end; const char *done, *other; };
constexpr File kFiles[] = {
    { 4125, std::begin(kSleep), std::end(kSleep), "The sleep script now treats werewolves like everyone else", "The sleep script is not the original one, so it was left alone" },
    { 14454, std::begin(kSurvival), std::end(kSurvival), "Survival Mode's sleep script now treats werewolves like everyone else", "Survival Mode's sleep script is not the original one, so it was left alone" },
};

struct Script {  // the file being read
    void* store = nullptr;
    uint64_t position = 0, sum = 0;
    const File* file = nullptr;
    const Change* next = nullptr;

    void Begin(void* s, const File& f) { *this = {}; store = s; sum = 0xCBF29CE484222325; file = &f; next = f.first; }
    // Looks at the next part of the file and makes the changes that fall into it.
    void Continue(uint8_t* bytes, size_t count) {
        for (size_t i = 0; i < count; ++i) {
            const uint8_t original = bytes[i];
            if (next != file->end && position == next->at) {
                if (sum != next->before || original != next->from) {
                    if (next == file->first) Log(file->other);
                    store = nullptr;
                    return;
                }
                bytes[i] = next->to;
                if (++next == file->end) Log(file->done);
            }
            sum = (sum ^ original) * 0x100000001B3;
            ++position;
        }
    }
};

uint32_t(__fastcall* g_read)(void* store, uint32_t count, uint8_t* to) = nullptr;  // 0 if all went well

uint32_t __fastcall HookRead(void* store, uint32_t count, uint8_t* to) {
    static thread_local Script script;
    const uint64_t from = At<uint64_t>(store, kPosition);
    const uint32_t error = g_read(store, count, to);
    if (from == 0 && count) {
        if (script.store == store) script.store = nullptr;
        const uint32_t size = reinterpret_cast<uint32_t(__fastcall*)(void*)>(At<void**>(store, 0)[kGetSize])(store);
        for (const File& file : kFiles) if (file.size == size) script.Begin(store, file);
    }
    if (script.store != store) return error;
    if (error || from != script.position) script.store = nullptr;
    else script.Continue(to, count);
    return error;
}

void** FindGame(uint8_t* base) {
    void** table = FindFunctionTable(base, ".?AVStore@SkyrimScript@@");
    if (!table) return nullptr;
    auto *size = static_cast<uint8_t*>(table[kGetSize]), *read = static_cast<uint8_t*>(table[kRead]);
    if (!InsideImage(base, size) || !InsideImage(base, read) ||
        !Pattern("40 53 48 83 EC 20 48 8B 01 48 8B D9 FF 50 48 84 C0 74 1A 48 8B 03 48 8B CB FF 50 50 84 C0 74 0D 48 8B 43 28 8B 40 08").Matches(size) ||
        !Pattern("48 89 5C 24 18 55 48 83 EC 20 49 8B E8 48 8B D9 85 D2 0F 84 ?? ?? ?? ?? 44 8B C2 48 8B CD 48 89 7C 24 38 8B FA 33 D2 E8 ?? ?? ?? ?? "
            "48 8B 03 48 8B CB FF 50 58 33 C9 84 C0 0F 95 C1 84 C0 0F 85 ?? ?? ?? ?? 48 89 74 24 30 33 F6 0F 1F 44 00 00 48 8B 4B 28 33 C0 48 89 44 24 48 "
            "F6 41 10 01 75 1B 48 8B 01 48 8D 14 2E 4C 8D 4C 24 48 4C 8B C7 FF 50 30 85 C0 48 8B 44 24 48 74 04 C6 43 39 00 48 01 43 20").Matches(read)) return nullptr;
    return table;
}

bool Install(void** table) {
    g_read = reinterpret_cast<decltype(g_read)>(table[kRead]);
    return SwapSlot(&table[kRead], reinterpret_cast<void*>(&HookRead));
}

void Start(uint8_t* base) {
    void** table = FindGame(base);
    if (table && Install(table)) Log("ACTIVE: werewolves get the bonuses for sleeping");
    else Log("DISABLED: this game version is not recognised, or another mod changed the same code");
}

}  // namespace werewolfrest
