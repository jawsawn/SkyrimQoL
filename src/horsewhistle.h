// One key brings your horse: the last one you rode, as remembered by the game.
//
// The game only remembers a horse that is yours or has no owner, so a stolen horse is never called.
// The horse is moved with the game's own "move to" function, the one quest scripts use.
#pragma once
#include <cmath>
#include "player.h"

namespace horsewhistle {

constexpr Logger Log{ "HorseWhistle" };

struct Vec3 { float x, y, z; };

struct Game {
    void*(__fastcall* lastHorse)();
    void*(__fastcall* getWorld)(void* actor);
    void(__fastcall* moveTo)(void* actor, const uint32_t* targetHandle, void* cell, void* world, const Vec3* position, const Vec3* angle);
    bool(__fastcall* isOnMount)(void* actor);
    void(__fastcall* notify)(const char* text, const char* sound, bool skipIfQueued);
    bool(__fastcall* isInMenu)();
    bool(__fastcall* canMove)();  // false in scenes that take the controls away
    bool(__fastcall* landHeight)(void* world, const Vec3* position, float* height);
    void** world;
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

// Moves the horse. Returns the message to show, or null for none.
const char* CallHorse(void* actor) {
    if (g_game.isOnMount(actor)) return nullptr;
    void* horse = g_game.lastHorse();
    constexpr uint32_t kDeleted = 0x20, kDisabled = 0x800;
    if (!horse || (At<uint32_t>(horse, player::kFormFlags) & (kDeleted | kDisabled))) return "You have no horse to call.";
    if (IsDead(horse)) return "Your horse is dead.";
    if (IsInCombat(actor)) return "You can't call your horse in combat.";
    void* cell = At<void*>(actor, player::kCell);
    if (!cell || (At<uint32_t>(cell, player::kCellFlags) & 1) || player::IsSwimming(actor)) return "Your horse can't reach you here.";

    const Vec3 spot = FindSpot(actor), angle{ 0, 0, At<float>(actor, player::kAngleZ) };
    const uint32_t noHandle = 0;  // only used when the player is the one being moved
    g_game.moveTo(horse, &noHandle, cell, g_game.getWorld(actor), &spot, &angle);
    return "Your horse is here.";
}

bool GameInFront() {
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    return process == GetCurrentProcessId();
}

void __fastcall OnUpdate(void* actor) {
    static bool wasDown = false;
    static ULONGLONG last = 0;
    const bool down = (GetAsyncKeyState(g_key) & 0x8000) != 0, pressed = down && !wasDown;
    wasDown = down;
    if (!pressed || !GameInFront() || g_game.isInMenu() || !g_game.canMove() || GetTickCount64() - last < 1000) return;
    last = GetTickCount64();
    if (const char* text = CallHorse(actor)) {
        g_game.notify(text, nullptr, true);
        Log("Key pressed: %s", text);
    }
}

// Fills g_game. Returns null, or what could not be recognised.
const char* FindGame(uint8_t* base) {
    Game g{};
    uint8_t* last = FindCode(base, "48 83 EC 38 48 C7 44 24 28 FE FF FF FF 48 8B 0D ?? ?? ?? ?? 48 8B 01 48 8D 54 24 58 FF 90 A0 08 00 00 "
        "48 C7 44 24 20 00 00 00 00 48 8D 54 24 20 48 8B C8 E8 ?? ?? ?? ?? 90");
    if (!last) return "the last horse you rode";
    uint8_t* move = FindCode(base, "48 8B 77 60 48 8B CF E8 ?? ?? ?? ?? 4C 8B C8 48 8D 45 D8 48 89 44 24 28 48 8D 45 E8 48 89 44 24 20 "
        "4C 8B C6 49 8B D7 48 8B CB E8 ?? ?? ?? ??");
    if (!move) return "moving a character";
    uint8_t* mount = FindCode(base, "40 57 48 83 EC 30 48 C7 44 24 20 FE FF FF FF 48 89 5C 24 48 8B 81 04 02 00 00 D1 E8 A8 01 75 46 "
        "48 8D 79 70 48 8D 5F 18 48 89 5C 24 40 48 8B CB E8 ?? ?? ?? ?? 90 BA A9 00 00 00 48 8B CF E8 ?? ?? ?? ?? 0F B6 F8 "
        "48 85 DB 74 09 48 8B CB E8 ?? ?? ?? ?? 90 40 84 FF 74 0D B0 01");  // a twin that ends in 75 0D gives the opposite answer
    if (!mount) return "the riding check";
    uint8_t* notify = FindCode(base, "40 53 48 83 EC 20 49 8B C9 49 8B D9 E8 ?? ?? ?? ?? 85 C0 74 12 48 8B 0B 41 B0 01 33 D2 48 83 C4 20 5B "
        "E9 ?? ?? ?? ?? 48 83 C4 20 5B C3");
    if (!notify) return "on-screen messages";
    uint8_t* menu = FindCode(base, "80 3D ?? ?? ?? ?? 00 75 0C 80 3D ?? ?? ?? ?? 00 75 03 32 C0 C3 B0 01 C3");
    uint8_t* controls = FindCode(base, "48 8B 05 ?? ?? ?? ?? 8B 88 20 01 00 00 81 E1 01 04 00 00 81 F9 01 04 00 00 0F 94 C0 C3");
    if (!menu || !controls) return "the menu check";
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

    g.lastHorse = reinterpret_cast<decltype(g.lastHorse)>(last);
    g.getWorld = reinterpret_cast<decltype(g.getWorld)>(Rip(move + 0x8));
    g.moveTo = reinterpret_cast<decltype(g.moveTo)>(Rip(move + 0x2B));
    g.isOnMount = reinterpret_cast<decltype(g.isOnMount)>(mount);
    g.notify = reinterpret_cast<decltype(g.notify)>(Rip(notify + 0x23));
    g.isInMenu = reinterpret_cast<decltype(g.isInMenu)>(menu);
    g.canMove = reinterpret_cast<decltype(g.canMove)>(controls);
    g.landHeight = reinterpret_cast<decltype(g.landHeight)>(land - 0xBA);
    g.world = reinterpret_cast<void**>(Rip(caller + 0x7));
    g_game = g;
    return nullptr;
}

void ReadSettings() {
    wchar_t path[MAX_PATH], key[16] = L"";
    if (SiblingPath(L"SkyrimQoL.ini", path)) GetPrivateProfileStringW(L"HorseWhistle", L"Key", L"H", key, 16, path);
    const wchar_t c = towupper(key[0]);
    if (key[1] == 0 && ((c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9'))) g_key = c;
    else Log("Key must be one letter or digit, using H");
}

void Start(uint8_t* base) {
    ReadSettings();
    const char* missing = FindGame(base);
    if (!missing && !player::OnUpdate(base, &OnUpdate)) missing = "the player's update";
    if (missing) Log("DISABLED: this game version is not recognised, or another mod changed the same code (%s)", missing);
    else Log("ACTIVE: press %c outdoors to bring the last horse you rode", static_cast<char>(g_key));
}

}  // namespace horsewhistle
