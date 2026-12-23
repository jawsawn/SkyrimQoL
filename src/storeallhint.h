// Shows "[V] Store All" next to the container menu's own key hints, while the StoreAll key would work.
//
// The menu's bottom bar holds four hint buttons and lays out however many there are. Once per frame,
// after the menu's own update, one more is added with the menu's own script functions the first time it
// is needed, and then shown or hidden. No game file is changed.
#pragma once
#include "storeall.h"

namespace storeallhint {

constexpr const char* kHint = "StoreAllHint";
constexpr size_t kAdvance = 5;     // place of the per-frame update in the menu's function table
constexpr int kOwnDepth = 9000;    // above everything else in the bar

void(__fastcall* g_advance)(void* menu, float seconds, uint32_t time);
void** g_slot;
double g_index;                    // the hint's place in the bar's list of buttons
bool g_failed;

MenuValue Number(double n) { MenuValue v{}; v.type = kNumber; v.number = n; return v; }
MenuValue Text(const char* s) { MenuValue v{}; v.type = kString; v.object = const_cast<char*>(s); return v; }

bool Run(const ScriptValue& on, const char* name, std::initializer_list<MenuValue> args, MenuValue* result = nullptr) {
    const MenuValue& v = on.value();
    return g_callObject(v.iface, v.object, result, name, args.begin(), args.size(), on.is(kDisplayObject));
}

// True when the StoreAll key would store the open tab, and the menu shows its own "Store" hint.
bool Wanted(const MenuValue& itemsList, const ScriptValue& bar) {
    if (*storeall::g_game.containerMode != 0 || !storeall::OpenTab(itemsList)) return false;
    const ScriptValue platform(itemsList, "iPlatform");  // 0 and 7 are mouse and keyboard
    if (!platform.is(kNumber) || (platform.number() != 0 && platform.number() != 7)) return false;
    const ScriptValue store(bar.value(), "Button2");
    return ScriptValue(store.value(), "_visible").boolean();
}

// Adds the hint, still hidden: a new button shows a placeholder text until its first frame has passed.
bool Add(const ScriptValue& bar, const MenuValue& itemsList) {
    const ScriptValue last(bar.value(), "Button3"), more(bar.value(), "Button4"), buttons(bar.value(), "Buttons");
    if (!last.is(kDisplayObject) || !more.is(0) || !buttons.is(kArray)) return false;  // not the original menu
    ScriptValue hint, count;
    if (!Run(last, "duplicateMovieClip", { Text(kHint), Number(kOwnDepth) }, hint.out()) || !hint.is(kDisplayObject)) return false;
    const char key[] = { static_cast<char>(storeall::g_key), 0 };
    MenuValue no{};
    no.type = kBoolean;
    const ScriptValue platform(itemsList, "iPlatform");
    // The second call draws the key's picture. The bar needs its width to place the hint.
    if (!Run(hint, "__set__PCArt", { Text(key) }) || !Run(hint, "SetPlatform", { platform.value(), no }) ||
        !Run(buttons, "push", { hint.value() }, count.out()) || !count.is(kNumber)) {
        Run(hint, "removeMovieClip", {});
        return false;
    }
    g_index = count.number() - 1;
    return Run(bar, "SetButtonText", { Text(""), Number(g_index) });
}

void Update(void* menu) {
    if (g_failed) return;
    void* list = At<void*>(menu, storeall::kMenuItemList);
    if (!list) return;
    const auto& itemsList = At<MenuValue>(list, storeall::kListObject);
    const ScriptValue holder(itemsList, "_parent"), lists(holder.value(), "_parent"), whole(lists.value(), "_parent");
    const ScriptValue bar(whole.value(), "BottomBar_mc");
    if (!bar.is(kDisplayObject)) return;
    const bool wanted = Wanted(itemsList, bar);
    const ScriptValue hint(bar.value(), kHint);
    if (!hint.is(kDisplayObject)) {
        if (!wanted) return;
        g_failed = !Add(bar, itemsList);
        if (g_failed) storeall::Log("No key hint: the container menu is not the original one");
        return;
    }
    if (ScriptValue(hint.value(), "_visible").boolean() != wanted)
        Run(bar, "SetButtonText", { Text(wanted ? "Store All" : ""), Number(g_index) });
}

void __fastcall HookAdvance(void* menu, float seconds, uint32_t time) {
    g_advance(menu, seconds, time);
    Update(menu);
}

// Needs StoreAll to be found already. Returns null, or what could not be recognised.
const char* FindGame(uint8_t* base) {
    uint8_t* call = FindCallObject(base);
    if (!call) return "the menus' script functions";
    void** table = FindFunctionTable(base, ".?AVContainerMenu@@");
    if (!table || !Pattern("40 53 48 83 EC 50 48 C7 44 24 20 FE FF FF FF 0F 29 74 24 40 0F 28 F1 48 8B D9 48 8B 49 10 48 85 C9 74 71")
        .Matches(static_cast<uint8_t*>(table[kAdvance]))) return "the container menu's update";
    g_callObject = reinterpret_cast<decltype(g_callObject)>(call);
    g_advance = reinterpret_cast<decltype(g_advance)>(table[kAdvance]);
    g_slot = &table[kAdvance];
    return nullptr;
}

void Start(uint8_t* base) {
    if (const char* missing = FindGame(base)) storeall::Log("No key hint in the menu: not recognised (%s)", missing);
    else if (!SwapSlot(g_slot, reinterpret_cast<void*>(&HookAdvance))) storeall::Log("No key hint in the menu: could not change it");
}

}  // namespace storeallhint
