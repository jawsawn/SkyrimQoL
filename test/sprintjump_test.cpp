// Maps the real SkyrimSE.exe into memory (without starting it) and runs the game's own jump button
// handler, with both of its real sprint checks, against a fake player. Only the functions it calls that need a
// running game are replaced with stubs. Compares behaviour before and after the patch.
// The addresses below are for game version 1.7.104.0; the DLL itself does not use them.
#include "../src/sprintjump.h"
using namespace sprintjump;
#include <algorithm>
#include <vector>

static int g_failures = 0;
static void Check(bool ok, const char* what) {
    printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++g_failures;
}

static uint8_t* MapImage(const wchar_t* path) {
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return nullptr;
    std::vector<uint8_t> d(GetFileSize(f, nullptr));
    DWORD got;
    ReadFile(f, d.data(), static_cast<DWORD>(d.size()), &got, nullptr);
    CloseHandle(f);
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(d.data() + reinterpret_cast<IMAGE_DOS_HEADER*>(d.data())->e_lfanew);
    auto* base = static_cast<uint8_t*>(VirtualAlloc(nullptr, nt->OptionalHeader.SizeOfImage, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    memcpy(base, d.data(), nt->OptionalHeader.SizeOfHeaders);
    auto* sec = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i)
        memcpy(base + sec[i].VirtualAddress, d.data() + sec[i].PointerToRawData, std::min(sec[i].SizeOfRawData, sec[i].Misc.VirtualSize));
    return base;  // everything used here is RIP-relative, so no relocations are needed
}

static uint8_t g_player[0x1000], g_actor[0x400];
static int g_jumps;
static bool g_specialMode, g_allowed;
static bool SpecialMode(void*) { return g_specialMode; }
static void* ActorData(void*) { *reinterpret_cast<uint32_t*>(g_actor + 0x218) = g_allowed ? 1u << 10 : 0; return g_actor; }
static bool Allowed2(void*) { return false; }
// The player's animation interface: answers only for the variable at +358h of the game's name table,
// which its constructor fills with "iSyncSprintState".
static uint8_t g_names[0x400];
static int g_syncSprint, g_wrongName;
static void* NameTable() { return g_names; }
static bool GetGraphVariableInt(void*, const void* name, int* out) {
    if (name != g_names + 0x358) { ++g_wrongName; return false; }
    *out = g_syncSprint;
    return true;
}
static void* g_animVtable[32];
static void Jump(void* p) { if (p == g_player) ++g_jumps; }

static void Stub(uint8_t* at, void* fn) {  // mov rax, fn / jmp rax
    at[0] = 0x48; at[1] = 0xB8; memcpy(at + 2, &fn, 8); at[10] = 0xFF; at[11] = 0xE0;
}

struct Press { float value, held; };
struct State { uint16_t movement; int syncSprint; };
static bool Jumps(uint8_t* base, State state, Press press = { 1, 0 }) {
    g_syncSprint = state.syncSprint;
    uint8_t event[0x40] = {};
    memcpy(event + 0x28, &press, 8);
    *reinterpret_cast<uint32_t*>(g_player + 0xC0 + 8) = state.movement;
    g_jumps = 0;
    reinterpret_cast<void(__fastcall*)(void*, void*)>(base + 0x7B3150)(nullptr, event);
    return g_jumps == 1;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) return puts("usage: image_test <SkyrimSE.exe>"), 2;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    uint8_t* base = MapImage(argv[1]);
    if (!base) return puts("cannot read the exe"), 2;
    static const uint8_t handler[] = { 0x40,0x53,0x48,0x83,0xEC,0x20,0x48,0x8B,0x0D };
    if (memcmp(base + 0x7B3150, handler, sizeof(handler)) != 0) return puts("this test only knows game version 1.7.104.0"), 2;

    *reinterpret_cast<void**>(base + 0x3230778) = g_player;
    Stub(base + 0x6ABB10, reinterpret_cast<void*>(&SpecialMode));
    Stub(base + 0x675310, reinterpret_cast<void*>(&ActorData));
    Stub(base + 0x285A30, reinterpret_cast<void*>(&Allowed2));
    Stub(base + 0x1544F0, reinterpret_cast<void*>(&NameTable));
    g_animVtable[0x88 / 8] = reinterpret_cast<void*>(&GetGraphVariableInt);
    *reinterpret_cast<void**>(g_player + 0x38) = g_animVtable;
    Stub(base + 0x675110, reinterpret_cast<void*>(&Jump));
    constexpr State standing = { 0, 0 }, walking = { 0x41, 0 }, running = { 0x81, 0 }, sprinting = { 0x101, 1 };
    constexpr State onlyFlag = { 0x101, 0 }, onlyAnim = { 0x81, 1 };
    g_allowed = true;

    puts("Before the patch");
    Check(Jumps(base, standing) && Jumps(base, walking) && Jumps(base, running), "standing, walking, running: jumps");
    Check(!Jumps(base, sprinting), "sprinting: jump is ignored (the behaviour being changed)");
    Check(!Jumps(base, onlyFlag) && !Jumps(base, onlyAnim), "each of the two sprint checks blocks it on its own");

    puts("Version 0.1 (second check removed only)");
    uint8_t* code = FindSprintChecks(base);
    Check(code != nullptr, "both checks found in the real exe");
    if (!code) return 1;
    memset(code + kFlagCheckJne, 0x90, 2);
    Check(!Jumps(base, sprinting), "sprinting: still ignored (reproduces the reported bug)");
    code[kFlagCheckJne] = 0x75; code[kFlagCheckJne + 1] = 0x11;

    puts("Patching");
    const std::vector<uint8_t> before(base + 0x1000, base + 0x1000 + 0x17C64E8);
    Check(RemoveSprintChecks(base), "patch applied");
    size_t changed = 0;
    for (size_t i = 0; i < before.size(); ++i) changed += before[i] != base[0x1000 + i];
    Check(changed == 4, "exactly four bytes of game code changed");

    puts("After the patch");
    Check(Jumps(base, sprinting), "sprinting: jumps");
    Check(Jumps(base, standing) && Jumps(base, walking) && Jumps(base, running), "standing, walking, running: still jumps");
    Check(!Jumps(base, sprinting, { 1, 0.5f }), "holding the button does not repeat the jump");
    Check(!Jumps(base, sprinting, { 0, 0.5f }), "releasing the button does not jump");
    g_allowed = false;
    Check(!Jumps(base, sprinting), "a player who may not jump still cannot");
    g_allowed = true;

    puts("Fail-safe");
    Check(!RemoveSprintChecks(base), "already patched or changed code is left alone");
    memcpy(code, before.data() + (code - base - 0x1000), kFlagCheckJne + 2);
    for (uint32_t fn : { 0x6E1530, 0x6AEC50 }) {
        base[fn] ^= 0xFF;
        Check(!RemoveSprintChecks(base) && code[kAnimCheckJne] == 0x75 && code[kFlagCheckJne] == 0x75, "a changed check function is rejected");
        base[fn] ^= 0xFF;
    }
    Check(RemoveSprintChecks(base) && Jumps(base, sprinting), "restored code is accepted again");
    Check(g_wrongName == 0, "the game only asked for iSyncSprintState");

    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
