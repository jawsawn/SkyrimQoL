// One key brings your horse: the last one you rode, as remembered by the game.
//
// A stolen horse is never called, see horse.h.
// The horse is moved with the game's own "move to" function, the one quest scripts use. With RunToYou=1 it runs to you
// instead, with the function behind the scripts' PathToReference: the game finds a way around whatever is in between.
// It gallops, which is the game's own business too: characters have a switch for "sprint along your way", and the game
// decides where the way is long and straight enough. A horse that is far away starts out of sight behind you.
#pragma once
#include <cmath>
#include "horse.h"
#include "hotkey.h"

namespace horsewhistle {

constexpr Logger Log{ "HorseWhistle" };

struct Vec3 { float x, y, z; };

struct Game {
    void*(__fastcall* getWorld)(void* actor);
    void(__fastcall* moveTo)(void* actor, const uint32_t* targetHandle, void* cell, void* world, const Vec3* position, const Vec3* angle);
    bool(__fastcall* isOnMount)(void* actor);
    void(__fastcall* notify)(const char* text, const char* sound, bool skipIfQueued);
    bool(__fastcall* isInMenu)();
    bool(__fastcall* canMove)();  // false in scenes that take the controls away
    bool(__fastcall* landHeight)(void* world, const Vec3* position, float* height);
    void** world;
    int(__fastcall* pathTo)(void* actor, void* target, float speed);  // 0 walks, 1 runs; null if it was not found
    void(__fastcall* setSprinting)(void* controller, bool on);        // null if it was not found
    void** controllerTable;                                           // of what moves a character
} g_game;

int g_key = 'H';
constexpr float kDistance = 250;  // about the length of two horses

// Checked in the game's own condition functions, see FindGame.
bool IsInCombat(void* actor) { return At<bool(__fastcall**)(void*)>(actor, 0)[0x718 / 8](actor); }
bool IsDead(void* actor) { return At<bool(__fastcall**)(void*, bool)>(actor, 0)[0x4C8 / 8](actor, true); }

// Behind the player if the ground there is about level, otherwise left, right or in front.
Vec3 FindSpot(void* actor) {
    const Vec3 at = At<Vec3>(actor, player::kPosition);
    const float angle = At<float>(actor, player::kAngleZ);
    float ground;
    const bool onGround = g_game.landHeight(*g_game.world, &at, &ground) && std::fabs(at.z - ground) < 40;
    if (onGround) {
        constexpr float kHalfPi = 1.5707963f;
        for (float turn : { 2 * kHalfPi, -kHalfPi, kHalfPi, 0.0f }) {
            Vec3 spot{ at.x + kDistance * std::sin(angle + turn), at.y + kDistance * std::cos(angle + turn), at.z };
            if (!g_game.landHeight(*g_game.world, &spot, &ground) || std::fabs(at.z - ground) > 120) continue;
            spot.z = ground + 10;
            return spot;
        }
    }
    // On a bridge or a rock, or no level ground around: close behind, at the player's height.
    return { at.x - 130 * std::sin(angle), at.y - 130 * std::cos(angle), at.z + 10 };
}

bool IsOutside(void* actor) {
    void* cell = At<void*>(actor, player::kCell);
    return cell && !(At<uint32_t>(cell, player::kCellFlags) & 1);
}

bool IsGone(void* horse) {
    constexpr uint32_t kDeleted = 0x20, kDisabled = 0x800;
    return !horse || (At<uint32_t>(horse, player::kFormFlags) & (kDeleted | kDisabled)) != 0;
}

// ---------------------------------------------------------------- running to you

bool g_runToYou = false;

struct Run {
    void* horse = nullptr;            // null when none is on its way
    Vec3 player{}, target{}, seen{};  // where you were in the last frame, and when the way was planned; where the horse was
    int time = 0, tick = 0;           // milliseconds of play
    int sincePlaced = 0;
    int still = 0, stalls = 0;        // ticks without moving, and how often that became too many
    bool planned = false, retried = false;
    float fastest = 0;                // for the log
} g_run;

constexpr int kTick = 500, kTicksUntilStalled = 3, kMostStalls = 2, kLoadingTime = 5000, kLongestRun = 60000;
constexpr float kNear = 350, kNearEnough = 700;                    // the second one is for when it gets no closer
constexpr float kTooFar = 3000, kStart = 1500, kStartAgain = 800;  // a gallop is 600 a second
constexpr const char *kComing = "Your horse is on its way.", *kHere = "Your horse is here.";

float Distance(const Vec3& a, const Vec3& b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }

bool IsLoaded(void* actor) {  // visible, and with everything it needs to walk
    void* process = At<void*>(actor, 0xF8);
    return process && At<uint8_t>(process, 0x137) == 0 && At<void*(__fastcall**)(void*)>(actor, 0)[0x380 / 8](actor);
}

void Gallop(void* horse, bool on) {
    void* controller = At<void*>(horse, 0x150);
    if (g_game.setSprinting && controller && At<void**>(controller, 0) == g_game.controllerTable) g_game.setSprinting(controller, on);
}

void PutHorse(void* actor, void* horse, const Vec3& to, float direction) {
    const Vec3 angle{ 0, 0, direction };
    const uint32_t noHandle = 0;  // only used when the player is the one being moved
    g_game.moveTo(horse, &noHandle, At<void*>(actor, player::kCell), g_game.getWorld(actor), &to, &angle);
}

const char* Appear(void* actor, void* horse) {  // right behind you
    PutHorse(actor, horse, FindSpot(actor), At<float>(actor, player::kAngleZ));
    return kHere;
}

// Puts the horse somewhere behind you, out of sight, from where it runs. False if there is no suitable ground.
bool StartBehind(void* actor, void* horse, float farthest) {
    const Vec3 at = At<Vec3>(actor, player::kPosition);
    const float behind = At<float>(actor, player::kAngleZ) + 3.1415927f;
    for (float part : { 1.0f, 0.8f, 0.6f })
        for (float turn : { 0.0f, 0.5f, -0.5f, 1.0f, -1.0f }) {
            const float distance = farthest * part;
            Vec3 spot{ at.x + distance * std::sin(behind + turn), at.y + distance * std::cos(behind + turn), at.z };
            float ground;
            if (!g_game.landHeight(*g_game.world, &spot, &ground) || std::fabs(at.z - ground) > distance / 4) continue;
            spot.z = ground + 10;
            PutHorse(actor, horse, spot, std::atan2(at.x - spot.x, at.y - spot.y));  // looking at you
            g_run.sincePlaced = g_run.still = g_run.stalls = 0;
            g_run.planned = false;
            return true;
        }
    return false;
}

void Plan(void* actor) {  // to a place beside you, on the horse's side
    const Vec3 at = At<Vec3>(actor, player::kPosition), from = At<Vec3>(g_run.horse, player::kPosition);
    const float length = std::max(std::hypot(from.x - at.x, from.y - at.y), 1.0f);
    Vec3 goal{ at.x + (from.x - at.x) / length * 180, at.y + (from.y - at.y) / length * 180, at.z };
    float ground;
    if (g_game.landHeight(*g_game.world, &goal, &ground) && std::fabs(at.z - ground) < 120) goal.z = ground;
    alignas(16) uint8_t place[0x100] = {};  // the game's function only reads the position and the cell of its target
    At<Vec3>(place, player::kPosition) = goal;
    At<void*>(place, player::kCell) = At<void*>(actor, player::kCell);
    g_game.pathTo(g_run.horse, place, 1.0f);
    if (!g_run.planned) g_run.tick = 0;
    g_run.target = at;
    g_run.planned = true;
}

const char* Arrive() {
    Log("It took %.1f s, at up to %.0f a second (gallop: 600, run: 450)", g_run.time / 1000.0, g_run.fastest);
    Gallop(g_run.horse, false);
    g_run = {};
    return kHere;
}

// It gets no closer: once more from nearby, then right behind you.
const char* TryCloser(void* actor) {
    const bool swimming = player::IsSwimming(actor);
    if (!swimming && !g_run.retried && StartBehind(actor, g_run.horse, kStartAgain)) {
        Log("No way from where it was, trying from closer");
        g_run.retried = true;
        g_run.time = 0;
        return nullptr;
    }
    void* horse = g_run.horse;
    Gallop(horse, false);
    g_run = {};
    if (swimming) return "Your horse can't reach you here.";
    Log("No way from there either");
    return Appear(actor, horse);
}

// Watches a horse on its way. `ms` is how long the last frame took. Returns the message to show, or null for none.
const char* Follow(void* actor, int ms) {
    if (!g_run.horse) return nullptr;
    const Vec3 at = At<Vec3>(actor, player::kPosition);
    const bool same = horse::Last() == g_run.horse && !IsGone(g_run.horse);  // if not, it may no longer be in memory
    if (!same || IsDead(g_run.horse) || g_game.isOnMount(actor) || !IsOutside(actor) || Distance(at, g_run.player) > 5000) {  // you traveled or loaded a save
        if (same) Gallop(g_run.horse, false);
        g_run = {};
        return nullptr;
    }
    g_run.player = at;
    g_run.time += ms;
    g_run.sincePlaced += ms;
    if (!IsLoaded(g_run.horse)) return g_run.sincePlaced > kLoadingTime ? TryCloser(actor) : nullptr;
    if (g_run.planned) Gallop(g_run.horse, true);  // every time, because the horse's own plans can switch it off
    if ((g_run.tick += ms) < kTick && g_run.planned) return nullptr;

    const Vec3 now = At<Vec3>(g_run.horse, player::kPosition);
    const float distance = Distance(at, now);
    bool stalled = false;
    if (g_run.planned) {
        const float moved = Distance(now, g_run.seen);
        g_run.fastest = std::max(g_run.fastest, moved * 1000 / g_run.tick);
        g_run.still = moved < 30 ? g_run.still + 1 : 0;
        stalled = g_run.still >= kTicksUntilStalled;
    }
    g_run.tick = 0;
    g_run.seen = now;
    if (distance < (stalled ? kNearEnough : kNear)) return Arrive();
    if (stalled) {
        g_run.still = 0;
        ++g_run.stalls;
    }
    if (g_run.stalls >= kMostStalls || g_run.time > kLongestRun) return TryCloser(actor);
    if (distance > kTooFar && g_run.sincePlaced > 3000 && !player::IsSwimming(actor) && StartBehind(actor, g_run.horse, kStart)) return nullptr;
    if (!g_run.planned || stalled || Distance(at, g_run.target) > 400) Plan(actor);
    return nullptr;
}

const char* StartRunning(void* actor, void* horse) {
    if (g_run.horse == horse) return kComing;
    const Vec3 at = At<Vec3>(actor, player::kPosition);
    const float distance = Distance(at, At<Vec3>(horse, player::kPosition));
    const bool loaded = IsLoaded(horse);
    if (loaded && distance < kNear) return kHere;
    g_run = {};
    if ((!loaded || distance > kTooFar) && !StartBehind(actor, horse, kStart)) return nullptr;
    g_run.horse = horse;
    g_run.player = at;
    return kComing;
}

// ---------------------------------------------------------------- the key

// Moves the horse. Returns the message to show, or null for none.
const char* CallHorse(void* actor) {
    if (g_game.isOnMount(actor)) return nullptr;
    void* horse = horse::Last();
    if (IsGone(horse)) return "You have no horse to call.";
    if (IsDead(horse)) return "Your horse is dead.";
    if (IsInCombat(actor)) return "You can't call your horse in combat.";
    if (!IsOutside(actor) || player::IsSwimming(actor)) return "Your horse can't reach you here.";

    if (g_runToYou && g_game.pathTo)
        if (const char* text = StartRunning(actor, horse)) return text;
    return Appear(actor, horse);
}

void __fastcall OnUpdate(void* actor) {
    static bool wasDown = false;
    static ULONGLONG last = 0, frame = 0;
    const ULONGLONG now = GetTickCount64();
    const int ms = static_cast<int>(std::min<ULONGLONG>(now - frame, 100));  // not counting time in menus
    frame = now;
    if (const char* text = Follow(actor, ms)) {
        g_game.notify(text, nullptr, true);
        Log("Running horse: %s", text);
    }
    const bool down = (GetAsyncKeyState(g_key) & 0x8000) != 0, pressed = down && !wasDown;
    wasDown = down;
    if (!pressed || !hotkey::GameInFront() || g_game.isInMenu() || !g_game.canMove() || GetTickCount64() - last < 1000) return;
    last = GetTickCount64();
    if (const char* text = CallHorse(actor)) {
        g_game.notify(text, nullptr, true);
        Log("Called the horse: %s", text);
    }
}

// The function behind the scripts' PathToReference, or null.
decltype(Game::pathTo) FindPathTo(uint8_t* base) {
    uint8_t* script = FindCode(base, "F3 0F 10 94 24 80 00 00 00 49 8B D1 E8 ?? ?? ?? ?? 83 F8 FF 74 1C 44 8B CF 4C 8B C3 8B D0 48 8B 0D ?? ?? ?? ?? "
        "E8 ?? ?? ?? ?? 84 C0");
    if (!script) return nullptr;
    uint8_t* path = Rip(script + 0xD);
    // All it reads of its target: the cell, the world (through the cell) and the position.
    if (!InsideImage(base, path) || !Pattern("48 8B C4 56 57 41 56 48 81 EC 80 00 00 00 48 C7 40 A8 FE FF FF FF 48 89 58 08 48 89 68 18 0F 29 70 D8 "
            "0F 29 78 C8 0F 28 FA 48 8B F2 48 8B E9").Matches(path) ||
        !Pattern("48 8B 5E 60 48 8B CE E8 ?? ?? ?? ?? 4C 8D 46 54 48 C7 44 24 30 00 00 00 00").Matches(path + 0xA3)) return nullptr;
    uint8_t* world = Rip(path + 0xAB);
    if (!InsideImage(base, world) || !Pattern("48 83 EC 28 48 8B 41 60 48 85 C0 75 0E").Matches(world)) return nullptr;
    // These confirm where a character says that it is loaded.
    if (!FindCode(base, "40 53 48 83 EC 20 41 8B D8 4C 8B C2 48 8B D1 48 8B 89 F8 00 00 00 48 85 C9 74 2B 80 B9 37 01 00 00 00 75 22 E8 ?? ?? ?? ??") ||
        !FindCode(base, "48 8B 03 48 8B CB FF 90 80 03 00 00 48 85 C0 74 6A 48 8B 4B 40 80 79 1A 1D 75 16")) return nullptr;
    return reinterpret_cast<decltype(Game::pathTo)>(path);
}

bool FindSprinting(uint8_t* base, Game& g) {
    constexpr size_t kSetSprinting = 0x50 / 8;
    // The game's console command SetPathSprinting shows where the controller is kept and which function to call.
    uint8_t* command = FindCode(base, "48 8B CB E8 ?? ?? ?? ?? 48 83 38 00 74 21 48 8B CB E8 ?? ?? ?? ?? 83 7C 24 60 00 0F 95 C2 48 8B 08 48 8B 01 FF 50 50 "
        "B0 01 48 83 C4 40 5B C3");
    uint8_t* set = FindCode(base, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 48 8B 19 0F B6 F2 48 8B F9 E8 ?? ?? ?? ?? 48 8B D0 48 8B CF FF 53 18 "
        "48 85 C0 74 0E 4C 8B 00 40 0F B6 D6 48 8B C8 41 FF 50 08");
    void** table = FindFunctionTable(base, ".?AVMovementControllerNPC@@");
    if (!command || !set || !table || !InsideImage(base, Rip(command + 4)) || !Pattern("48 8D 81 50 01 00 00 C3").Matches(Rip(command + 4)) ||
        table[kSetSprinting] != set) return false;
    g.setSprinting = reinterpret_cast<decltype(g.setSprinting)>(set);
    g.controllerTable = table;
    return true;
}

// Fills g_game. Returns null, or what could not be recognised.
const char* FindGame(uint8_t* base) {
    Game g{};
    if (!horse::Find(base)) return "the last horse you rode";
    uint8_t* move = FindCode(base, "48 8B 77 60 48 8B CF E8 ?? ?? ?? ?? 4C 8B C8 48 8D 45 D8 48 89 44 24 28 48 8D 45 E8 48 89 44 24 20 "
        "4C 8B C6 49 8B D7 48 8B CB E8 ?? ?? ?? ??");
    if (!move) return "moving a character";
    uint8_t* mount = FindCode(base, "40 57 48 83 EC 30 48 C7 44 24 20 FE FF FF FF 48 89 5C 24 48 8B 81 04 02 00 00 D1 E8 A8 01 75 46 "
        "48 8D 79 70 48 8D 5F 18 48 89 5C 24 40 48 8B CB E8 ?? ?? ?? ?? 90 BA A9 00 00 00 48 8B CF E8 ?? ?? ?? ?? 0F B6 F8 "
        "48 85 DB 74 09 48 8B CB E8 ?? ?? ?? ?? 90 40 84 FF 74 0D B0 01");  // a twin that ends in 75 0D gives the opposite answer
    if (!mount) return "the riding check";
    if (const char* missing = hotkey::FindGame(base)) return missing;
    uint8_t* land = FindCode(base, "C7 06 00 00 00 C5 E8 ?? ?? ?? ?? 48 8B D8 48 85 C0 74 50 0F B6 40 44 3C 03 72 48 3C 05 76 04 3C 07 77 40 "
        "F6 43 40 01 75 3A 48 8B 8B 28 01 00 00 48 85 C9 74 2E E8 ?? ?? ?? ?? 84 C0 75 25 48 8B CB E8 ?? ?? ?? ?? 48 8B C8 4C 8B C6 "
        "48 8B D7 48 8B 5C 24 30 48 8B 74 24 38 48 83 C4 20 5F E9 ?? ?? ?? ??");
    uint8_t* caller = FindCode(base, "48 8D 53 48 48 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B 83 88 00 00 00 F3 0F 10 53 4C F3 0F 10 43 48");
    if (!land || !caller || Rip(caller + 0xC) != land - 0xBA ||
        !Pattern("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 F3 0F 10 22").Matches(land - 0xBA)) return "the ground height";
    // The game's "is in combat" and "is dead" conditions confirm the two function table offsets used above.
    if (!FindCode(base, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 33 FF 49 8B D9 49 89 39 48 8B F2 48 85 C9 74 3B 80 79 1A 3E 48 0F 44 F9 "
            "48 85 FF 74 2E 48 8B 07 48 8B CF FF 90 18 07 00 00 84 C0 74 1E 48 85 F6 74 0C 48 8B CF E8 ?? ?? ?? ??") ||
        !FindCode(base, "40 53 48 83 EC 20 48 8B C1 49 8B D9 33 C9 49 89 09 48 85 C0 74 29 80 78 1A 3E 48 0F 44 C8 48 85 C9 74 1C 48 8B 01 "
            "B2 01 FF 90 C8 04 00 00 84 C0 74 0D 48 B8 00 00 00 00 00 00 F0 3F 48 89 03 8B 0D")) return "the combat check";

    g.getWorld = reinterpret_cast<decltype(g.getWorld)>(Rip(move + 0x8));
    g.moveTo = reinterpret_cast<decltype(g.moveTo)>(Rip(move + 0x2B));
    g.isOnMount = reinterpret_cast<decltype(g.isOnMount)>(mount);
    g.notify = hotkey::g_notify;
    g.isInMenu = hotkey::g_isInMenu;
    g.canMove = hotkey::g_canMove;
    g.landHeight = reinterpret_cast<decltype(g.landHeight)>(land - 0xBA);
    g.world = reinterpret_cast<void**>(Rip(caller + 0x7));
    g.pathTo = FindPathTo(base);
    if (g.pathTo) FindSprinting(base, g);
    g_game = g;
    return nullptr;
}

void Start(uint8_t* base) {
    g_key = hotkey::Read(L"HorseWhistle", L'H', Log);
    g_runToYou = SettingInt(L"HorseWhistle", L"RunToYou", 0) != 0;
    const char* missing = FindGame(base);
    if (!missing && !player::OnUpdate(base, &OnUpdate)) missing = "the player's update";
    if (missing) Log("DISABLED: this game version is not recognised, or another mod changed the same code (%s)", missing);
    else Log("ACTIVE: press %c outdoors to bring the last horse you rode%s", static_cast<char>(g_key),
        !g_runToYou ? "" : g_game.setSprinting ? ", it gallops to you" : g_game.pathTo ? ", it runs to you (galloping was not found)" : " (RunToYou does not work in this game version, it appears behind you)");
}

}  // namespace horsewhistle
