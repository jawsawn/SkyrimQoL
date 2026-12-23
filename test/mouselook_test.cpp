// Moves the mouse with the real SkyrimSE.exe's own camera code at different frame rates, and compares how far you look.
// The addresses are for game version 1.7.104.0; the DLL itself does not use them.
#include "image.h"
#include "../src/mouselook.h"
#include <cmath>

static uint8_t g_camera[0x400], g_state[0x200], g_target[0x2000];
static bool Target(void*, void** out) { *out = g_target; return true; }
static float Zero() { return 0; }
static bool No() { return false; }

struct Look { double side, up; };
// The same movement of the mouse, spread over one second.
static Look Move(uint32_t look, double fps) {
    memset(g_state, 0, sizeof(g_state));
    At<void*>(g_state, 0x10) = g_camera;
    g_state[0xDC] = 1;
    At<uint32_t>(g_target, 0x28) = 1000;  // so that it is never freed
    const float frame = static_cast<float>(1 / fps);
    At<float>(g_base, 0x3275608) = At<float>(g_base, 0x327560C) = frame;
    const float sensitivity = At<float>(g_base, 0x20B8478);
    double up = 0;
    for (int i = 0; i < static_cast<int>(fps); ++i) {
        const float pixels = static_cast<float>(20 / fps);
        // What the game does first with the movement: only left and right is divided by the length of the frame.
        float in[2] = { pixels * sensitivity * At<float>(g_base, 0x20B8490) / frame, -pixels * sensitivity * At<float>(g_base, 0x20B84A8) };
        At<float>(g_state, 0xD8) = -0.5f;  // away from the limits
        Real<void(void*, float*)>(look)(g_state, in);
        up += At<float>(g_state, 0xD8) + 0.5f;
    }
    return { At<float>(g_state, 0xD4), up };
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: mouselook_test <SkyrimSE.exe>"), 2;
    g_threadData[0] = 0;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    Stub(0x8FB240, &Target);
    Stub(0x692EA0, &Zero);  // the angle of the player
    Stub(0x7AE0E0, &No);
    const std::vector<uint8_t> before(g_base + 0x1000, g_base + 0x1000 + 0x17C6000);
    const uint32_t kThirdPerson = 0x8FEB00;

    puts("The original game, third person");
    Look at30 = Move(kThirdPerson, 30), at60 = Move(kThirdPerson, 60), at120 = Move(kThirdPerson, 120);
    printf("        up: %.5f at 30 FPS, %.5f at 60, %.5f at 120; sideways: %.5f\n", at30.up, at60.up, at120.up, at120.side);
    Check(std::fabs(at60.up / at120.up - 2) < 0.05 && std::fabs(at30.up / at60.up - 2) < 0.05, "twice the frame rate, half the speed up and down");
    Check(std::fabs(at30.side / at120.side - 1) < 0.01, "left and right is always the same");

    puts("With the fix");
    uint8_t* places[mouselook::kPlaces] = {};
    Check(mouselook::FindGame(g_base, places) && mouselook::Install(places), "found and changed");
    const uint32_t functions[] = { 0x55CC60, 0x8F71E0, 0x8FEB00 };
    for (int i = 0; i < mouselook::kPlaces; ++i) {
        const auto at = static_cast<uint32_t>(places[i] - g_base);
        Check(at > functions[i] && at < functions[i] + 0xA0 && At<float>(Rip(places[i]), 0) == mouselook::kFrame,
            i == 0 ? "on a dragon" : i == 1 ? "on a horse" : "on foot");
    }
    size_t changed = 0;
    for (size_t i = 0; i < before.size(); ++i) changed += before[i] != g_base[0x1000 + i];
    Check(changed > 0 && changed <= 12, "only those three addresses are different");
    at30 = Move(kThirdPerson, 30); at60 = Move(kThirdPerson, 60); at120 = Move(kThirdPerson, 120);
    const Look at240 = Move(kThirdPerson, 240);
    printf("        up: %.5f at 30 FPS, %.5f at 60, %.5f at 120, %.5f at 240; sideways: %.5f\n", at30.up, at60.up, at120.up, at240.up, at120.side);
    Check(std::fabs(at30.up / at120.up - 1) < 0.02 && std::fabs(at60.up / at240.up - 1) < 0.02, "up and down is the same at every frame rate");
    Check(std::fabs(std::fabs(at120.up / at120.side) - 1) < 0.02, "and as fast as left and right");
    Check(std::fabs(at30.side / at120.side - 1) < 0.01, "left and right is as before");
    uint8_t* again[mouselook::kPlaces];
    Check(mouselook::FindGame(g_base, again) == false, "a second time it is not recognised");
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
