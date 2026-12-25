// Lists up to six items under the name of the container or dead body you are looking at, most valuable first.
//
// The game asks for the text under the crosshair once, when you look at something. The lines are added to that text on
// its way to the screen. Random loot is decided when a place loads, not when you open something, so the list is what you
// will find. Everything is only read: no item, container or save is changed.
#pragma once
#include "find.h"
#include "patterns.inc"
#include <string>

namespace preview {

constexpr Logger Log{ "ContainerPreview" };

struct Extra;
struct Extras { Extra* extra; Extras* next; };
struct Stack { void* item; Extras* extras; int32_t count; };
struct Stacks { Stack* stack; Stacks* next; };
struct Inventory { Stacks* first; };                                   // what changed since the game made it
struct Given { int32_t count; void* item; };                           // what the game's data puts in it
struct Contents { void* unused; Given** given; uint32_t count; };
struct GameText { const char* text; uint16_t length, capacity; };
struct Lock { uint8_t unknown[0x10]; uint8_t flags; };

struct Game {
    Inventory*(__fastcall* inventory)(void* ref);  // null if nothing has changed
    Contents*(__fastcall* contents)(void* ref);
    int(__fastcall* nameLength)(void* item);
    const char*(__fastcall* name)(Stack* stack);
    void*(__fastcall* customName)(Extra* extra);   // null if it has none
    bool(__fastcall* isRandomLoot)(Extra* extra);  // it came from a random list
    int32_t(__fastcall* value)(Stack* stack);
    uint8_t*(__fastcall* ownLock)(void* ref);
    Lock*(__fastcall* otherLock)(void* ref);       // such as the one of a door's other side
    void(__fastcall* setText)(GameText* text, const char* to, uint32_t length);
} g_game{};

constexpr size_t kBase = 0x40, kType = 0x1A, kGetText = 0x260 / 8, kIsDead = 0x4C8 / 8, kIsPlayable = 0xC8 / 8;
constexpr uint8_t kContainer = 0x1C, kPerson = 0x2B, kActor = 0x3E;
constexpr uint8_t kLight = 0x1F, kWeapon = 0x29, kAmmo = 0x2A, kRandomLoot = 0x35;
constexpr size_t kLines = 6;
constexpr const char* kOpen = "<font size='16'>";  // where the list begins
bool g_dots = false;                              // in front of each item, if there is no background behind them

struct Line { std::string name; int32_t count; int64_t worth; };

template <class R, class... A> R Ask(void* object, size_t slot, A... args) {
    return reinterpret_cast<R(__fastcall*)(void*, A...)>(At<void**>(object, 0)[slot])(object, args...);
}

bool IsLocked(void* ref) {  // as the game decides between "Search" and "Unlock"
    uint8_t* own = g_game.ownLock(ref);
    Lock* lock = own ? At<Lock*>(own, 0x10) : g_game.otherLock(ref);
    return lock && (lock->flags & 1);
}

bool IsShown(void* item) {  // the game leaves the same things out when it counts what is inside
    if (g_game.nameLength(item) == 0) return false;
    switch (At<uint8_t>(item, kType)) {
        case kLight: return (At<uint32_t>(item, 0xEC) & 2) != 0;  // can be carried
        case kWeapon: return !(At<uint8_t>(item, 0x19E) & 0x80);
        case kAmmo: return !(At<uint8_t>(item, 0x118) & 2);
        default: return Ask<bool>(item, kIsPlayable);
    }
}

// The game's naming function stores a new name such as "Iron Sword (Fine)" with the item. To leave the item alone, it
// only gets to see what is special about it if there is a name already.
std::string NameOf(const Stack& stack) {
    Stack plain{ stack.item, nullptr, stack.count };
    Stack own = stack;
    const bool custom = stack.extras && stack.extras->extra && g_game.customName(stack.extras->extra);
    const char* name = g_game.name(custom ? &own : &plain);
    std::string safe;
    for (const char* c = name ? name : ""; *c; ++c) {  // the text on the screen is HTML
        if (*c == '<') safe += "&lt;";
        else if (*c == '&') safe += "&amp;";
        else safe += *c;
    }
    return safe;
}

// The most valuable lines first. `kinds` is how many there are altogether. False if it cannot be known yet.
bool Look(void* ref, std::vector<Line>& lines, int& kinds) {
    Contents* contents = g_game.contents(ref);
    if (!contents) return false;
    Inventory* inventory = g_game.inventory(ref);
    std::vector<Stack> stacks;
    if (inventory)
        for (Stacks* s = inventory->first; s; s = s->next)
            if (s->stack && s->stack->item) stacks.push_back(*s->stack);
    for (uint32_t i = 0; i < contents->count; ++i) {
        const Given* given = contents->given[i];
        if (!given || !given->item) continue;
        if (At<uint8_t>(given->item, kType) == kRandomLoot) {
            if (!inventory) return false;  // not decided yet
            continue;
        }
        size_t k = 0;
        while (k < stacks.size() && stacks[k].item != given->item) ++k;
        // Random loot of the same kind replaces the fixed amount, as in the container window and for "(Empty)": some
        // chests have 20 gold in the game's data besides random gold, and then nobody gets those 20.
        if (k < stacks.size() && stacks[k].extras && stacks[k].extras->extra && g_game.isRandomLoot(stacks[k].extras->extra)) continue;
        if (k == stacks.size()) stacks.push_back({ given->item, nullptr, 0 });
        stacks[k].count += abs(given->count);
    }
    kinds = 0;
    struct Found { size_t stack; int64_t worth; };
    std::vector<Found> found;
    for (size_t i = 0; i < stacks.size(); ++i) {
        if (stacks[i].count <= 0 || !IsShown(stacks[i].item)) continue;
        found.push_back({ i, static_cast<int64_t>(g_game.value(&stacks[i])) * stacks[i].count });
    }
    kinds = static_cast<int>(found.size());
    std::stable_sort(found.begin(), found.end(), [](const Found& a, const Found& b) { return a.worth > b.worth; });
    for (size_t i = 0; i < found.size() && i < kLines; ++i) {
        const Stack& stack = stacks[found[i].stack];
        lines.push_back({ NameOf(stack), stack.count, found[i].worth });
    }
    return true;
}

bool CanLook(void* base, void* ref) {
    const uint8_t type = At<uint8_t>(base, kType);
    if (type == kContainer) return !IsLocked(ref);
    return type == kPerson && At<uint8_t>(ref, kType) == kActor && Ask<bool>(ref, kIsDead, true);
}

bool __fastcall HookGetText(void* base, void* ref, GameText* out, uint64_t last) {
    const bool shown = Ask<bool>(base, kGetText, ref, out, last);
    if (!shown || !ref || !out || !out->text || !*out->text || !CanLook(base, ref)) return shown;
    std::vector<Line> lines;
    int kinds = 0;
    if (!Look(ref, lines, kinds) || lines.empty()) return shown;  // the game itself writes "(Empty)"
    std::string text = std::string(out->text) + kOpen;
    for (const Line& line : lines) {
        text += (g_dots ? "\n\xE2\x80\xA2 " : "\n") + line.name;
        if (line.count > 1) text += " (" + std::to_string(line.count) + ")";
    }
    if (kinds > static_cast<int>(lines.size())) text += "\n+ " + std::to_string(kinds - lines.size()) + " more";
    text += "</font>";
    g_game.setText(out, text.c_str(), 0);
    return shown;
}

// Null on success, otherwise what was not found. `call` is where the game asks for the text under the crosshair.
const char* FindGame(uint8_t* base, uint8_t*& call) {
    uint8_t* crosshair = FindCode(base, "48 85 C0 0F 84 ?? ?? ?? ?? 48 8B 4B 40 48 8B 01 41 B1 01 4C 8D 45 D8 48 8B D3 FF 90 60 02 00 00 84 C0 0F 84");
    if (!crosshair) return "the text under the crosshair";
    call = crosshair + 0x1A;

    uint8_t* text = FindCode(base, "48 8B C4 48 89 48 08 57 48 81 EC 60 01 00 00 48 89 58 10 48 8B CA 48 89 68 18 49 8B F8 4C 89 68 E8 48 8B DA "
        "4C 89 70 E0 4C 89 78 D8 E8 ?? ?? ?? ?? 48 8B CB 48 85 C0 74 0B E8 ?? ?? ?? ?? 48 8B 40 10 EB 05 E8 ?? ?? ?? ?? "
        "48 89 B4 24 88 01 00 00 48 85 C0 74 0B F6 40 10 01 74 05 40 B6 01 EB 03 40 32 F6");
    if (!text) return "the lock of a container";
    g_game.ownLock = reinterpret_cast<decltype(g_game.ownLock)>(Rip(text + 0x2D));
    g_game.otherLock = reinterpret_cast<decltype(g_game.otherLock)>(Rip(text + 0x45));

    if (!FindCode(base, "48 8B 06 B2 01 48 8B CE FF 90 C8 04 00 00 84 C0 75 3D")) return "whether someone is dead";

    // "How many items are in it?", which the game asks to write "(Empty)".
    uint8_t* count = FindCode(base, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 48 8B 41 40 33 DB 41 0F B6 F0 8B FB 48 85 C0 74 1E 44 0F B6 48 1A "
        "41 80 F9 1C 74 0F 41 80 F9 2B 75 0D 48 8D B8 88 00 00 00 EB 04 48 8D 78 30 48 85 FF 0F 84 A3 00 00 00 84 D2 74 10 "
        "48 8B 05 ?? ?? ?? ?? 48 8B 80 B8 0D 00 00 EB 05 E8 ?? ?? ?? ?? 48 85 C0 74 1E 41 B0 01 40 0F B6 D6 48 8B C8 48 8B 5C 24 30 "
        "48 8B 74 24 38 48 83 C4 20 5F E9 ?? ?? ?? ??");
    if (!count) return "what is in a container";
    uint8_t* all = Rip(count + 0x7F);
    if (!InsideImage(base, all) || !Pattern("48 8B 49 08 48 85 C9 0F 84 ?? ?? ?? ?? E8 ?? ?? ?? ??").Matches(all + 0x36) ||
        !Pattern("48 8B 4B 08 E8 ?? ?? ?? ?? 85 C0 0F 84 ?? ?? ?? ?? 48 8B 4B 08 0F B6 51 1A 83 EA 1F 74 4F 83 EA 0A 74 30 83 EA 01 74 12 "
            "48 8B 01 FF 90 C8 00 00 00 84 C0 75 48 E9 ?? ?? ?? ?? 0F B6 81 18 01 00 00 D0 E8 F6 D0 A8 01 48 8B C6 48 0F 45 C3 48 8B D8 EB 2A "
            "0F B6 81 9E 01 00 00 C0 E8 07 F6 D0 A8 01 48 8B C6 48 0F 45 C3 48 8B D8 EB 10 8B 81 EC 00 00 00 D1 E8 A8 01 0F 84").Matches(all + 0xD0) ||
        !Pattern("48 8B 46 08 48 85 C0 74 11 48 8B 08 48 85 C9 74 09 E8 ?? ?? ?? ?? 84 C0 75 3D").Matches(all + 0x2EE))
        return "which items are shown";
    g_game.inventory = reinterpret_cast<decltype(g_game.inventory)>(Rip(count + 0x5C));
    g_game.contents = reinterpret_cast<decltype(g_game.contents)>(Rip(all + 0x44));
    g_game.nameLength = reinterpret_cast<decltype(g_game.nameLength)>(Rip(all + 0xD5));
    g_game.isRandomLoot = reinterpret_cast<decltype(g_game.isRandomLoot)>(Rip(all + 0x300));
    if (!InsideImage(base, reinterpret_cast<uint8_t*>(g_game.inventory)) || !InsideImage(base, reinterpret_cast<uint8_t*>(g_game.contents)) ||
        !Pattern("48 8B 41 40 48 85 C0 74 1A 0F B6 48 1A 80 F9 1C 74 0C 80 F9 2B 75 0C 48 05 88 00 00 00 C3 48 83 C0 30 C3").Matches(reinterpret_cast<uint8_t*>(g_game.contents)) ||
        !Pattern("48 85 C9 74 0A 48 83 C1 70 0F 85 ?? ?? ?? ?? 33 C0 C3").Matches(reinterpret_cast<uint8_t*>(g_game.inventory))) return "the list of items";

    uint8_t* name = FindCode(base, "48 89 5C 24 10 48 89 74 24 18 57 48 83 EC 30 33 F6 0F 29 74 24 20 F3 0F 10 35 ?? ?? ?? ?? 48 8B F9 48 8B 49 08 8B DE "
        "48 85 C9 0F 84 BD 00 00 00 48 39 59 08 75 09 48 39 19 0F 84 AE 00 00 00 48 8B 09 E8 ?? ?? ?? ??");
    if (!name) return "the names of items";
    g_game.name = reinterpret_cast<decltype(g_game.name)>(name);
    g_game.customName = reinterpret_cast<decltype(g_game.customName)>(Rip(name + 0x43));

    g_game.value = reinterpret_cast<decltype(g_game.value)>(FindCode(base, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 48 83 EC 40 "
        "48 8B 79 08 33 ED 4C 8B 31 0F 29 7C 24 20 48 85 FF 74 05 48 8B 3F EB 03 48 8B FD 48 8B D7 0F 29 74 24 30 49 8B CE E8 ?? ?? ?? ?? "
        "48 8B F0 48 85 FF 74 19 48 8B CF E8"));
    if (!g_game.value) return "what items are worth";
    g_game.setText = reinterpret_cast<decltype(g_game.setText)>(FindCode(base, kPatternSetText));
    return g_game.setText ? nullptr : "changing a text";
}

bool Install(uint8_t* call) {
    CallHook hook{ call, reinterpret_cast<void*>(&HookGetText) };
    if (!hook.Prepare()) return false;
    uint8_t code[6] = { 0xE8, 0, 0, 0, 0, 0x90 };  // in place of "call [rax+260h]", which is one byte longer
    memcpy(code + 1, &hook.rel, 4);
    return WriteCode(call, code, sizeof(code));
}

bool Start(uint8_t* base) {
    uint8_t* call = nullptr;
    if (const char* missing = FindGame(base, call)) Log("DISABLED: not recognised in this game version, or changed by another mod: %s", missing);
    else if (!Install(call)) Log("DISABLED: could not change the game's code");
    else {
        Log("ACTIVE: containers and bodies show up to %d items when you look at them", static_cast<int>(kLines));
        return true;
    }
    return false;
}

}  // namespace preview
