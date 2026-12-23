// A mouse button no longer stays "pressed" in a menu when another menu opens on top of it.
//
// A menu learns about a button being pressed and let go through two events. If something opens in between, such as a
// message box, the second event goes to the new menu only. The old one then thinks the button is still down, and does
// not react to the next click. So the menu that saw the button go down now always hears about it being let go too. It is told that this happened
// outside its window, so that it never counts as a click there.
#pragma once
#include "menuevents.h"

namespace stuckbuttons {

constexpr Logger Log{ "StuckMouseFix" };

constexpr size_t kMenus = 0x110, kMenuCount = 0x120, kMovie = 0x10;  // the open menus, and the player of each
constexpr uint32_t kMouseMove = 1, kButtons = 3;
constexpr float kOutside = -10000.0f;

struct MouseEvent { uint32_t type; float x, y, wheel; uint32_t button, mouse; };

uint8_t** g_ui = nullptr;
struct Down { void* movie; float x, y; };
Down g_down[kButtons] = {};  // the menu that last saw each button go down, and where

bool IsOpen(void* movie) {
    uint8_t* ui = *g_ui;
    void** menus = ui ? At<void**>(ui, kMenus) : nullptr;
    for (uint32_t i = 0; menus && i < At<uint32_t>(ui, kMenuCount); ++i)
        if (menus[i] && At<void*>(menus[i], kMovie) == movie) return true;
    return false;
}

void AfterEvent(void* movie, uint32_t* any) {
    if (*any != menuevents::kMouseDown && *any != menuevents::kMouseUp) return;
    MouseEvent event = *reinterpret_cast<MouseEvent*>(any);
    if (event.button >= kButtons) return;
    Down& down = g_down[event.button];
    if (event.type == menuevents::kMouseDown) { down = { movie, event.x, event.y }; return; }
    const Down waiting = down;
    down = {};
    if (!waiting.movie || waiting.movie == movie || !IsOpen(waiting.movie)) return;
    event.x = event.y = kOutside;
    menuevents::Send(waiting.movie, reinterpret_cast<uint32_t*>(&event));
    MouseEvent back = { kMouseMove, waiting.x, waiting.y, 0, 0, event.mouse };  // the cursor is not really outside
    menuevents::Send(waiting.movie, reinterpret_cast<uint32_t*>(&back));
    static int logged = 0;
    if (logged < 100 && ++logged) Log("Let go of mouse button %u in the menu underneath", event.button);
}

bool FindGame(uint8_t* base, uint8_t*& place) {
    place = menuevents::FindGame(base);
    uint8_t* code = FindCode(base, "48 89 5C 24 08 57 48 83 EC 20 48 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 8B 0D ?? ?? ?? ?? 33 FF "
        "48 8B 1D ?? ?? ?? ?? 84 C0 0F 44 CF 39 3D");
    uint8_t* loop = FindCode(base,  // goes through all open menus
        "44 8B 85 20 01 00 00 32 DB 49 8B C7 45 85 C0 74 0A 48 8B 85 10 01 00 00 0F 1F 00 41 0B FE 45 85 C0 75 05 49 8B CF EB 0B "
        "48 8B 8D 10 01 00 00 4A 8D 0C C1 48 3B C1 74 17 84 DB 75 13 48 8B 08 83 E7 FE F6 41 1C 20");
    if (!place || !code || !loop) return false;
    uint8_t* const start = Rip(code + 18);  // the same function, so the menus are those of this object
    if (loop - start != 0xA5) return false;
    g_ui = reinterpret_cast<uint8_t**>(Rip(code + 13));
    return InsideImage(base, reinterpret_cast<uint8_t*>(g_ui));
}

bool Install(uint8_t* place) {
    if (!menuevents::Install(place)) return false;
    menuevents::g_after = &AfterEvent;
    return true;
}

void Start(uint8_t* base) {
    uint8_t* place;
    if (FindGame(base, place) && Install(place)) Log("ACTIVE: mouse buttons do not get stuck when a menu opens");
    else Log("DISABLED: this game version is not recognised, or another mod changed the same code");
}

}  // namespace stuckbuttons
