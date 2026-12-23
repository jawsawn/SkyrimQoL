// Lets the real SkyrimSE.exe's own code decide whether to play the logos, before and after the change.
// The addresses are for game version 1.7.104.0; the DLL itself does not use them.
#include "image.h"
#include "../src/skiplogos.h"

static int g_played;
static void Play(void*, const char* name) { ++g_played; printf("        plays %s\n", name); }
static void Nothing() {}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: skiplogos_test <SkyrimSE.exe>"), 2;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    Stub(0x11B2560, &Play);
    for (uint32_t rva : { 0x65B6C0, 0xECF540, 0xECF760, 0xECF6D0 }) Stub(rva, &Nothing);
    const std::vector<uint8_t> before(g_base + 0x1000, g_base + 0x1000 + 0x17C6000);
    const auto start = Real<void(void*, bool)>(0x65B480);

    start(nullptr, true);
    Check(g_played == 1, "the original plays the video");
    skiplogos::Setting* video = skiplogos::FindGame(g_base);
    Check(video && reinterpret_cast<uint8_t*>(&video->text) == g_base + 0x20B5728 && !strcmp(video->text, "BGS_Logo.bik"), "found the setting with its name");
    skiplogos::Start(g_base);
    start(nullptr, true);
    Check(g_played == 1, "with the change it is not played");
    Check(!memcmp(before.data(), g_base + 0x1000, before.size()), "the game's code is untouched");
    skiplogos::Start(g_base);
    start(nullptr, true);
    Check(g_played == 1, "doing it twice does no harm");
    video->name = "sSomething:Else";
    Check(!skiplogos::FindGame(g_base), "refuses if it is not that setting");
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
