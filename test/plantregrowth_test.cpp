// Lets the real SkyrimSE.exe pick a plant, grow it back, save it and load it, before and after the change.
// Real game code: the function that resets one thing in a cell, setting the mark, noting and forgetting a change, and the
// decision after loading. The list of changes itself and what has nothing to do with plants is replaced.
// The addresses are for game version 1.7.104.0.
#include "image.h"
#include "../src/plantregrowth.h"
using namespace plantregrowth;

constexpr uint32_t kMark = 0x2000;
static uint32_t g_changes, g_lastForm;
static void AddNote(void*, uint32_t form, uint32_t change) { g_changes |= change; g_lastForm = form; }
static bool ForgetNote(void*, uint32_t form, uint32_t change) { g_changes &= ~change; g_lastForm = form; return true; }
static void* Nothing(void*, void*, void*, void*) { return nullptr; }
static void* EmptyHandle(void*, uint32_t* out) { *out = 0; return out; }
static uint8_t g_world[0x2000];
static void* World() { return g_world; }

static uint8_t g_plant[0x100], g_kind[0x100], g_manager[0x400];
static uint32_t& Flags() { return At<uint32_t>(g_plant, 0x10); }

static void Pick() {  // the two steps of picking, from the game's table and code
    At<void**>(g_plant, 0)[0x0A] = g_base + 0x1E5650;
    reinterpret_cast<bool(*)(void*, uint32_t)>(At<void**>(g_plant, 0)[0x0A])(g_plant, kPicked);
    Real<void(void*, bool)>(0x1E64C0)(g_plant, true);
}
static void Reset() {  // what the game does with each thing in a cell when its time is up
    static uint8_t no = 0, yes = 1;
    static uint32_t days = 0;
    static void* place = nullptr;
    void* how[] = { &no, &days, &no, &place, &yes };
    void* ref = g_plant;
    At<uint32_t>(g_plant, 0x28) += 1 << 10;
    Real<int(void*, void*)>(0x2D2CB0)(how, &ref);
}
static bool BareAfterLoading() {  // the game sets the mark again if the save file has the note
    return g_changes >> 21 & 1;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: plantregrowth_test <SkyrimSE.exe>"), 2;
    CallHook hook;
    const char* missing = FindGame(g_base, hook);
    Check(!missing, missing ? missing : "everything found");
    if (missing) return 1;
    Check(hook.call == g_base + 0x2D2FF5 && reinterpret_cast<uint8_t*>(g_setPicked) == g_base + 0x1E64C0, "at the expected addresses");
    const Pattern load("41 8B 47 40 C1 E8 15 A8 01 74 ?? B2 01 49 8B CE E8");
    Check(load.Matches(g_base + 0x2E0D1B), "after loading, the note (bit 21) puts the mark back");
    Stub(0x613570, &AddNote);
    Stub(0x613900, &ForgetNote);
    for (uint32_t f : { 0x2F39C0u, 0x300AB0u, 0x172810u, 0x618240u, 0x16FF80u, 0x1701B0u, 0x2E64A0u, 0x1D9EB0u, 0x17ED00u, 0x2D5380u, 0x1E6010u }) Stub(f, &Nothing);
    Stub(0x2F60C0, &EmptyHandle);
    Stub(0x1DA8F0, &World);
    At<void*>(g_base, 0x3223E18) = g_manager;
    void** table = FindFunctionTable(g_base, ".?AVTESObjectREFR@@");
    At<void*>(g_plant, 0) = table;
    At<uint32_t>(g_plant, 0x14) = 0x12345;
    At<uint8_t>(g_plant, 0x1A) = 0x3D;
    At<uint32_t>(g_plant, 0x28) = 100 << 10;
    At<void*>(g_plant, 0x40) = g_kind;

    for (const bool changed : { false, true }) {
        puts(changed ? "With the change" : "The original game");
        if (changed) Check(Install(hook), "installed");
        for (const int type : { 0x27, 0x26 }) {
            const char* name = type == 0x27 ? "plant" : "tree";
            char text[100];
            At<uint8_t>(g_kind, 0x1A) = static_cast<uint8_t>(type);
            Flags() = 0x400;
            g_changes = 0x10;  // something else about it that is saved
            Pick();
            sprintf_s(text, "%s picked: marked and noted for the save file", name);
            Check(Flags() == (0x400 | kMark) && g_changes == (0x10 | kPicked) && g_lastForm == 0x12345 && BareAfterLoading(), text);
            Reset();
            sprintf_s(text, "%s grown back: the mark is gone", name);
            Check(Flags() == 0x400, text);
            sprintf_s(text, changed ? "%s: still there after saving and loading" : "%s: bare again after saving and loading", name);
            Check(BareAfterLoading() == !changed, text);
            Check((g_changes & ~kPicked) == 0x10, "everything else that is saved about it stays");
        }
    }
    Pick();
    HookGrowBack(g_plant, true);
    Check(BareAfterLoading(), "setting the mark never forgets the note");
    Check(FindGame(g_base, hook) != nullptr, "a second time: refused");
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
