// One key puts away what your left hand holds, for example a healing spell, so you can block with the weapon in your
// right hand. The key again takes the same thing back. The right hand is never touched.
//
// The spell or weapon is really taken off and put on again: spells with the functions scripts use for it, weapons with
// the ones the favorites menu uses. So the empty hand and the animations are the game's own.
#pragma once
#include "hotkey.h"
#include "player.h"

namespace lefthand {

constexpr Logger Log{ "LeftHandKey" };

struct Extra;  // what is special about one of your items: that it is worn, how it was improved, ...
struct Extras { Extra* extra; Extras* next; };
struct Stack { void* item; Extras* extras; int32_t count; };
struct Stacks { Stack* stack; Stacks* next; };
struct Inventory { Stacks* first; };

struct Game {
    void*(__fastcall* leftSlot)();
    void*(__fastcall* inLeft)(void* process);
    void(__fastcall* spellOff)(void* manager, void* actor, void* spell, int hand);  // 0 = left
    void(__fastcall* spellOn)(void* manager, void* actor, void* spell, int hand);
    bool(__fastcall* knows)(void* actor, void* spell);
    bool(__fastcall* takeOff)(void* manager, void* actor, void* item, Extra* extra, uint32_t count, void* slot, bool queue, bool force,
        bool sound, bool now, void* forSlot);
    void(__fastcall* putOn)(void* manager, void* actor, void* item, Extra* extra, uint32_t count, void* slot, bool queue, bool force,
        bool sound, bool now);
    bool(__fastcall* isWorn)(Extra* extra, bool eitherHand, bool left);
    Inventory*(__fastcall* inventory)(void* actor);
    int(__fastcall* count)(Inventory* inventory, void* item);
    bool(__fastcall* hasExtra)(Extra* extra, uint32_t type);
    float(__fastcall* quality)(Extra* extra);           // how far it was improved at a grindstone
    void** manager;
} g_game;

constexpr size_t kProcess = 0xF8, kType = 0x1A, kFlags = 0x204;              // of a character, a record, a character
constexpr size_t kWeaponFlags = 0x198, kWeaponType = 0x19D;
constexpr uint8_t kSpell = 0x16, kWeapon = 0x29;
constexpr uint32_t kBound = 1 << 13, kKillMove = 1 << 14, kSitting = 0x3C000, kQuality = 0x25;
constexpr ULONGLONG kSettle = 500;  // ms the hands need after a change

int g_key = 'G';

struct Away {  // what was put away
    void* item = nullptr;
    Extra* extra = nullptr;
    float quality = 0;
} g_away;
ULONGLONG g_changed = 0;

bool IsPerson(void* actor) {  // has a normal face; false for werewolf and vampire lord
    void* race = At<void*>(actor, player::kRace);
    return race && (At<uint32_t>(race, player::kRaceFlags) & 2);
}

// What the left hand holds; null for nothing or a fist.
void* InLeft(void* actor) {
    void* process = At<void*>(actor, kProcess);
    void* item = process ? g_game.inLeft(process) : nullptr;
    return item && At<uint8_t>(item, kType) == kWeapon && At<uint8_t>(item, kWeaponType) == 0 ? nullptr : item;
}

bool NeedsBothHands(void* weapon) {
    const uint8_t type = At<uint8_t>(weapon, kWeaponType);
    return type == 5 || type == 6 || type == 7 || type == 9;  // greatsword, battleaxe or warhammer, bow, crossbow
}

Extras* ExtrasOf(void* actor, void* item) {
    Inventory* inventory = g_game.inventory(actor);
    for (Stacks* s = inventory ? inventory->first : nullptr; s; s = s->next)
        if (s->stack && s->stack->item == item) return s->stack->extras;
    return nullptr;
}

float Quality(Extra* extra) { return extra && g_game.hasExtra(extra, kQuality) ? g_game.quality(extra) : 0; }
bool IsWorn(Extra* extra) { return g_game.isWorn(extra, true, false); }

// Which of the player's weapons of this kind is the one that was put away? The game drops the details of an item that has
// nothing special once it is taken off, and all of them get a new place in memory when a save is loaded.
Extra* FindAgain(Extras* extras, int count) {
    Extra *same = nullptr, *any = nullptr;
    int special = 0;
    for (Extras* e = extras; e; e = e->next) {
        if (!e->extra) continue;
        ++special;
        if (IsWorn(e->extra)) continue;
        const bool alike = Quality(e->extra) == g_away.quality;
        if (e->extra == g_away.extra && alike) return e->extra;
        if (alike && !same) same = e->extra;
        if (!any) any = e->extra;
    }
    if (g_away.extra && same) return same;
    return count > special ? nullptr : same ? same : any;  // null means an ordinary one
}

// Each of these returns the message to show, or null for none.
const char* PutBack(void* actor) {
    const Away away = g_away;
    constexpr const char* kGone = "You no longer have what was in your left hand.";
    if (At<uint8_t>(away.item, kType) == kSpell) {
        g_away = {};
        if (!g_game.knows(actor, away.item)) return kGone;  // a save of another character was loaded
        g_game.spellOn(*g_game.manager, actor, away.item, 0);
        return nullptr;
    }
    Inventory* inventory = g_game.inventory(actor);
    const int count = inventory ? g_game.count(inventory, away.item) : 0;
    Extras* extras = ExtrasOf(actor, away.item);
    int worn = 0;
    for (Extras* e = extras; e; e = e->next) worn += e->extra && IsWorn(e->extra);
    Extra* extra = count > worn ? FindAgain(extras, count) : nullptr;
    g_away = {};
    if (count <= worn) return kGone;
    g_game.putOn(*g_game.manager, actor, away.item, extra, 1, g_game.leftSlot(), false, false, true, false);
    return nullptr;
}

const char* PutAway(void* actor, void* item) {
    Away away;
    away.item = item;
    const uint8_t type = At<uint8_t>(item, kType);
    if (type == kSpell) {
        g_game.spellOff(*g_game.manager, actor, item, 0);
        g_away = away;
        return nullptr;
    }
    if (type != kWeapon) return "Shields, torches and scrolls stay in your left hand.";
    if (NeedsBothHands(item)) return "Your weapon needs both hands.";
    if (At<uint32_t>(item, kWeaponFlags) & kBound) return "A bound weapon would be gone.";
    for (Extras* e = ExtrasOf(actor, item); e && !away.extra; e = e->next)
        if (e->extra && g_game.isWorn(e->extra, false, true)) away.extra = e->extra;
    if (!away.extra) return nullptr;
    Extra* const extra = away.extra;
    away.quality = Quality(extra);
    g_game.takeOff(*g_game.manager, actor, item, extra, 1, g_game.leftSlot(), false, false, true, false, nullptr);
    for (Extras* e = ExtrasOf(actor, item); ; e = e->next) {
        if (!e) { away.extra = nullptr; break; }  // nothing special about it, so the game threw the details away
        if (e->extra == extra) break;
    }
    g_away = away;
    return nullptr;
}

void OnPress(void* actor, ULONGLONG now) {
    if (now - g_changed < kSettle || !IsPerson(actor)) return;
    if ((At<uint32_t>(actor, player::kActorState + 8) & kSitting) || (At<uint32_t>(actor, kFlags) & kKillMove)) return;
    const uint32_t state = player::WeaponState(actor);
    if (state != 0 && state != 3) return;  // busy drawing or sheathing
    void* item = InLeft(actor);
    const char* text = item ? PutAway(actor, item) : g_away.item ? PutBack(actor) : "There is nothing in your left hand.";
    if (text) hotkey::g_notify(text, nullptr, true);
    else g_changed = now;
}

void __fastcall OnUpdate(void* actor) {
    static bool wasDown = false;
    const bool down = (GetAsyncKeyState(g_key) & 0x8000) != 0;
    const bool pressed = down && !wasDown;
    wasDown = down;
    if (pressed && hotkey::GameInFront() && !hotkey::g_isInMenu() && hotkey::g_canMove() && hotkey::g_canFight())
        OnPress(actor, GetTickCount64());
}

// The function behind a script command of the class Actor, by the name the game registers it under.
uint8_t* FindScriptFunction(uint8_t* base, const char* name) {
    const Pattern registers("4C 8D 0D ?? ?? ?? ?? 4C 8D 05 ?? ?? ?? ?? 48 8D 15 ?? ?? ?? ??");
    uint8_t* found = nullptr;
    int count = 0;
    ForEachSection(base, IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_CNT_CODE, [&](uint8_t* p, size_t size) {
        for (uint8_t* end = p + size - 21; size > 21 && p <= end; ++p) {
            if (*p != 0x4C || p[1] != 0x8D || !registers.Matches(p)) continue;
            uint8_t *owner = Rip(p + 10), *text = Rip(p + 17);
            if (!InsideImage(base, owner) || !InsideImage(base, text) || !InsideImage(base, Rip(p + 3))) continue;
            if (strcmp(reinterpret_cast<char*>(owner), "Actor") != 0 || strcmp(reinterpret_cast<char*>(text), name) != 0) continue;
            found = Rip(p + 3);
            ++count;
        }
    });
    return count == 1 ? found : nullptr;
}

// Fills g_game. Returns null, or what could not be recognised.
const char* FindGame(uint8_t* base) {
    Game g{};
    if (const char* missing = hotkey::FindGame(base)) return missing;
    // The function behind a click in the favorites menu, first taking off and then putting on.
    uint8_t* off = FindCode(base, "E8 ?? ?? ?? ?? 33 DB 4D 8B C7 48 89 5C 24 50 48 8B D5 88 5C 24 48 49 8B CD C6 44 24 40 01 88 5C 24 38 88 5C 24 30 "
        "48 89 74 24 28 44 89 64 24 20 48 3B F0 75 0D 4C 8B CF E8 ?? ?? ?? ??");
    uint8_t* on = FindCode(base, "88 5C 24 48 C6 44 24 40 01 88 5C 24 38 88 5C 24 30 48 89 74 24 28 4D 8B C7 48 8B D5 44 89 64 24 20 49 8B CD E8 ?? ?? ?? ??");
    if (!off || !on || on < off || on > off + 0x200) return "the favorites menu";
    uint8_t *takeOff = Rip(off + 0x39), *putOn = Rip(on + 0x25);
    if (!InsideImage(base, takeOff) || !Pattern("4C 8B DC 57 41 54 41 55 41 56 41 57 48 83 EC 50 49 C7 43 A8 FE FF FF FF").Matches(takeOff)) return "taking off a weapon";
    if (!InsideImage(base, putOn) || !Pattern("48 85 D2 0F 84 ?? ?? ?? ?? 48 8B C4 57 41 54 41 55 41 56 41 57 48 83 EC 50 48 C7 40 A8 FE FF FF FF "
        "48 89 58 08 48 89 68 18 48 89 70 20 49 8B F9 49 8B E8 4C 8B F2 4C 8B F9 4D 85 C0 0F 84 ?? ?? ?? ?? 4D 85 C9 74 15 45 33 C0 B2 01 "
        "49 8B C9 E8").Matches(putOn)) return "putting on a weapon";
    // Finds out which hand an item is in.
    uint8_t* hands = FindCode(base, "48 89 5C 24 08 57 48 83 EC 20 49 8B F8 48 8B DA 48 85 D2 74 61 48 8B 8A F8 00 00 00 48 85 C9 74 55 E8 ?? ?? ?? ?? "
        "48 3B F8 75 0F 48 8B 5C 24 30 48 83 C4 20 5F E9 ?? ?? ?? ?? 48 8B 8B F8 00 00 00 E8 ?? ?? ?? ?? 48 3B F8 75 0F "
        "48 8B 5C 24 30 48 83 C4 20 5F E9 ?? ?? ?? ??");
    if (!hands || Rip(hands + 0x56) != Rip(off + 1) || !Pattern("B9 13 00 00 00 E9").Matches(Rip(hands + 0x36)) ||
        !Pattern("B9 14 00 00 00 E9").Matches(Rip(hands + 0x56))) return "what your hands hold";
    uint8_t *equip = FindScriptFunction(base, "EquipSpell"), *unequip = FindScriptFunction(base, "UnequipSpell"),
        *has = FindScriptFunction(base, "HasSpell");
    const Pattern command("49 8B C1 4D 8B D0 4D 85 C9 74 34 44 8B 4C 24 28 41 83 F9 03 72 17 48 8B 01 44 8B C2 48 8D 15 ?? ?? ?? ?? "
        "41 B9 02 00 00 00 48 FF 60 10 48 8B 0D ?? ?? ?? ?? 4C 8B C0 49 8B D2 E9 ?? ?? ?? ??");
    if (!equip || !unequip || !command.Matches(equip) || !command.Matches(unequip)) return "equipping a spell";
    const Pattern byHand("48 85 D2 74 61 48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 49 8B D8 48 8B FA 48 8B F1 48 85 DB 74 35 "
        "45 85 C9 75 07 E8 ?? ?? ?? ?? EB 18 41 83 F9 01 75 07 E8 ?? ?? ?? ??");
    uint8_t *spellOn = Rip(equip + 0x3B), *spellOff = Rip(unequip + 0x3B);
    if (!InsideImage(base, spellOn) || !InsideImage(base, spellOff) || !byHand.Matches(spellOn) || !byHand.Matches(spellOff) ||
        Rip(spellOn + 0x28) != Rip(hands + 0x36) || Rip(spellOff + 0x28) != Rip(hands + 0x36)) return "equipping a spell";
    if (!has || !Pattern("48 83 EC 38 4D 8B D1 4D 85 C9 74 53 45 0F B6 49 1A 41 80 F9 16 74 39 41 80 F9 77 74 24").Matches(has) ||
        !Pattern("49 8B D2 49 8B C8 48 83 C4 38 E9").Matches(has + 0x50)) return "the spells you know";
    uint8_t* count = FindCode(base, "48 8B CB E8 ?? ?? ?? ?? 4C 8B F8 48 85 C0 0F 84 ?? ?? ?? ?? 48 8B 17 48 8B CF FF 92 38 01 00 00 84 C0 74 15 "
        "48 8B D7 49 8B CF E8 ?? ?? ?? ?? 99 33 C2 2B C2 E9");
    uint8_t* quality = FindCode(base, "48 8B 4F 08 BA 25 00 00 00 48 8B D8 48 8B 09 E8 ?? ?? ?? ?? 84 C0 74 0F 48 8B 4F 08 48 8B 09 E8 ?? ?? ?? ??");
    if (!count || !quality) return "your inventory";
    if (!FindCode(base, "80 7E 1A 29 75 4E 0F B7 86 98 01 00 00 66 C1 E8 0D A8 01 74 3F")) return "bound weapons";
    uint8_t* manager = FindCode(base, "33 F6 84 C0 75 3C 4D 8B 06 B8 01 00 00 00 48 8B 0D ?? ?? ?? ?? 4C 8B CB 48 89 74 24 50 48 8B D7 40 88 74 24 48 "
        "C6 44 24 40 01 40 88 74 24 38 40 88 74 24 30 48 89 74 24 28 89 44 24 20 E8");
    if (!manager || Rip(manager + 62) != takeOff || Rip(manager + 17) != Rip(equip + 0x30) || Rip(manager + 17) != Rip(unequip + 0x30))
        return "taking off a weapon";
    g.leftSlot = reinterpret_cast<decltype(g.leftSlot)>(Rip(hands + 0x36));
    g.inLeft = reinterpret_cast<decltype(g.inLeft)>(Rip(hands + 0x22));
    g.spellOff = reinterpret_cast<decltype(g.spellOff)>(spellOff);
    g.spellOn = reinterpret_cast<decltype(g.spellOn)>(spellOn);
    g.knows = reinterpret_cast<decltype(g.knows)>(Rip(has + 0x5B));
    g.takeOff = reinterpret_cast<decltype(g.takeOff)>(takeOff);
    g.putOn = reinterpret_cast<decltype(g.putOn)>(putOn);
    g.isWorn = reinterpret_cast<decltype(g.isWorn)>(Rip(putOn + 0x50));
    g.inventory = reinterpret_cast<decltype(g.inventory)>(Rip(count + 4));
    g.count = reinterpret_cast<decltype(g.count)>(Rip(count + 0x2B));
    g.hasExtra = reinterpret_cast<decltype(g.hasExtra)>(Rip(quality + 0x10));
    g.quality = reinterpret_cast<decltype(g.quality)>(Rip(quality + 0x20));
    g.manager = reinterpret_cast<void**>(Rip(manager + 17));
    g_game = g;
    return nullptr;
}

void Start(uint8_t* base) {
    g_key = hotkey::Read(L"LeftHandKey", L'G', Log);
    const char* missing = FindGame(base);
    if (!missing && !player::OnUpdate(base, &OnUpdate)) missing = "the player's update";
    if (missing) Log("DISABLED: this game version is not recognised, or another mod changed the same code (%s)", missing);
    else Log("ACTIVE: press %c to put away what your left hand holds, and again to take it back", static_cast<char>(g_key));
}

}  // namespace lefthand
