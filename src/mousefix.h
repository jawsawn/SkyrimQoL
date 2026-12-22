// A click picks the row under the mouse cursor.
//
// In the original menus a click picks the highlighted row, and the highlight only follows the mouse at
// the moment the cursor enters a row. When rows move under a resting cursor, or the highlight was moved
// with the keyboard, the two differ and the click picks the wrong row.
//
// Clicks reach the menus in two ways, and both are caught just before the menu sees them:
//   - as a mouse event, through one function shared by all menus (dialogue, shops, crafting, journal...)
//   - as an "AttemptEquip" call (inventory, containers and magic, where the click itself is ignored)
// There the game's own "what is under the cursor" function is asked, and the highlight is moved with the
// list's own function, the same one it uses when the cursor enters a row. If the cursor is not on a row,
// or a controller is in use, nothing is changed.
#pragma once
#include "menuvalue.h"

namespace mousefix {

constexpr Logger Log{ "MouseFix" };

bool(__fastcall* g_callMovie)(void* movie, const char* path, MenuValue* result, const MenuValue* args, uint32_t count);
bool(__fastcall* g_callObject)(void* iface, void* object, MenuValue* result, const char* name, const MenuValue* args, size_t count, bool isDisplayObject);
void(__fastcall* g_callMenu)(void* movie, const char* name, void* args);

constexpr size_t kMovieCall = 0xB8, kMovieEvent = 0x168;  // places in the menu player's function table
constexpr uint32_t kMouseDown = 2;

MenuValue Number(double n) {
    MenuValue v{};
    v.type = kNumber;
    v.number = n;
    return v;
}

void SelectUnderCursor(void* movie) {
    if (!movie || At<void*>(At<void*>(movie, 0), kMovieCall) != reinterpret_cast<void*>(g_callMovie)) return;
    ScriptValue clip;
    if (!g_callMovie(movie, "_global.Mouse.getTopMostEntity", clip.out(), nullptr, 0)) return;
    for (int depth = 0; depth < 16 && clip.is(kDisplayObject); ++depth) {  // from the innermost part outwards to the row
        ScriptValue parent(clip.value(), "_parent");
        const ScriptValue row(clip.value(), "itemIndex");
        if (!row.is(kNumber)) {
            clip.Swap(parent);
            continue;
        }
        const ScriptValue highlighted(parent.value(), "iSelectedIndex");
        if (!highlighted.is(kNumber) || highlighted.number() == row.number()) return;
        if (ScriptValue(parent.value(), "bDisableInput").boolean()) return;
        const ScriptValue platform(parent.value(), "iPlatform");  // 0 and 7 are mouse and keyboard
        if (!platform.is(kNumber) || (platform.number() != 0 && platform.number() != 7)) return;
        const MenuValue args[] = { Number(row.number()), Number(0) };  // 0: chosen with the mouse
        const MenuValue& list = parent.value();
        g_callObject(list.iface, list.object, nullptr, "doSetSelectedIndex", args, 2, true);
        static int logged = 0;
        if (logged < 100 && ++logged) Log("Click corrected: row %d was highlighted, the cursor was on row %d",
            static_cast<int>(highlighted.number()), static_cast<int>(row.number()));
        return;
    }
}

uint32_t __fastcall HookEvent(void* movie, uint32_t* event) {
    if (event && *event == kMouseDown) SelectUnderCursor(movie);
    return At<uint32_t(__fastcall*)(void*, uint32_t*)>(At<void*>(movie, 0), kMovieEvent)(movie, event);
}

void __fastcall HookAttemptEquip(void* movie, const char* name, void* args) {
    SelectUnderCursor(movie);
    g_callMenu(movie, name, args);
}

// ---------------------------------------------------------------- finding and changing the code

struct Places {
    uint8_t* event = nullptr;          // the "call [rax+168h]" that hands an event to the menu player
    std::vector<uint8_t*> equip;       // the calls that send "AttemptEquip" to a menu
};

// Returns null, or what could not be recognised.
const char* FindGame(uint8_t* base, Places& places) {
    uint8_t* menuEvent = FindCode(base,
        "48 83 EC 28 44 8B 42 08 41 83 F8 06 75 26 48 8B 49 10 48 85 C9 74 1D 48 8B 52 10 48 85 D2 74 14 48 8B 01 48 8B "
        "52 10 FF 90 68 01 00 00 33 C0 48 83 C4 28 C3");
    if (!menuEvent) return "the menus' event handler";
    uint8_t* callMovie = FindCode(base,
        "48 83 EC 38 8B 44 24 60 89 44 24 28 4C 89 4C 24 20 4D 8B C8 4C 8B C2 48 8B 51 58 E8 ?? ?? ?? ?? 48 83 C4 38 C3");
    uint8_t* callObject = FindCode(base,
        "40 53 41 54 41 56 41 57 48 81 EC A8 00 00 00 80 BC 24 00 01 00 00 00 49 8B D9 4D 8B E0 4C 8B FA 4C 8B F1 74 2D 48 "
        "8B 11 49 8B CF E8 ?? ?? ?? ?? 48 85 C0 74 0C 4C 8D B8 98 00 00 00 4D 85 FF 75 11 32 C0 48 81 C4 A8 00 00 00 41 5F");
    uint8_t* getMember = FindCode(base,
        "48 89 5C 24 18 56 57 41 56 48 83 EC 40 80 BC 24 80 00 00 00 00 49 8B D9 49 8B F8 48 8B F2 4C 8B F1 74 48 48 8B 11 "
        "48 8B CE E8 ?? ?? ?? ?? 48 85 C0 74 0C 48 8D B0 98 00 00 00 48 85 F6 75 2C 48 85 DB 74 17 8B 43 08 C1 E8 06 A8 01 "
        "74 08 48 8B CB E8 ?? ?? ?? ?? 33 FF 89 7B 08");
    uint8_t* release = FindCode(base,
        "40 53 48 83 EC 20 8B 42 08 49 8B D8 25 8F 00 00 00 83 F8 04 74 6B 83 F8 05 74 58 76 78 83 F8 07 76 2C 83 F8 08 75 "
        "6E 41 FF 08");
    if (!callMovie || !callObject || !getMember || !release) return "the menus' script functions";

    const char equipName[] = "\0AttemptEquip";
    uint8_t* name = nullptr;
    int names = 0;
    ForEachSection(base, IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ, [&](uint8_t* p, size_t size) {
        for (uint8_t* end = p + size - sizeof(equipName); size > sizeof(equipName) && p <= end; ++p)
            if (*p == 0 && memcmp(p, equipName, sizeof(equipName)) == 0) { name = p + 1; ++names; }
    });
    if (names != 1) return "the equip command";
    const Pattern send("48 8D 15 ?? ?? ?? ?? 48 8B ?? 10 E8");
    uint8_t* callMenu = nullptr;
    bool same = true;
    ForEachSection(base, IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_CNT_CODE, [&](uint8_t* p, size_t size) {
        for (uint8_t* end = p + size - 16; size > 16 && p <= end; ++p) {
            if (*p != 0x48 || p[1] != 0x8D || Rip(p + 3) != name) continue;
            if (!send.Matches(p)) { same = false; continue; }
            uint8_t* target = Rip(p + 12);
            same = same && (!callMenu || callMenu == target);
            callMenu = target;
            places.equip.push_back(p + 11);
        }
    });
    if (!same || !callMenu || !InsideImage(base, callMenu) ||
        !Pattern("40 57 48 83 EC 40 48 C7 44 24 20 FE FF FF FF 48 89 5C 24 50 48 89 74 24 60 48 8B DA 48 8B F9").Matches(callMenu))
        return "the equip command";

    places.event = menuEvent + 0x27;
    g_callMovie = reinterpret_cast<decltype(g_callMovie)>(callMovie);
    g_callObject = reinterpret_cast<decltype(g_callObject)>(callObject);
    g_callMenu = reinterpret_cast<decltype(g_callMenu)>(callMenu);
    g_getMember = reinterpret_cast<decltype(g_getMember)>(getMember);
    g_release = reinterpret_cast<decltype(g_release)>(release);
    return nullptr;
}

bool Install(const Places& places) {
    CallHook event{ places.event, reinterpret_cast<void*>(&HookEvent) };
    CallHook equip{ places.equip[0], reinterpret_cast<void*>(&HookAttemptEquip) };
    if (!event.Prepare() || !equip.Prepare()) return false;
    DWORD old;
    if (!VirtualProtect(event.call, 6, PAGE_EXECUTE_READWRITE, &old)) return false;
    event.call[0] = 0xE8;  // a direct call is one byte shorter, so one "do nothing" follows it
    event.call[5] = 0x90;
    memcpy(event.call + 1, &event.rel, 4);
    VirtualProtect(event.call, 6, old, &old);
    FlushInstructionCache(GetCurrentProcess(), event.call, 6);
    uint8_t* const jump = equip.call + 5 + equip.rel;
    for (uint8_t* call : places.equip) {
        CallHook one{ call, equip.hook };
        one.rel = static_cast<int32_t>(jump - (call + 5));
        if (!one.Apply()) return false;
    }
    return true;
}

void Start(uint8_t* base) {
    Places places;
    if (const char* missing = FindGame(base, places))
        Log("DISABLED: this game version is not recognised, or another mod changed the same code (%s)", missing);
    else if (!Install(places)) Log("DISABLED: could not change the menus");
    else Log("ACTIVE: a click picks the row under the cursor");
}

}  // namespace mousefix
