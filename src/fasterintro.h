// The start of a new game goes up to ten times as fast, until the dragon attacks.
//
// The opening only works if the horses, the talking and the quest's scripts stay together, so nothing is skipped and
// no single part is sped up. Almost everything in the game follows one clock that moves on once per frame. During
// the opening every tick of that clock is made longer, which to the game looks the same as a lower frame rate: at 144
// FPS and double speed it sees the ticks of 72 FPS.
// Up to four times as fast, a tick never gets longer than at 30 FPS, which the game's physics can do by itself. Above
// that it may get as long as at 12 FPS, physics is allowed the extra steps this takes, and the frame rate limit goes up
// to keep ticks short.
// Two things have clocks of their own and get the same speed: spoken lines, and the opening titles.
// The game creates its sounds with a limit of double speed. That limit is only raised for a higher speed.
// Making your character is at normal speed, and so is everything from the dragon's attack on.
#pragma once
#include "fps.h"
#include "horse.h"
#include "records.h"

namespace fasterintro {

constexpr Logger Log{ "FasterIntro" };

// The game's clock.
constexpr size_t kFrame = 0x18, kRealFrame = 0x1C, kMilliseconds = 0x20, kSmoothing = 0x38;
// The opening quest, and its stages when people start talking and when the carts stop. The game never lowers a stage.
// 40 (arriving in Helgen) may come before the second cart stops; then the first cart ends the ride.
constexpr uint32_t kQuest = 0x3372B, kVoices = 0x876BD;
constexpr size_t kStage = 0x228;
constexpr int kStart = 15, kSecondCartStops = 39, kFirstCartStops = 41;
// Making your character opens at the first of these and is saved at the second. Then the walk to the block, and the attack.
constexpr int kCharacter = 75, kCharacterDone = 80, kDragon = 100;
constexpr int kDefault = 200, kFastest = 1000;  // percent
constexpr float kCarefulLimit = 4.0f;           // up to here ticks stay as short as at 30 FPS
constexpr float kVoiceLimit = 2.0f;             // the game's own

float g_wanted = 2.0f;
float g_speed = 1.0f;  // right now
bool g_untilDragon = true;  // or only the cart ride
void(__fastcall* g_tick)(void* clock, uint32_t milliseconds) = nullptr;
void(__fastcall* g_titles)(void* menu, float seconds, uint32_t now) = nullptr;
void **g_questTable = nullptr, **g_soundGroupTable = nullptr;
bool g_over = false;  // the carts have stopped
int g_stage = 0;
uint32_t *g_steps = nullptr, *g_stepsComplex = nullptr;  // the most physics steps in one frame: 3, and 1 of double length

float LongestTick() { return g_wanted > kCarefulLimit ? 1.0f / 12.0f : 1.0f / 30.0f; }

void* FindRecord(uint32_t id, void** table) {  // null if it is not there, or something else than expected
    void* record = records::Find("Skyrim.esm", id);
    return record && At<void**>(record, 0) == table ? record : nullptr;
}

bool FastPart() {
    static void* quest = nullptr;
    void* player = *horse::g_player;
    if (!player || !At<void*>(player, player::kCell)) return false;  // no world yet
    if (!quest && !(quest = FindRecord(kQuest, g_questTable))) return false;
    const int stage = g_stage = At<uint16_t>(quest, kStage);
    if (g_untilDragon) return stage >= kStart && stage < kDragon && !(stage >= kCharacter && stage < kCharacterDone);
    if (stage < kStart) g_over = false;  // a new game
    else if (stage == kSecondCartStops || stage >= kFirstCartStops) g_over = true;
    return stage >= kStart && !g_over;
}

// The game reads this at the start of each spoken line.
void SetVoiceSpeed(float speed) {
    static void* voices = nullptr;
    if (!voices && !(voices = FindRecord(kVoices, g_soundGroupTable))) return;
    void* control = &At<uint8_t>(voices, 0x30);
    At<void(__fastcall**)(void*, float)>(control, 0)[5](control, speed);
}

void SetSpeed(float speed) {
    if (speed == g_speed) return;
    g_speed = speed;
    SetVoiceSpeed(speed);
}

void HelpPhysics(bool on) {  // only for speeds the game can't keep up with by itself
    static bool helping = false;
    static uint32_t steps, stepsComplex;
    if (on == helping || g_wanted <= kCarefulLimit) return;
    helping = on;
    if (on) {
        steps = *g_steps;
        stepsComplex = *g_stepsComplex;
        *g_steps = std::max(steps, 5u);  // of 1/60 s each: one tick of 12 FPS
        *g_stepsComplex = std::max(stepsComplex, 3u);
        fps::g_atLeast = static_cast<int>(g_wanted * 30);  // with this many frames, ticks are no longer than at 30 FPS
    } else {
        *g_steps = steps;
        *g_stepsComplex = stepsComplex;
        fps::g_atLeast = 0;
    }
}

struct FastTime { float seconds, moved, nextLine; } g_time;  // real time, and how far the game moved on in it

void Report(bool fast) {
    static bool before = false, character = false;
    const float percent = g_time.seconds > 0 ? g_time.moved / g_time.seconds * 100 : 100;
    if (fast != before) {
        before = fast;
        if (!fast) {
            character = g_untilDragon && g_stage >= kCharacter && g_stage < kCharacterDone;
            return Log("%s after %.0f seconds at %.0f%% speed (step %d)",
                character ? "Normal speed to make your character" : "Back to normal speed", g_time.seconds, percent, g_stage);
        }
        Log(character ? "Fast again (step %d)" : "The opening goes fast from here (step %d)", g_stage);
        g_time = { 0, 0, 10 };
    } else if (fast && g_time.seconds >= g_time.nextLine) {
        Log("%.0f seconds, at %.0f%% speed (step %d)", g_time.seconds, percent, g_stage);
        g_time.nextLine += 30;
    }
}

void __fastcall HookTick(void* clock, uint32_t milliseconds) {
    g_tick(clock, milliseconds);
    // With the game's frame smoothing switched off, the clock is set anew every frame and can't be moved ahead.
    const bool fast = At<uint8_t>(clock, kSmoothing) >= 3 && FastPart();
    const float real = At<float>(clock, kRealFrame);
    Report(fast);
    HelpPhysics(fast);
    if (!fast) return SetSpeed(1.0f);
    if (!(real > 0.0f)) return;  // paused
    SetSpeed(std::clamp(LongestTick() / real, 1.0f, g_wanted));
    g_time.seconds += real;
    g_time.moved += real * g_speed;
    if (g_speed == 1.0f) return;
    At<float>(clock, kFrame) *= g_speed;
    At<float>(clock, kRealFrame) *= g_speed;
    // The game counts whole milliseconds, so keep the rest for the next tick.
    static float rest = 0.0f;
    const float extra = real * (g_speed - 1.0f) * 1000.0f + rest;
    At<uint32_t>(clock, kMilliseconds) += static_cast<uint32_t>(extra);
    rest = extra - static_cast<uint32_t>(extra);
}

void __fastcall HookTitles(void* menu, float seconds, uint32_t now) { g_titles(menu, seconds * g_speed, now); }

struct Places { CallHook tick; void** titles; uint8_t* voiceLimit; };

const char* FindGame(uint8_t* base, Places& places) {  // returns null, or what could not be recognised
    if (!horse::Find(base)) return "the player";
    if (!records::Install(base)) return "finding a record";
    uint8_t* site = FindCode(base, "E8 ?? ?? ?? ?? 48 2B 05 ?? ?? ?? ?? 48 8D 0D ?? ?? ?? ?? F3 0F 10 05 ?? ?? ?? ?? 0F 57 C9 0F 5A C0 "
        "F2 48 0F 2A C8 F2 0F 5E C8 F2 48 0F 2C D1 E8 ?? ?? ?? ?? F3 0F 10 05");
    if (!site) return "the clock";
    uint8_t* call = site + 0x2F;
    uint8_t* tick = Rip(call + 1);
    // The parts of the clock used above, in the order the game writes them.
    if (!InsideImage(base, tick) || !Pattern("48 83 EC 28 44 8B DA 4C 8B C1").Matches(tick) ||
        !Pattern("45 0F B6 48 38 41 83 F9 03 0F 82").Matches(tick + 0x6B) ||
        !Pattern("F3 48 0F 2C C5 41 01 40 20").Matches(tick + 0x255) ||
        !Pattern("F3 41 0F 10 40 18 0F 28 3C 24 F3 41 0F 11 40 1C F3 0F 59 05 ?? ?? ?? ?? F3 41 0F 11 40 18").Matches(tick + 0x28A))
        return "what the clock counts";
    if (!FindCode(base, "0F B7 81 28 02 00 00 C3")) return "the stage of a quest";
    g_questTable = FindFunctionTable(base, ".?AVTESQuest@@");
    g_soundGroupTable = FindFunctionTable(base, ".?AVBGSSoundCategory@@");
    if (!g_questTable || !g_soundGroupTable) return "quests and sound groups";
    void** titles = FindFunctionTable(base, ".?AVTitleSequenceMenu@@");
    if (!titles) return "the opening titles";
    // Where a sound is created: load the limit, pass it on, create.
    uint8_t* limit = FindCode(base, "F3 0F 10 05 ?? ?? ?? ?? F3 0F 11 44 24 20 4D 8B C4 48 8D 54 24 40 FF 50 40 85 C0 0F 88");
    if (!limit || !InsideImage(base, Rip(limit + 4)) || At<float>(Rip(limit + 4), 0) != kVoiceLimit) return "the speed limit of voices";
    const auto steps = [&](const char* name) { return reinterpret_cast<uint32_t*>(fps::FindSetting(base, name)); };
    g_steps = steps("uMaxNumPhysicsStepsPerUpdate:HAVOK");
    g_stepsComplex = steps("uMaxNumPhysicsStepsPerUpdateComplex:HAVOK");
    if (!g_steps || !g_stepsComplex) return "the physics steps";
    places = { { call, reinterpret_cast<void*>(&HookTick) }, titles + 5, limit + 4 };
    g_tick = reinterpret_cast<decltype(g_tick)>(tick);
    g_titles = reinterpret_cast<decltype(g_titles)>(*places.titles);
    return nullptr;
}

bool RaiseVoiceLimit(uint8_t* address) {  // makes the instruction load our number; the game uses its own in many places
    float* limit = reinterpret_cast<float*>(AllocNear(address, sizeof(float)));
    if (!limit) return false;
    *limit = g_wanted;
    const int32_t rel = static_cast<int32_t>(reinterpret_cast<uint8_t*>(limit) - (address + 4));
    DWORD old;
    if (!VirtualProtect(address, 4, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(address, &rel, 4);
    VirtualProtect(address, 4, old, &old);
    FlushInstructionCache(GetCurrentProcess(), address, 4);
    return true;
}

bool Install(Places& p) {
    return p.tick.Prepare() && (g_wanted <= kVoiceLimit || RaiseVoiceLimit(p.voiceLimit)) && p.tick.Apply() &&
        SwapSlot(p.titles, reinterpret_cast<void*>(&HookTitles));
}

void Start(uint8_t* base) {
    const int asked = SettingInt(L"FasterIntro", L"Speed", kDefault);
    const int percent = std::clamp(asked, 100, kFastest);
    if (percent != asked) Log("Speed=%d is outside 100 to %d, using %d", asked, kFastest, percent);
    g_wanted = percent / 100.0f;
    g_untilDragon = SettingInt(L"FasterIntro", L"UntilDragon", 1) != 0;
    Places places;
    if (const char* missing = FindGame(base, places))
        Log("DISABLED: this game version is not recognised, or another mod changed the same code (%s)", missing);
    else if (!Install(places)) Log("DISABLED: could not change the game code");
    else Log("ACTIVE: a new game runs at up to %d%% speed until %s", percent, g_untilDragon ? "the dragon attacks" : "the carts stop");
}

}  // namespace fasterintro
