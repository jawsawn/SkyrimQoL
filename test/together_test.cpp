// Maps the real SkyrimSE.exe (without starting it) and installs all thirty-three features into it in the same
// order as the DLL. Then does it again, as if a second mod had made the same changes first.
#include "../src/fps.h"
#include "../src/sprintjump.h"
#include "../src/containermarker.h"
#include "../src/storeall.h"
#include "../src/storeallhint.h"
#include "../src/horsewhistle.h"
#include "../src/underwatercombat.h"
#include "../src/bookmarker.h"
#include "../src/mousefix.h"
#include "../src/forgeupgrade.h"
#include "../src/volumekeys.h"
#include "../src/calmhorse.h"
#include "../src/horsecantdie.h"
#include "../src/fasterintro.h"
#include "../src/chopwood.h"
#include "../src/tworings.h"
#include "../src/fastwait.h"
#include "../src/memoryfix.h"
#include "../src/mouselook.h"
#include "../src/stuckbuttons.h"
#include "../src/unlearned.h"
#include "../src/skiplogos.h"
#include "../src/lefthand.h"
#include "../src/preview.h"
#include "../src/previewback.h"
#include "../src/werewolfrest.h"
#include "../src/lootall.h"
#include "../src/horsestorage.h"
#include "../src/rednamefix.h"
#include "../src/cheapertraining.h"
#include "../src/drainfix.h"
#include "../src/effecttimer.h"
#include "../src/speechstacks.h"
#include "../src/plantregrowth.h"
#include "../src/powercooldowns.h"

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
    check(!storeallhint::FindGame(base) && SwapSlot(storeallhint::g_slot, reinterpret_cast<void*>(&storeallhint::HookAdvance)), "store all's key hint");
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
    fasterintro::g_wanted = 4.0f;  // also raises the voice limit
    fasterintro::Places ride;
    check(!fasterintro::FindGame(base, ride) && fasterintro::Install(ride), "faster intro");
    CallHook report;
    check(!chopwood::FindGame(base, report) && chopwood::Install(base, report), "chop wood");
    tworings::Places rings;
    check(!tworings::FindGame(base, rings) && tworings::Install(rings), "two rings");
    uint8_t* wait = fastwait::FindGame(base);
    check(wait && fastwait::Install(wait, 500), "fast wait");
    uint8_t* textures = memoryfix::FindGame(base);
    check(textures && memoryfix::Install(textures), "memory fix");
    uint8_t* look[mouselook::kPlaces];
    check(mouselook::FindGame(base, look) && mouselook::Install(look), "mouse look fix");
    uint8_t* event;
    check(stuckbuttons::FindGame(base, event) && stuckbuttons::Install(event) && menuevents::g_before, "stuck mouse fix, next to the mouse fix");
    void** rows = unlearned::FindGame(base);
    check(rows && unlearned::Install(rows), "unlearned marker");
    check(skiplogos::FindGame(base) != nullptr, "skip logos");
    check(!lefthand::FindGame(base) && player::OnUpdate(base, &lefthand::OnUpdate), "left hand key");
    uint8_t* crosshair = nullptr;
    check(!preview::FindGame(base, crosshair) && preview::Install(crosshair), "container preview");
    previewback::Places tell;
    check(!previewback::FindGame(base, tell) && previewback::Install(tell), "its background");
    void** scripts = werewolfrest::FindGame(base);
    check(scripts && werewolfrest::Install(scripts), "werewolf rest");
    CallHook ask;
    check(!lootall::FindGame(base, ask) && lootall::Install(base, ask), "loot all");
    check(lootall::FindPrompt(base) && lootall::InstallPrompt(), "\"Take All\" while Shift is held");
    check(!horsestorage::FindGame(base) && horsestorage::Install(base), "horse storage");
    CallHook red;
    check(!rednamefix::FindGame(base, red) && rednamefix::Install(red), "red name fix");
    uint8_t* price = cheapertraining::FindGame(base);
    check(price && cheapertraining::Install(price), "cheaper training");
    check(!drainfix::FindGame(base) && player::OnUpdate(base, &drainfix::OnUpdate), "vampire drain fix");
    uint8_t* timer = effecttimer::FindGame(base);
    check(timer && effecttimer::Install(timer), "effect timer fix");
    speechstacks::Places trade;
    check(!speechstacks::FindGame(base, trade) && speechstacks::Install(trade), "speech stacks");
    CallHook grow;
    check(!plantregrowth::FindGame(base, grow) && plantregrowth::Install(grow), "plant regrowth");
    uint8_t* powers = powercooldowns::FindGame(base);
    check(powers && powercooldowns::Install(powers), "power cooldowns");
    check(player::g_count == 9, "nine of them are called on every player update");
    check(fps::ResolveGame(base) && fps::InstallPhysicsHook(), "frame rate");
    printf("        all thirty-three took %llu ms\n", GetTickCount64() - t);

    puts("Second time: every feature that changes code must refuse");
    check(!sprintjump::RemoveSprintChecks(base), "sprint jump");
    check(!containermarker::Install(base), "container marker");
    check(storeall::FindGame(base) != nullptr, "store all");
    check(storeallhint::FindGame(base) != nullptr, "store all's key hint");
    check(underwatercombat::FindGame(base) != nullptr, "underwater combat");
    menuevents::g_installed = nullptr;  // as if it was not this DLL
    check(!stuckbuttons::FindGame(base, event), "stuck mouse fix");
    mousefix::Places again;
    check(mousefix::FindGame(base, again) != nullptr, "mouse fix");
    check(!forgeupgrade::FindGame(base, forge), "forge upgrade");
    check(!volumekeys::FindGame(base), "volume keys");
    check(calmhorse::FindGame(base, fights) != nullptr, "calm horse");
    check(horsecantdie::FindGame(base, health) != nullptr, "horse can't die");
    check(fasterintro::FindGame(base, ride) != nullptr, "faster intro");
    check(chopwood::FindGame(base, report) != nullptr, "chop wood");
    check(tworings::FindGame(base, rings) != nullptr, "two rings");
    check(!fastwait::FindGame(base), "fast wait");
    check(!memoryfix::FindGame(base), "memory fix");
    check(!mouselook::FindGame(base, look), "mouse look fix");
    check(!unlearned::FindGame(base), "unlearned marker");
    check(preview::FindGame(base, crosshair) != nullptr, "container preview");
    check(previewback::FindGame(base, tell) != nullptr, "its background");
    check(!werewolfrest::FindGame(base), "werewolf rest");
    check(lootall::FindGame(base, ask) != nullptr, "loot all");
    check(rednamefix::FindGame(base, red) != nullptr, "red name fix");
    check(!cheapertraining::FindGame(base), "cheaper training");
    check(!effecttimer::FindGame(base), "effect timer fix");
    check(speechstacks::FindGame(base, trade) != nullptr, "speech stacks");
    check(plantregrowth::FindGame(base, grow) != nullptr, "plant regrowth");
    check(!powercooldowns::FindGame(base), "power cooldowns");
    check(!fps::ResolveGame(base), "frame rate");
    printf("%s\n", failures ? "FAILED" : "PASSED");
    return failures != 0;
}
