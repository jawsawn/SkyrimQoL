// Maps the real SkyrimSE.exe (without starting it) and installs all twelve features into it in the same
// order as the DLL. Then does it again, as if a second mod had made the same changes first.
#include "../src/fps.h"
#include "../src/sprintjump.h"
#include "../src/containermarker.h"
#include "../src/storeall.h"
#include "../src/horsewhistle.h"
#include "../src/underwatercombat.h"
#include "../src/bookmarker.h"
#include "../src/mousefix.h"
#include "../src/forgeupgrade.h"
#include "../src/volumekeys.h"
#include "../src/calmhorse.h"
#include "../src/horsecantdie.h"

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) return puts("usage: together_test <SkyrimSE.exe>"), 2;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    auto* base = reinterpret_cast<uint8_t*>(LoadLibraryExW(argv[1], nullptr, DONT_RESOLVE_DLL_REFERENCES));
    if (!base) return puts("cannot map the exe"), 2;
    int failures = 0;
    const auto check = [&](bool ok, const char* what) { printf("  %s  %s\n", ok ? "ok  " : "FAIL", what); failures += !ok; };

    const ULONGLONG t = GetTickCount64();
    check(sprintjump::RemoveSprintChecks(base), "sprint jump");
    check(containermarker::Install(base), "container marker");
    check(!storeall::FindGame(base) && storeall::InstallHook(), "store all");
    check(!horsewhistle::FindGame(base) && player::OnUpdate(base, &horsewhistle::OnUpdate), "horse whistle");
    check(!underwatercombat::FindGame(base) && underwatercombat::Install(base), "underwater combat");
    check(bookmarker::Install(base), "book marker");
    mousefix::Places places;
    check(!mousefix::FindGame(base, places) && mousefix::Install(places), "mouse fix");
    forgeupgrade::Places forge;
    check(forgeupgrade::FindGame(base, forge) && forgeupgrade::Install(forge), "forge upgrade");
    const HWND window = CreateWindowW(L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, nullptr, nullptr);
    uint8_t* keyboard = volumekeys::FindGame(base);
    check(keyboard && volumekeys::Install(keyboard, window), "volume keys");
    calmhorse::Places fights;
    check(!calmhorse::FindGame(base, fights) && calmhorse::Install(base, fights), "calm horse");
    horsecantdie::Places health;
    check(!horsecantdie::FindGame(base, health) && horsecantdie::Install(health), "horse can't die");
    check(player::g_count == 4, "four of them are called on every player update");
    check(fps::ResolveGame(base) && fps::InstallPhysicsHook(), "frame rate");
    printf("        all twelve took %llu ms\n", GetTickCount64() - t);

    puts("Second time: every feature that changes code must refuse");
    check(!sprintjump::RemoveSprintChecks(base), "sprint jump");
    check(!containermarker::Install(base), "container marker");
    check(storeall::FindGame(base) != nullptr, "store all");
    check(underwatercombat::FindGame(base) != nullptr, "underwater combat");
    mousefix::Places again;
    check(mousefix::FindGame(base, again) != nullptr, "mouse fix");
    check(!forgeupgrade::FindGame(base, forge), "forge upgrade");
    check(!volumekeys::FindGame(base), "volume keys");
    check(calmhorse::FindGame(base, fights) != nullptr, "calm horse");
    check(horsecantdie::FindGame(base, health) != nullptr, "horse can't die");
    check(!fps::ResolveGame(base), "frame rate");
    printf("%s\n", failures ? "FAILED" : "PASSED");
    return failures != 0;
}
