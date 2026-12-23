// Runs the horse whistle on the real SkyrimSE.exe code with a fake player, horse and landscape.
// Real game code: finding the last horse, the riding, menu and control checks, the ground height and
// "move to". Only the parts below them that need a running game are replaced.
// The addresses are for game version 1.7.104.0; the DLL itself does not use them.
#include "image.h"
static bool g_keyDown, g_inFront = true;
static SHORT FakeKeyState(int key);
static HWND FakeFront() { return g_inFront ? GetConsoleWindow() : nullptr; }
static DWORD FakeThreadProcess(HWND w, DWORD* process) { *process = g_inFront ? GetCurrentProcessId() : 4; return w != nullptr; }
#define GetAsyncKeyState FakeKeyState
#define GetForegroundWindow FakeFront
#define GetWindowThreadProcessId FakeThreadProcess
#include "../src/horsewhistle.h"
using namespace horsewhistle;
#include <string>
static SHORT FakeKeyState(int key) { return key == g_key && g_keyDown ? static_cast<SHORT>(0x8000) : 0; }

static uint8_t g_playerData[0x1000], g_horseData[0x1000], g_cell[0x200], g_worldSpace[0x100], g_tes[0x200], g_controlMap[0x200];
static void *g_playerTable[0x200], *g_horseTable[0x200];
static bool g_dead, g_combat, g_mounted, g_loaded = true;
static uint32_t g_handle = 0x1234;
static float (*g_ground)(float x, float y);

struct Move { void* actor; Vec3 position; float angle; void* cell; void* world; };
static std::vector<Move> g_moves;
static std::string g_message;
static int g_updates;

static void LookupHandle(uint32_t* handle, void** out) { *out = *handle == 0x1234 ? g_horseData : nullptr; if (*out) ++At<int>(*out, 0x28); }
static bool Yes() { return true; }
static void* Null() { return nullptr; }
static void Nothing() {}
static bool HasInteraction(void*, int kind) { return kind == 0xA9 && g_mounted; }
static void Teleport(void* actor, const Vec3* position, float angle, float, void* cell, void* world, bool) { g_moves.push_back({ actor, *position, angle, cell, world }); }
static void EmptyHandle(void*, void** out) { *out = nullptr; }
static void* PassThrough(void*, void* p) { return p; }
static void* FindCell(void* tes, int, int) { return tes == g_tes && g_loaded ? g_cell : nullptr; }
static bool Height(void* land, const Vec3* at, float* out) { *out = g_ground(at->x, at->y); return land == g_worldSpace; }
static void* LandOf(void*) { return g_worldSpace; }
static bool No() { return false; }
static void Notify(const char* text, const char*, bool) { g_message = text; }
static bool InCombat(void*) { return g_combat; }
static bool Dead(void*, bool) { return g_dead; }
static void Update(void*, float) { ++g_updates; }

