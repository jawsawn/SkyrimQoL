// Lets you wear two rings.
//
// Before you put something on, the game looks for things you wear on the same part of the body and takes them off.
// This makes it skip that for a second ring. Everything else is the game's own: both rings are marked as worn, both
// enchantments work, and both are saved. Only the ring you put on last is visible, as there is one place for a ring.
//
// The game ends enchantments by the kind of item they came from. With two rings of the same kind, such as two gold
// rings, taking off one would end the enchantment of the other too. So a second ring of the same kind replaces the first.
#pragma once
#include "horse.h"

namespace tworings {

constexpr Logger Log{ "TwoRings" };
constexpr size_t kType = 0x1A, kBodyParts = 0x1B8;  // of an item
constexpr uint8_t kArmor = 0x1A;
constexpr uint32_t kRing = 1 << 6;

struct Extra;  // what is special about one of your items: that it is worn, its enchantment, ...
struct Extras { Extra* extra; Extras* next; };
struct Stack { void* item; Extras* extras; int32_t count; };
struct Stacks { Stack* stack; Stacks* next; };
struct Worn { void* item; Extra* extra; };

using WearFn = bool(__fastcall*)(void* actor, void* item, uint32_t count, Extra* extra, bool force, bool b, bool left);
WearFn g_wear = nullptr;
bool(__fastcall* g_covers)(void* bodyParts, int part) = nullptr;
Stacks**(__fastcall* g_inventory)(void* actor) = nullptr;
bool(__fastcall* g_isWorn)(Extra* extra, bool eitherHand, bool left) = nullptr;
bool(__fastcall* g_isLocked)(Extra* extra) = nullptr;  // cannot be taken off, like the Cursed Ring of Hircine
bool(__fastcall* g_takeOff)(void* manager, void* actor, void* item, Extra* extra, uint32_t count, void* slot, bool queue, bool force,
    bool sound, bool now, void* forSlot) = nullptr;
void** g_manager = nullptr;

thread_local bool g_alongside = false;  // the item being put on is a ring that may join the one already worn
void* g_newest = nullptr;               // the last ring put on

// Nothing but a ring: other mods have clothes that also cover this place.
bool IsRing(void* item) { return item && At<uint8_t>(item, kType) == kArmor && At<uint32_t>(item, kBodyParts) == kRing; }

std::vector<Worn> WornRings(void* actor) {
    std::vector<Worn> rings;
    Stacks** inventory = g_inventory(actor);
    for (Stacks* s = inventory ? *inventory : nullptr; s && s->stack; s = s->next) {
        if (!IsRing(s->stack->item)) continue;
        for (Extras* e = s->stack->extras; e; e = e->next)
            if (e->extra && g_isWorn(e->extra, true, false)) rings.push_back({ s->stack->item, e->extra });
    }
    return rings;
}

// The ring that has to come off before this one can go on, if any.
const Worn* InTheWay(const std::vector<Worn>& rings, void* item) {
    for (const Worn& r : rings) if (r.item == item) return &r;
    if (rings.size() < 2) return nullptr;
    for (const Worn& r : rings) if (r.item != g_newest && !g_isLocked(r.extra)) return &r;
    for (const Worn& r : rings) if (!g_isLocked(r.extra)) return &r;
    return &rings[0];
}

bool __fastcall HookWear(void* actor, void* item, uint32_t count, Extra* extra, bool force, bool b, bool left) {
    if (actor != *horse::g_player || !IsRing(item)) return g_wear(actor, item, count, extra, force, b, left);
    std::vector<Worn> rings = WornRings(actor);
    while (const Worn* old = InTheWay(rings, item)) {
        if (g_isLocked(old->extra)) return false;
        g_takeOff(*g_manager, actor, old->item, old->extra, 1, nullptr, false, false, true, false, nullptr);
        const size_t before = rings.size();
        rings = WornRings(actor);
        if (rings.size() >= before) return false;  // it did not come off
    }
    g_alongside = true;
    const bool worn = g_wear(actor, item, count, extra, force, b, left);
    g_alongside = false;
    if (worn) {
        g_newest = item;
        if (static bool told = false; !told && !rings.empty()) {
            told = true;
            Log("Wearing a second ring (%08X and %08X)", At<uint32_t>(rings[0].item, horse::kFormId), At<uint32_t>(item, horse::kFormId));
        }
    }
    return worn;
}

// For each part of the body: "does the new item cover it?" If not, whatever is worn there stays.
bool __fastcall HookCovers(void* bodyParts, int part) { return !g_alongside && g_covers(bodyParts, part); }

struct Places { CallHook wear, covers; };

const char* FindGame(uint8_t* base, Places& places) {  // returns null, or what could not be recognised
    if (!horse::Find(base)) return "the player";
    uint8_t* wear = FindCode(base, "C6 44 24 30 00 C6 44 24 28 00 0F B6 46 21 88 44 24 20 4C 8B 0E 44 8B C2 49 8B D6 48 8B CF E8 ?? ?? ?? ?? 84 C0 74 2D");
    if (!wear) return "putting on armor";
    uint8_t* function = Rip(wear + 31);
    if (!InsideImage(base, function) || !Pattern("4C 89 4C 24 20 44 89 44 24 18 48 89 54 24 10 48 89 4C 24 08 53 55 56 57").Matches(function)) return "putting on armor";
    uint8_t* inventory = FindCode(base, "4C 8B F8 E8 ?? ?? ?? ?? 40 32 F6 48 89 44 24 70 48 8B CF 89 74 24 64 48 8B E8 E8 ?? ?? ?? ?? 48 89 44 24 78");
    uint8_t* part = FindCode(base, "8B D3 48 8B CD E8 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? 00 00 33 C9 44 8B E9 EB");
    uint8_t* locked = FindCode(base, "48 8B 40 08 48 85 C0 74 26 48 8B 08 48 85 C9 74 1E E8 ?? ?? ?? ?? 84 C0 40 0F B6 F6");
    uint8_t* off = FindCode(base, "33 F6 84 C0 75 3C 4D 8B 06 B8 01 00 00 00 48 8B 0D ?? ?? ?? ?? 4C 8B CB 48 89 74 24 50 48 8B D7 40 88 74 24 48 "
        "C6 44 24 40 01 40 88 74 24 38 40 88 74 24 30 48 89 74 24 28 89 44 24 20 E8");
    for (uint8_t* p : { inventory, part, locked, off })
        if (!p || p < function || p > function + 0x300) return "taking off what is in the way";
    uint8_t* isWorn = FindCode(base, "44 8B E0 41 0F B6 4E 1A 80 E9 29 80 F9 01 76 1B 48 8B 0E 48 85 C9 74 13 44 0F B6 C3 33 D2 E8");
    if (!isWorn || !Pattern("83 FA 20 7C 03 32 C0 C3 8B 41 08 0F A3 D0 0F 92 C0 C3").Matches(Rip(part + 6))) return "what is worn";
    g_wear = reinterpret_cast<WearFn>(function);
    g_covers = reinterpret_cast<decltype(g_covers)>(Rip(part + 6));
    g_inventory = reinterpret_cast<decltype(g_inventory)>(Rip(inventory + 27));
    g_isWorn = reinterpret_cast<decltype(g_isWorn)>(Rip(isWorn + 31));
    g_isLocked = reinterpret_cast<decltype(g_isLocked)>(Rip(locked + 18));
    g_manager = reinterpret_cast<void**>(Rip(off + 17));
    g_takeOff = reinterpret_cast<decltype(g_takeOff)>(Rip(off + 62));
    places = { { wear + 30, reinterpret_cast<void*>(&HookWear) }, { part + 5, reinterpret_cast<void*>(&HookCovers) } };
    return nullptr;
}

bool Install(Places& p) { return p.wear.Prepare() && p.covers.Prepare() && p.covers.Apply() && p.wear.Apply(); }

void Start(uint8_t* base) {
    Places places;
    if (const char* missing = FindGame(base, places))
        Log("DISABLED: this game version is not recognised, or another mod changed the same code (%s)", missing);
    else if (!Install(places)) Log("DISABLED: could not change the game code");
    else Log("ACTIVE: you can wear two rings of different kinds");
}

}  // namespace tworings
