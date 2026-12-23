// Draws a dark background behind the list of ContainerPreview.
//
// The HUD is told about the text under the crosshair with one call, and about the name of a door with another. After
// either, the background is drawn anew with the menu's own drawing functions, below everything else in the HUD, or taken
// away. It is hidden and shown together with the text. No game file is changed.
#pragma once
#include "menuvalue.h"
#include "preview.h"

namespace previewback {

using preview::Log;
constexpr const char* kName = "ContainerPreviewBack";
constexpr const char* kPath = "_root.HUDMovieBaseInstance.ContainerPreviewBack.";
constexpr double kLowest = -16384;                   // the depth below everything a menu file contains
constexpr double kSide = 12, kTop = 3, kBottom = 6;  // space around the text
constexpr size_t kSetVariable = 0x80 / 8;            // of the menu player
int g_darkness = 50;                                 // percent

struct Places { uint8_t *crosshair = nullptr, *door = nullptr; };

MenuValue Number(double n) { MenuValue v{}; v.type = kNumber; v.number = n; return v; }
MenuValue Text(const char* s) { MenuValue v{}; v.type = kString; v.object = const_cast<char*>(s); return v; }

bool Run(const MenuValue& on, const char* name, std::initializer_list<MenuValue> args, MenuValue* result = nullptr) {
    return g_callObject(on.iface, on.object, result, name, args.begin(), args.size(), (on.type & kTypeMask) == kDisplayObject);
}
bool Set(const MenuValue& hud, const char* name, MenuValue value) {
    void* movie = At<void*>(hud.iface, 0);
    return reinterpret_cast<bool(__fastcall*)(void*, const char*, const MenuValue*, uint32_t)>(At<void**>(movie, 0)[kSetVariable])(
        movie, (std::string(kPath) + name).c_str(), &value, 0);
}

struct Box { double left, top, right, bottom; };

// Where the list is: the last lines, which are smaller than the name above them.
bool Measure(const ScriptValue& text, Box& box) {
    struct Row { double x, width, height, leading; };
    std::vector<Row> rows;
    const ScriptValue lines(text.value(), "numLines"), x(text.value(), "_x"), y(text.value(), "_y");
    if (!lines.is(kNumber) || lines.number() < 2 || lines.number() > 40 || !x.is(kNumber) || !y.is(kNumber)) return false;
    for (int i = 0; i < static_cast<int>(lines.number()); ++i) {
        ScriptValue line;
        if (!Run(text.value(), "getLineMetrics", { Number(i) }, line.out()) || !line.is(kObject)) return false;
        const auto get = [&](const char* name) { return ScriptValue(line.value(), name).number(); };
        rows.push_back({ get("x"), get("width"), get("height"), get("leading") });
    }
    size_t first = rows.size() - 1;
    while (first > 1 && rows[first - 1].height <= rows.back().height + 0.5) --first;
    double top = 2, left = 1e9, right = -1e9;  // text begins 2 below the edge of its field
    for (size_t i = 0; i < first; ++i) top += rows[i].height + rows[i].leading;
    double bottom = top;
    for (size_t i = first; i < rows.size(); ++i) {
        bottom += rows[i].height + (i + 1 < rows.size() ? rows[i].leading : 0);
        left = std::min(left, rows[i].x);
        right = std::max(right, rows[i].x + rows[i].width);
    }
    if (rows.back().height <= 0 || right <= left) return false;
    box = { x.number() + left - kSide, y.number() + top - kTop, x.number() + right + kSide, y.number() + bottom + kBottom };
    return true;
}

// A new, empty layer that the HUD hides and shows whenever it does so with the text.
bool Add(const MenuValue& hud, const ScriptValue& text) {
    const ScriptValue elements(hud, "HudElements");
    ScriptValue back;
    if (!elements.is(kArray) || !Run(hud, "createEmptyMovieClip", { Text(kName), Number(kLowest) }, back.out()) || !back.is(kDisplayObject)) return false;
    MenuValue yes{};
    yes.type = kBoolean;
    yes.boolean = true;
    for (const char* mode : { "All", "Favor", "StealthMode", "Swimming", "HorseMode", "WarHorseMode" })
        if (ScriptValue(text.value(), mode).boolean()) Set(hud, mode, yes);
    yes.boolean = ScriptValue(text.value(), "_visible").boolean();
    if (!ScriptValue(back.value(), "All").boolean() || !Set(hud, "_visible", yes) || !Run(elements.value(), "push", { back.value() })) {
        Run(back.value(), "removeMovieClip", {});
        return false;
    }
    return true;
}

bool Draw(const MenuValue& hud) {
    const ScriptValue text(hud, "RolloverText");
    Box b;
    if (!text.is(kDisplayObject) || !Measure(text, b)) return false;
    if (!ScriptValue(hud, kName).is(kDisplayObject) && !Add(hud, text)) return false;
    const ScriptValue back(hud, kName);
    const MenuValue& on = back.value();
    return Run(on, "clear", {}) && Run(on, "beginFill", { Number(0), Number(g_darkness) }) && Run(on, "moveTo", { Number(b.left), Number(b.top) }) &&
        Run(on, "lineTo", { Number(b.right), Number(b.top) }) && Run(on, "lineTo", { Number(b.right), Number(b.bottom) }) &&
        Run(on, "lineTo", { Number(b.left), Number(b.bottom) }) && Run(on, "lineTo", { Number(b.left), Number(b.top) }) && Run(on, "endFill", {});
}

// `args`: of SetCrosshairTarget(show, text, showButton, textOnly...) or SetLoadDoorInfo(show, door).
bool __fastcall HookTell(void* iface, void* object, MenuValue* result, const char* name, const MenuValue* args, size_t count, bool isDisplayObject) {
    const bool told = g_callObject(iface, object, result, name, args, count, isDisplayObject);
    if (preview::g_dots || !iface || !isDisplayObject || count < 2) return told;
    const auto yes = [&](size_t i) { return i < count && (args[i].type & kTypeMask) == kBoolean && args[i].boolean; };
    const char* text = (args[1].type & kTypeMask) == kString ? static_cast<const char*>(args[1].object) : nullptr;
    MenuValue hud{};
    hud.iface = iface;
    hud.type = kDisplayObject;
    hud.object = object;
    if (text && (yes(0) || yes(3)) && strstr(text, preview::kOpen)) {
        if (Draw(hud)) return told;
        preview::g_dots = true;  // from the next look on
        Log("No background: this HUD is not the original one. Each item has a dot instead");
    }
    const ScriptValue back(hud, kName);
    if (back.is(kDisplayObject)) Run(back.value(), "clear", {});
    return told;
}

// Null on success, otherwise what was not found.
const char* FindGame(uint8_t* base, Places& places) {
    uint8_t *call = FindCallObject(base), *get = FindGetMember(base), *release = FindRelease(base);
    if (!call || !get || !release) return "the menus' script functions";
    const auto find = [&](const char* pattern, const char* name) -> uint8_t* {
        uint8_t* at = FindCode(base, pattern);
        return at && strcmp(reinterpret_cast<const char*>(Rip(at + 0x29)), name) == 0 && Rip(at + 0x3C) == call ? at + 0x3B : nullptr;
    };
    places.crosshair = find("8B 86 80 00 00 00 24 8F 3C 08 0F 94 C0 88 44 24 30 48 C7 44 24 28 0A 00 00 00 48 8D 85 ?? ?? ?? ?? 48 89 44 24 20 "
        "4C 8D 0D ?? ?? ?? ?? 45 33 C0 48 8B 96 88 00 00 00 48 8B 4E 78 E8 ?? ?? ?? ?? 90 48 85 DB 74 1F", "SetCrosshairTarget");
    places.door = find("8B 86 80 00 00 00 24 8F 3C 08 0F 94 C0 88 44 24 30 48 C7 44 24 28 02 00 00 00 48 8D 85 30 02 00 00 48 89 44 24 20 "
        "4C 8D 0D ?? ?? ?? ?? 45 33 C0 48 8B 96 88 00 00 00 48 8B 4E 78 E8", "SetLoadDoorInfo");
    if (!places.crosshair || !places.door) return "how the HUD gets its text";
    g_callObject = reinterpret_cast<decltype(g_callObject)>(call);
    g_getMember = reinterpret_cast<decltype(g_getMember)>(get);
    g_release = reinterpret_cast<decltype(g_release)>(release);
    return nullptr;
}

bool Install(const Places& places) {
    CallHook crosshair{ places.crosshair, reinterpret_cast<void*>(&HookTell) }, door{ places.door, reinterpret_cast<void*>(&HookTell) };
    return crosshair.Prepare() && door.Prepare() && door.Apply() && crosshair.Apply();
}

void Start(uint8_t* base) {  // before the first list is made
    preview::g_dots = true;
    g_darkness = std::clamp(SettingInt(L"ContainerPreview", L"Background", 50), 0, 100);
    if (g_darkness == 0) return;
    Places places;
    if (const char* missing = FindGame(base, places)) Log("No background, each item has a dot instead: not recognised (%s)", missing);
    else if (!Install(places)) Log("No background, each item has a dot instead: could not change the game's code");
    else preview::g_dots = false;
}

}  // namespace previewback
