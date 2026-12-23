// Shift + the use button on a horse opens its inventory instead of getting on. While Shift is held, the prompt says
// "Store" instead of "Ride".
//
// It is the window the game's own scripts open to trade with someone, and it opens only where "Ride" would be the
// prompt: not for someone else's horse ("Steal"), not in the cases in which you could not get on. Summoned horses are
// left out, because they are gone after a while with everything they carry.
//
// Most horses, all that are for sale included, belong to the things the game puts back to how they were when you have
// not been in a place for some days, and that empties their inventory. Living horses keep their things here.
#pragma once
#include "horse.h"
#include "hotkey.h"
#include "patterns.inc"
#include <intrin.h>
#include <string>

namespace horsestorage {

constexpr Logger Log{ "HorseStorage" };
constexpr char kStore[] = "Store";  // not among the game's own words

struct GameText { const char* text; uint16_t length, capacity; };
constexpr size_t kType = 0x1A, kUse = 0x37, kGetText = 0x260 / 8, kResetInventory = 0x450 / 8, kResurrect = 0x558 / 8;
constexpr uint8_t kActor = 0x3E;
constexpr uint32_t kMount = 1 << 1;  // in horse::kFlags
constexpr int kTrade = 3;            // the kind of window

struct Game {
    bool(__fastcall* use)(void* base, void* ref, void* user, uint8_t unknown, void* item, int32_t count);
    bool(__fastcall* getText)(void* base, void* ref, GameText* out, uint64_t last);
    void(__fastcall* resetInventory)(void* actor, bool onlyLeveled);
    void(__fastcall* resurrect)(void* actor, bool resetInventory, bool attach);
    void **useSlot, **textSlot, **resetSlot, **resurrectSlot;
    void* firstVisit;                               // where the game resets who is in a place you enter for the first time
    void(__fastcall* updateMount)(void* actor);     // finds out whether it is a horse and sets kMount
    bool(__fastcall* canRide)(void* rider, void* horse);
    bool(__fastcall* wouldSteal)(void* ref);
    const char** ride;                              // the game's word
    void(__fastcall* setText)(GameText* text, const char* to, uint32_t length);
    void(__fastcall* openWindow)(void* ref, int kind);
} g_game{};

bool(*g_shiftDown)() = &hotkey::ShiftDown;
bool g_ridable = false;  // whether the last text was one that changes with Shift

bool IsLivingHorse(void* ref) {
    if (!ref || At<uint8_t>(ref, kType) != kActor) return false;
    g_game.updateMount(ref);  // as the game does before it looks
    const auto flags = At<uint32_t>(ref, horse::kFlags);
    return (flags & kMount) && !(flags & horse::kSummoned) && horse::Life(ref) == horse::kAlive;
}

bool __fastcall HookUse(void* base, void* ref, void* user, uint8_t unknown, void* item, int32_t count) {
    if (user && user == *horse::g_player && g_shiftDown() && IsLivingHorse(ref) && g_game.canRide(user, ref) && !g_game.wouldSteal(ref)) {
        g_game.openWindow(ref, kTrade);
        if (static bool told = false; !told) {
            told = true;
            Log("First use: opened a horse's inventory");
        }
        return false;  // only after "true" does the game go on to get on the horse
    }
    return g_game.use(base, ref, user, unknown, item, count);
}

bool __fastcall HookGetText(void* base, void* ref, GameText* out, uint64_t last) {
    g_ridable = false;
    const bool shown = g_game.getText(base, ref, out, last);
    const char* ride = *g_game.ride;
    if (!shown || !out || !out->text || !ride || !*ride || !IsLivingHorse(ref)) return shown;
    const std::string text = out->text;
    const size_t length = strlen(ride);
    if (text.compare(0, length, ride) != 0 || text[length] != '\n') return shown;
    g_ridable = true;
    if (g_shiftDown()) g_game.setText(out, (kStore + text.substr(length)).c_str(), 0);
    return shown;
}

void __fastcall OnUpdate(void* player) {  // the prompt changes when Shift goes down or up
    static bool wasDown = false;
    const bool down = g_shiftDown();
    if (down != wasDown && g_ridable) At<uint8_t>(player, player::kPlayerFlags) |= player::kUpdateCrosshair;
    wasDown = down;
}

// ---------------------------------------------------------------- keeping what is stored

void Kept() {
    if (static bool told = false; !told) {
        told = true;
        Log("Kept a horse's inventory where the game would have emptied it");
    }
}

// How the game puts living and dead characters back. A horse that died starts anew, as always.
void __fastcall HookResurrect(void* actor, bool resetInventory, bool attach) {
    if (resetInventory && IsLivingHorse(actor)) {
        resetInventory = false;
        Kept();
    }
    g_game.resurrect(actor, resetInventory, attach);
}

// Your horse can be with you when you enter a place for the first time. Other resets, as when a save is loaded, must happen.
void __fastcall HookResetInventory(void* actor, bool onlyLeveled) {
    if (_ReturnAddress() == g_game.firstVisit && IsLivingHorse(actor) && actor == horse::Last()) return Kept();
    g_game.resetInventory(actor, onlyLeveled);
}

// ---------------------------------------------------------------- finding the code

// Null on success, otherwise what was not found.
const char* FindGame(uint8_t* base) {
    Game g{};
    const auto set = [&](auto& function, uint8_t* address) {
        function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(address);
        return InsideImage(base, address);
    };
    if (!horse::Find(base)) return "your horse";

    void** people = FindFunctionTable(base, ".?AVTESNPC@@");
    uint8_t* use = FindCode(base, "40 55 56 57 41 54 41 55 41 56 41 57 48 81 EC 90 01 00 00 48 C7 44 24 70 FE FF FF FF 48 89 9C 24 D0 01 00 00 "
        "4C 8B FA 4C 8B E9 33 DB 44 8B F3 4D 85 C0 74 09 41 80 78 1A 3E 4D 0F 44 F0 4D 85 FF 0F 84");
    uint8_t* text = FindCode(base, kPatternPersonText);
    if (!people || !use || !text || !player::SlotIs(base, people, kUse, use) || !player::SlotIs(base, people, kGetText, text))
        return "using a person or animal";
    // After the use function: test al,al / je (done) / ... / get on if it is a horse.
    uint8_t* after = FindCode(base, "4C 8B C7 48 8B D6 FF 90 B8 01 00 00 84 C0 74 5B 45 33 ED 48 85 FF 74 3B 41 8B CD 80 7F 1A 3E 48 0F 44 CF 48 85 C9 "
        "74 2B 44 88 6C 24 20 44 8B CB 4D 8B C7 48 8B D6 E8");
    if (!after) return "getting on a horse";

    uint8_t* prompt = text + 0x28E;
    if (!Pattern("48 8B CE E8 ?? ?? ?? ?? 48 8B D6 48 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 84 C0 74 1B 48 8B CE E8 ?? ?? ?? ?? "
            "48 8B 1D ?? ?? ?? ?? 84 C0 48 0F 45 1D ?? ?? ?? ?? EB").Matches(prompt) ||
        !set(g.updateMount, Rip(prompt + 0x4)) || reinterpret_cast<void**>(Rip(prompt + 0xE)) != horse::g_player ||
        !set(g.canRide, Rip(prompt + 0x13)) || !set(g.wouldSteal, Rip(prompt + 0x1F)) || !set(g.ride, Rip(prompt + 0x26)) ||
        !Pattern("48 89 5C 24 08 57 48 83 EC 30 0F 29 74 24 20 48 8B DA 48 8B F9 48 85 D2").Matches(reinterpret_cast<uint8_t*>(g.canRide)) ||
        !Pattern("48 89 5C 24 08 57 48 83 EC 20 48 8B D9 E8").Matches(reinterpret_cast<uint8_t*>(g.updateMount))) return "the prompt";
    // Each word is followed by the name of its setting.
    const auto* name = reinterpret_cast<const uint8_t*>(g.ride[1]);
    if (!InsideImage(base, name) || strcmp(g.ride[1], "sRide") != 0) return "the word \"Ride\"";
    if (!set(g.setText, FindCode(base, kPatternSetText))) return "changing the prompt";
    if (!FindCode(base, kPatternUpdateCrosshair)) return "the text under the crosshair";
    if (!set(g.openWindow, FindCode(base, "40 56 57 41 56 48 83 EC 30 48 C7 44 24 20 FE FF FF FF 48 89 5C 24 50 48 89 6C 24 58 8B EA 48 8B F9 "
            "48 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 84 C0 0F 85 CB 00 00 00"))) return "opening the container window";

    void** characters = FindFunctionTable(base, ".?AVCharacter@@");
    uint8_t* resurrect = FindCode(base, "48 8B C4 56 57 41 56 48 81 EC B0 00 00 00 48 C7 44 24 30 FE FF FF FF 48 89 58 08 48 89 68 10 0F 29 70 D8 "
        "0F B6 EA 48 8B F9 E8 ?? ?? ?? ?? 84 C0 0F 85 88 03 00 00");
    uint8_t* reset = FindCode(base, "48 89 5C 24 18 57 48 83 EC 30 48 8B D9 0F B6 FA 48 8B 89 F8 00 00 00 48 85 C9 74 15 80 B9 37 01 00 00 01 77 0C "
        "BA 01 00 00 00 E8 ?? ?? ?? ?? EB 0D 41 B0 01 33 D2");
    uint8_t* visit = FindCode(base, "48 8B CE E8 ?? ?? ?? ?? 84 C0 75 50 BA FF FF FF FF 48 8B CE E8 ?? ?? ?? ?? 48 8B 1E 48 8B CE E8 ?? ?? ?? ?? "
        "84 C0 0F 94 C2 48 8B CE FF 93 50 04 00 00 EB 28");
    if (!characters || !resurrect || !reset || !visit || !player::SlotIs(base, characters, kResurrect, resurrect) ||
        !player::SlotIs(base, characters, kResetInventory, reset)) return "how horses lose their things";

    g.firstVisit = visit + 0x32;
    g.useSlot = &people[kUse];
    g.textSlot = &people[kGetText];
    g.resurrectSlot = &characters[kResurrect];
    g.resetSlot = &characters[kResetInventory];
    g.use = reinterpret_cast<decltype(g.use)>(*g.useSlot);
    g.getText = reinterpret_cast<decltype(g.getText)>(*g.textSlot);
    g.resurrect = reinterpret_cast<decltype(g.resurrect)>(*g.resurrectSlot);
    g.resetInventory = reinterpret_cast<decltype(g.resetInventory)>(*g.resetSlot);
    g_game = g;
    return nullptr;
}

bool Install(uint8_t* base) {  // the inventory opens only once the things in it are safe
    return player::OnUpdate(base, &OnUpdate) && SwapSlot(g_game.resurrectSlot, reinterpret_cast<void*>(&HookResurrect)) &&
        SwapSlot(g_game.resetSlot, reinterpret_cast<void*>(&HookResetInventory)) && SwapSlot(g_game.textSlot, reinterpret_cast<void*>(&HookGetText)) &&
        SwapSlot(g_game.useSlot, reinterpret_cast<void*>(&HookUse));
}

void Start(uint8_t* base) {
    if (const char* missing = FindGame(base)) return Log("DISABLED: not recognised in this game version, or changed by another mod: %s", missing);
    if (!Install(base)) return Log("DISABLED: could not change the game's code");
    Log("ACTIVE: hold Shift and press the use button to open your horse's inventory");
}

}  // namespace horsestorage