static void** g_table;
static void Frame() { reinterpret_cast<void(__fastcall*)(void*, float)>(g_table[0xAD])(g_playerData, 0.016f); }
static void Press() { g_keyDown = false; Frame(); g_keyDown = true; Frame(); }

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: horsewhistle_test <SkyrimSE.exe>"), 2;
    g_threadData[0] = 0;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    puts("Finding the game code");
    const char* missing = FindGame(g_base);
    if (missing) printf("        not found: %s\n", missing);
    Check(!missing && player::OnUpdate(g_base, &OnUpdate), "everything found, and called on every player update");
    if (missing) return 1;
    g_table = player::FunctionTable(g_base);
    Check(reinterpret_cast<uint8_t*>(g_game.moveTo) == g_base + 0xA5D370 && reinterpret_cast<uint8_t*>(g_game.landHeight) == g_base + 0x1A53D0 &&
        reinterpret_cast<uint8_t*>(g_game.notify) == g_base + 0x991A30 && reinterpret_cast<uint8_t*>(g_game.world) == g_base + 0x32303B8, "at the expected addresses");

    Stub(0x745200, &Update);
    Stub(0x2676C0, &LookupHandle);
    Stub(0x1573E0, &HasInteraction);
    Stub(0xCE3250, &Nothing);
    Stub(0xCE3510, &Nothing);
    Stub(0x677370, &Teleport);
    Stub(0x6D2A40, &Yes);
    Stub(0x164C80, &PassThrough);
    Stub(0x17ED00, &EmptyHandle);
    Stub(0x98DEA0, &Null);
    Stub(0x74AD20, &Nothing);
    Stub(0x1A3A00, &FindCell);
    Stub(0x30DD40, &No);
    Stub(0x2BCBF0, &LandOf);
    Stub(0x2B04B0, &Height);
    Stub(0x991A30, &Notify);

    const auto Reset = [&] {
        memset(g_playerData, 0, sizeof(g_playerData));
        memset(g_horseData, 0, sizeof(g_horseData));
        g_playerTable[0x8A0 / 8] = g_base + 0x76F6F0;  // the game's own "last ridden horse"
        g_playerTable[0x718 / 8] = reinterpret_cast<void*>(&InCombat);
        g_horseTable[0x4C8 / 8] = reinterpret_cast<void*>(&Dead);
        g_horseTable[0x330 / 8] = g_playerTable[0x330 / 8] = reinterpret_cast<void*>(&Nothing);
        At<void*>(g_playerData, 0) = g_playerTable;
        At<void*>(g_horseData, 0) = g_horseTable;
        At<uint8_t>(g_playerData, 0x1A) = At<uint8_t>(g_horseData, 0x1A) = 0x3E;
        At<int>(g_playerData, 0x28) = At<int>(g_horseData, 0x28) = 5;
        At<uint32_t>(g_playerData, 0x924) = g_handle;
        At<void*>(g_playerData, 0x60) = g_cell;
        At<Vec3>(g_playerData, 0x54) = { 1000, 2000, 300 };
        At<uint32_t>(g_cell, 0x40) = 0;
        At<uint8_t>(g_cell, 0x44) = 7;
        At<void*>(g_cell, 0x128) = g_worldSpace;
        At<void*>(g_base, 0x3230778) = At<void*>(g_base, 0x31DF300) = g_playerData;
        At<void*>(g_base, 0x32303B8) = g_tes;
        At<void*>(g_base, 0x31A5690) = g_controlMap;
        At<uint32_t>(g_controlMap, 0x120) = 0xFFFFFFFF;
        g_base[0x32303B3] = g_base[0x32303B2] = 0;
        g_dead = g_combat = g_mounted = false;
        g_loaded = g_inFront = true;
        g_ground = [](float, float) { return 300.0f; };
        g_moves.clear();
        g_message.clear();
    };
    const auto Call = [&] { const char* m = CallHorse(g_playerData); g_message = m ? m : ""; };
    const auto At3 = [](const Vec3& p, float x, float y, float z) { return std::fabs(p.x - x) < 1 && std::fabs(p.y - y) < 1 && std::fabs(p.z - z) < 1; };

    puts("Calling the horse");
    Reset(); Call();
    Check(g_moves.size() == 1 && g_moves[0].actor == g_horseData && g_message == "Your horse is here.", "the last horse you rode is moved");
    Check(At3(g_moves[0].position, 1000, 1750, 310), "facing north: it stands behind you, on the ground");
    Check(g_moves[0].cell == g_cell && g_moves[0].world == g_worldSpace, "in the world you are in");
    Check(At<int>(g_horseData, 0x28) == 5, "no reference to the horse is left behind");
    Reset(); At<float>(g_playerData, 0x50) = 1.5707963f; Call();
    Check(At3(g_moves[0].position, 750, 2000, 310) && std::fabs(g_moves[0].angle - 1.5707963f) < 0.001f, "facing east: behind you, looking the same way");

    puts("Ground");
    Reset(); g_ground = [](float, float y) { return y < 1900 ? 380.0f : 300.0f; }; Call();
    Check(At3(g_moves[0].position, 1000, 1750, 390), "slope up behind you: placed on the slope, not inside it");
    Reset(); g_ground = [](float, float y) { return y < 1900 ? 900.0f : 300.0f; }; Call();
    Check(At3(g_moves[0].position, 750, 2000, 310) || At3(g_moves[0].position, 1250, 2000, 310), "cliff behind you: beside you instead");
    Reset(); g_ground = [](float, float y) { return y < 1900 ? -900.0f : 300.0f; }; Call();
    Check(At3(g_moves[0].position, 750, 2000, 310) || At3(g_moves[0].position, 1250, 2000, 310), "drop behind you: beside you instead");
    Reset(); g_ground = [](float, float) { return -500.0f; }; Call();
    Check(At3(g_moves[0].position, 1000, 1870, 310), "on a bridge: close behind, at your height");
    Reset(); g_loaded = false; Call();
    Check(At3(g_moves[0].position, 1000, 1870, 310), "ground height unknown: close behind, at your height");

    puts("Times it must not come");
    const auto refused = [&](const char* why) { Call(); return g_moves.empty() && g_message == why; };
    Reset(); At<uint32_t>(g_playerData, 0x924) = 0;
    Check(refused("You have no horse to call."), "you never rode a horse");
    Reset(); At<uint32_t>(g_horseData, 0x10) = 0x800;
    Check(refused("You have no horse to call."), "the horse is no longer in the world");
    Reset(); g_dead = true;
    Check(refused("Your horse is dead."), "dead horse");
    Reset(); g_combat = true;
    Check(refused("You can't call your horse in combat."), "in combat");
    Reset(); At<uint32_t>(g_cell, 0x40) = 1;
    Check(refused("Your horse can't reach you here."), "indoors");
    Reset(); At<uint32_t>(g_playerData, 0xC8) = 0x400;
    Check(refused("Your horse can't reach you here."), "swimming");
    Reset(); g_mounted = true;
    Check(refused(""), "already riding");

    puts("The key");
    Reset(); Press();
    Check(g_moves.size() == 1 && g_message == "Your horse is here." && g_updates == 2, "pressing it calls the horse, and the game's own update still runs");
    Frame(); Frame();
    Check(g_moves.size() == 1, "holding it does not call again");
    Press();
    Check(g_moves.size() == 1, "nor does pressing it twice within a second");
    Sleep(1050);
    g_inFront = false; Press();
    Check(g_moves.size() == 1, "another window in front");
    g_inFront = true; g_base[0x32303B3] = 1; Press();
    Check(g_moves.size() == 1, "in a menu");
    g_base[0x32303B3] = 0; At<uint32_t>(g_controlMap, 0x120) = 0; Press();
    Check(g_moves.size() == 1, "controls taken away in a scene");
    At<uint32_t>(g_controlMap, 0x120) = 0x401; Press();
    Check(g_moves.size() == 2, "afterwards it works again");

    puts("Settings file");
    wchar_t ini[MAX_PATH];
    SiblingPath(L"SkyrimQoL.ini", ini);
    const auto keyFrom = [&](const char* text) {
        DeleteFileW(ini);
        if (text) { HANDLE f = CreateFileW(ini, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); DWORD n; WriteFile(f, text, static_cast<DWORD>(strlen(text)), &n, nullptr); CloseHandle(f); }
        g_key = 'H';
        g_key = hotkey::Read(L"HorseWhistle", L'H', Log);
        DeleteFileW(ini);
        return g_key;
    };
    Check(keyFrom(nullptr) == 'H' && keyFrom("[HorseWhistle]\r\nKey=k\r\n") == 'K' && keyFrom("[HorseWhistle]\r\nKey=F5\r\n") == 'H', "own key, or H");
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
