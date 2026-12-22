// Maps the real SkyrimSE.exe into memory (without starting it), lets the DLL's code find and
// hook everything, then runs the game's own physics timing function at various frame rates.
// Havok's stepping loop is modelled from its disassembly: psi += step until psi reaches the marker.
#include "../src/fps.h"
using namespace fps;
#include <cmath>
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
    auto* base = static_cast<uint8_t*>(VirtualAlloc(nullptr, nt->OptionalHeader.SizeOfImage, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    memcpy(base, d.data(), nt->OptionalHeader.SizeOfHeaders);
    auto* sec = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i)
        memcpy(base + sec[i].VirtualAddress, d.data() + sec[i].PointerToRawData, std::min(sec[i].SizeOfRawData, sec[i].Misc.VirtualSize));
    const int64_t delta = reinterpret_cast<int64_t>(base) - static_cast<int64_t>(nt->OptionalHeader.ImageBase);
    const auto& rd = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
    for (uint8_t *p = base + rd.VirtualAddress, *e = p + rd.Size; p < e;) {
        auto* blk = reinterpret_cast<IMAGE_BASE_RELOCATION*>(p);
        if (!blk->SizeOfBlock) break;
        auto* ent = reinterpret_cast<WORD*>(blk + 1);
        for (size_t i = 0; i < (blk->SizeOfBlock - sizeof(*blk)) / 2; ++i)
            if (ent[i] >> 12 == IMAGE_REL_BASED_DIR64) *reinterpret_cast<int64_t*>(base + blk->VirtualAddress + (ent[i] & 0xFFF)) += delta;
        p += blk->SizeOfBlock;
    }
    for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i)
        if (sec[i].Characteristics & IMAGE_SCN_MEM_EXECUTE) {
            DWORD old;
            VirtualProtect(base + sec[i].VirtualAddress, sec[i].Misc.VirtualSize, PAGE_EXECUTE_READ, &old);
        }
    return base;
}

// Returns physics time simulated per second of game time (1.0 = correct speed).
static double PhysicsSpeed(SetPhysicsTime_t fn, uint8_t* body, float fps, float mult, bool complex, int& maxSteps) {
    float* step = reinterpret_cast<float*>(RipTarget(body + 0x31));
    float* consumed = reinterpret_cast<float*>(RipTarget(body + 0x89));
    *reinterpret_cast<float*>(RipTarget(body + 0x66)) = 0;  // the game's carried-over time, so runs are independent
    *g_game.timeMult = mult;
    float cur = 0, psi = 0;
    double game = 0, simulated = 0;
    maxSteps = 0;
    unsigned rng = 1;
    for (int frame = 0; frame < static_cast<int>(fps * 20); ++frame) {
        rng = rng * 1103515245 + 12345;
        const float jitter = 1.0f + 0.1f * ((rng >> 16 & 0x7FFF) / 32767.0f - 0.5f);
        const float dt = jitter / fps * mult;
        fn(dt, complex, false);
        game += dt;
        if (!(*consumed > 0) || !(*step > 0)) continue;
        float marker = cur + *consumed;
        int steps = 0;
        while (cur != marker && steps < 50) {
            psi += *step;
            simulated += *step;
            ++steps;
            if (fabsf(marker - psi) < 1e-4f) marker = psi;
            cur = std::min(psi, marker);
        }
        maxSteps = std::max(maxSteps, steps);
    }
    *g_game.timeMult = 1.0f;
    return simulated / game;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) return puts("usage: image_test <SkyrimSE.exe>"), 2;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    uint8_t* base = MapImage(argv[1]);
    if (!base) return puts("cannot read the exe"), 2;

    puts("Resolving");
    LogGameVersion(argv[1]);
    void* import = nullptr;
    Check(HookImport(base, "d3d11.dll", "D3D11CreateDeviceAndSwapChain", reinterpret_cast<void*>(&HookPresent), &import) && import,
        "Direct3D import found in the real exe");
    uint8_t* accum = RipTarget(FindPhysicsCall(base, g_failures) + 1) + 0x62;
    g_failures = 0;
    static const uint8_t loadAccum[] = { 0xF3,0x0F,0x10,0x0D };
    Check(memcmp(accum, loadAccum, 4) == 0, "test reads the game's carried-over time from the right place");
    Check(ResolveGame(base), "all settings and the physics call found in the real exe");
    if (g_failures) return 1;
    Check(fabsf(*g_game.maxTime - 1 / 60.f) < 1e-5f, "fMaxTime default is 1/60");
    Check(fabsf(*g_game.maxTimeComplex - 1 / 30.f) < 1e-5f, "fMaxTimeComplex default is 1/30");
    Check(*g_game.lockFramerate == 1, "bLockFramerate default is on");
    Check(*g_game.timeMult == 1.0f, "time multiplier default is 1");

    uint8_t* body = RipTarget(g_game.physicsCall + 1);
    auto stock = reinterpret_cast<SetPhysicsTime_t>(body);

    const float rates[] = { 30, 45, 60, 90, 120, 144, 240 };
    double stockSpeed[7];
    int n;
    for (int i = 0; i < 7; ++i) stockSpeed[i] = PhysicsSpeed(stock, body, rates[i], 1.0f, false, n);

    puts("Hooking");
    Check(InstallPhysicsHook(), "physics hook installed");
    auto hooked = reinterpret_cast<SetPhysicsTime_t>(RipTarget(g_game.physicsCall + 1));
    Check(hooked != stock && g_origSetPhysicsTime == stock, "call redirected, original kept");

    puts("Physics speed (1.00 = correct)");
    puts("     FPS   stock   hooked  slow-mo  complex  max steps/frame");
    for (int i = 0; i < 7; ++i) {
        int s1, s2, s3;
        const double a = PhysicsSpeed(hooked, body, rates[i], 1.0f, false, s1);
        const double b = PhysicsSpeed(hooked, body, rates[i], 0.2f, false, s2);
        const double c = PhysicsSpeed(hooked, body, rates[i], 1.0f, true, s3);
        printf("    %4.0f   %5.2f   %5.2f   %5.2f    %5.2f    %d/%d/%d\n", rates[i], stockSpeed[i], a, b, c, s1, s2, s3);
        char msg[80];
        sprintf_s(msg, "%.0f FPS within 1%%", rates[i]);
        Check(fabs(a - 1) < 0.01 && fabs(b - 1) < 0.01 && (rates[i] < 35 || fabs(c - 1) < 0.01), msg);
    }
    Check(fabs(stockSpeed[4] - 2.0) < 0.05, "model reproduces the known bug: stock physics runs 2x at 120 FPS");

    puts("Fail-safe");
    DWORD old;
    VirtualProtect(body, 0x30, PAGE_EXECUTE_READWRITE, &old);
    const int32_t rel = static_cast<int32_t>(body - (g_game.physicsCall + 5));
    VirtualProtect(g_game.physicsCall + 1, 4, PAGE_EXECUTE_READWRITE, &old);
    memcpy(g_game.physicsCall + 1, &rel, 4);
    body[0x18] ^= 0xFF;
    Check(!ResolveGame(base), "changed physics function is rejected");
    body[0x18] ^= 0xFF;
    Check(ResolveGame(base), "restored function is accepted again");
    auto* name = *reinterpret_cast<char**>(reinterpret_cast<uint8_t*>(g_game.maxTime) + 8);
    name[0] = 'x';
    Check(!ResolveGame(base), "missing setting is rejected");

    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
