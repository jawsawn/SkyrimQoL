// Presses the key with the game's own equip code from the real SkyrimSE.exe: taking spells and weapons off, putting them
// on, and what each hand holds. Animations and storing in the inventory are replaced.
// The addresses are for game version 1.7.104.0; the DLL itself does not use them.
#include "image.h"
#include "../src/lefthand.h"
#include <string>
using namespace lefthand;

struct Slot { uint8_t head[0x20]; Slot** parents; uint64_t capacity; uint32_t count, pad; uint32_t useAll; };
static Slot g_left{}, g_right{}, g_either{}, g_both{};
static Slot* g_parents[] = { &g_left, &g_right };

struct Special { void* table; void* list; uint8_t* present; uint8_t lock[0x20]; uint8_t bits[0x18]; float quality; };  // the details of one copy
struct Owned { std::vector<Special*> special; int count = 0; std::vector<Extras> nodes; Stack stack{}; Stacks link{}; void* item = nullptr; };
static std::vector<Owned*> g_owned;
static Inventory g_inventory{};
static uint8_t g_actor[0x1000], g_process[0x300], g_race[0x200], g_pairs[0x100], g_anims[0x1000];
static void* g_table[0x200];
static void* g_animTable[0x40];
static std::string g_message;
static int g_gone;
static bool g_known = true;

static Owned& Of(void* item) {
    for (Owned* o : g_owned) if (o->item == item) return *o;
    g_owned.push_back(new Owned);
    g_owned.back()->item = item;
    return *g_owned.back();
}
static void Rebuild() {  // the lists as the game keeps them
    g_inventory.first = nullptr;
    for (Owned* o : g_owned) {
        o->nodes.assign(o->special.size(), {});
        for (size_t i = 0; i < o->special.size(); ++i) o->nodes[i] = { reinterpret_cast<Extra*>(o->special[i]), i + 1 < o->special.size() ? &o->nodes[i + 1] : nullptr };
        o->stack = { o->item, o->nodes.empty() ? nullptr : o->nodes.data(), o->count };
        if (o->count > 0) { o->link = { &o->stack, g_inventory.first }; g_inventory.first = &o->link; }
    }
}
static Special* NewSpecial(float quality = 0, bool favorite = false) {
    auto* s = new Special{};
    s->list = s;  // the game treats a copy with an empty list as an ordinary one
    s->present = s->bits;
    s->quality = quality;
    if (quality) s->bits[4] |= 0x20;
    if (favorite) s->bits[9] |= 0x04;
    return s;
}

// Stand-ins for the parts that need a running game.
static void* DefaultObject(int index) { return index == 0x13 ? &g_left : index == 0x14 ? &g_right : nullptr; }
static void* GetInventory(void*) { return &g_inventory; }
static int Count(void*, void* item) { return Of(item).count; }
struct Data { Special* extra; uint32_t count, pad; Slot* slot; void* forSlot; uint8_t flags[8]; };
static uint8_t Bit(Slot* slot) { return slot == &g_left ? 0x80 : 0x40; }
static bool StoreOff(void*, void* item, Data* data) {
    Special* s = data->extra;
    if (!s) return false;
    s->bits[2] &= ~Bit(data->slot);
    bool any = false;
    for (uint8_t b : s->bits) any |= b != 0;
    auto& list = Of(item).special;
    if (!any) { list.erase(std::find(list.begin(), list.end(), s)); memset(s, 0xCC, sizeof(*s)); }  // nothing special left
    Rebuild();
    return true;
}
static void StoreOn(void*, void* item, Data* data) {
    Owned& o = Of(item);
    Special* s = data->extra;
    if (!s) {
        if (static_cast<int>(o.special.size()) >= o.count) Check(false, "there is an ordinary copy to put on");
        o.special.push_back(s = NewSpecial());
    } else if (std::find(o.special.begin(), o.special.end(), s) == o.special.end()) return Check(false, "that copy exists");
    if (data->flags[0] || data->flags[1] || !data->flags[2] || data->flags[3]) Check(false, "put on like from the favorites menu");
    s->bits[2] |= Bit(data->slot);
    Rebuild();
}
static void Remove(void*, void*, void* item) { ++g_gone; --Of(item).count; }
struct Pair { void* item; Slot* slot; };
struct Pairs { void* a; Pair* data; void* b; uint32_t count; };
static void InSlot(void* process, Slot* slot, Pairs* out) {  // everything in the hands that this slot needs
    static Pair found[8];
    out->data = found;
    out->count = 0;
    Pair* all = At<Pair*>(process, 0xA0);
    for (uint32_t i = 0; i < At<uint32_t>(process, 0xB0); ++i) {
        const auto needs = [](Slot* s, Slot* hand) { return s == hand || s == &g_both; };
        if ((needs(slot, &g_left) && needs(all[i].slot, &g_left)) || (needs(slot, &g_right) && needs(all[i].slot, &g_right))) found[out->count++] = all[i];
    }
}
static int Grow(uint32_t* count, void*, uint32_t, size_t) { return (*count)++; }
static void Shift(uint32_t*, Pair* data, uint32_t to, uint32_t from, uint32_t n) { memmove(data + to, data + from, n * sizeof(Pair)); }
static void* Detail(Special* s, uint32_t) { static uint8_t d[0x20]; At<float>(d, 0x10) = s->quality; return d; }
static void* Anims() { return g_anims; }
static void* SlotOf(void* part) { return At<void*>(part, 8); }
static void Notify(const char* text, const char*, bool) { g_message = text; }
static void Nothing() {}
static bool No() { return false; }
static bool Knows(void* actor, void*) { return actor == g_actor && g_known; }
struct Item {
    uint8_t bytes[0x300] = {};
    Item(uint8_t type, uint8_t kind, Slot* slot, uint16_t flags = 0) {
        bytes[kType] = type;
        bytes[kWeaponType] = kind;
        At<uint16_t>(bytes, kWeaponFlags) = flags;
        static void* table[8] = { nullptr, nullptr, nullptr, nullptr, reinterpret_cast<void*>(&SlotOf) };
        void* part = Real<void*(void*)>(0x1D7310)(bytes);
        At<void*>(part, 0) = table;
        At<void*>(part, 8) = slot;
    }
};

static void* Hand(bool left) { return At<void*>(g_process, left ? 0xF0 : 0xF8); }
static Special* Worn(void* item, bool left) {
    for (Special* s : Of(item).special) if (s->bits[2] & (left ? 0x80 : 0x40)) return s;
    return nullptr;
}
static ULONGLONG g_now = 100000;
static void Press(int wait = 600) { OnPress(g_actor, g_now += wait); }
static void State(uint32_t state) { At<uint32_t>(g_actor, player::kWeaponBits) = state << 5; }
static void Give(Item& item, int count, std::initializer_list<Special*> special = {}) { Owned& o = Of(item.bytes); o.count = count; o.special = special; Rebuild(); }
static void PutOn(Item& item, Special* copy, Slot* slot) {
    Real<void(void*, void*, void*, void*, uint32_t, void*, bool, bool, bool, bool)>(0x6DC310)(At<void*>(g_base, 0x31A42F8), g_actor, item.bytes, copy, 1, slot, false, false, true, false);
}
static void Reset() {
    for (Owned* o : g_owned) { o->count = 0; o->special.clear(); }
    Rebuild();
    memset(g_process, 0, sizeof(g_process));
    At<void*>(g_process, 0xA0) = g_pairs;
    At<void*>(g_actor, 0xA08) = At<void*>(g_actor, 0xA10) = nullptr;
    At<uint32_t>(g_actor, player::kActorState + 8) = 0;
    At<uint32_t>(g_actor, kFlags) = 0;
    At<uint32_t>(g_race, player::kRaceFlags) = 2;
    State(3);
    g_away = {};
    g_message.clear();
    g_gone = 0;
    g_known = true;
    g_now += 10000;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: lefthand_test <SkyrimSE.exe>"), 2;
    g_threadData[0] = 0;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    const char* missing = FindGame(g_base);
    if (missing) printf("        %s\n", missing);
    Check(!missing, "found");
    if (missing) return 1;
    const auto at = [](auto* f) { return static_cast<uint32_t>(reinterpret_cast<uint8_t*>(f) - g_base); };
    Check(at(g_game.takeOff) == 0x6DCB00 && at(g_game.putOn) == 0x6DC310 && at(g_game.isWorn) == 0x164630 && at(g_game.inventory) == 0x22B2C0 &&
        at(g_game.count) == 0x2395C0 && at(g_game.inLeft) == 0x6EB4A0 && at(g_game.leftSlot) == 0x38FA30 && at(g_game.hasExtra) == 0x2410C0 &&
        at(g_game.quality) == 0x1648C0 && at(g_game.manager) == 0x31A42F8 && at(hotkey::g_canFight) == 0xA25210, "at the expected addresses");
    Check(at(g_game.spellOn) == 0x6DC560 && at(g_game.spellOff) == 0x6DCDA0 && at(g_game.knows) == 0x6D7710, "equipping and taking off a spell are not mixed up");

    Stub(0x154440, &DefaultObject); Stub(0x22B2C0, &GetInventory); Stub(0x2395C0, &Count); Stub(0x6B2E50, &StoreOff); Stub(0x6B2570, &StoreOn);
    Stub(0x6EB000, &InSlot); Stub(0xCE0A20, &Grow); Stub(0xCE0980, &Shift); Stub(0x6D7710, &Knows); Stub(0x17E840, &Detail);
    Stub(0x1544F0, &Anims); Stub(0x1647C0, &No); Stub(0x991A30, &Notify);
    for (uint32_t rva : { 0x6C8830, 0x6C9110, 0x9920A0, 0x98DEA0, 0x721270, 0x6D6D40, 0x1604F0, 0xCE3250, 0xCE3510, 0xCE0970, 0xCE11F0, 0xCE0CA0, 0x6FFEB0 }) Stub(rva, &Nothing);
    At<void*>(g_base, 0x17C8440) = reinterpret_cast<void*>(&GetCurrentThreadId);
    At<void*>(g_base, 0x17C8448) = reinterpret_cast<void*>(&Sleep);
    At<void*>(g_base, 0x3230778) = At<void*>(g_base, 0x31DF300) = g_actor;
    g_base[0x3241951] = 1;  // as the game sets it at start
    At<void*>(g_base, 0x31A42F8) = g_base + 0x3241950;
    for (void*& f : g_table) f = reinterpret_cast<void*>(&Nothing);
    for (void*& f : g_animTable) f = reinterpret_cast<void*>(&No);
    g_table[0x2B0 / 8] = reinterpret_cast<void*>(+[](void* actor, void* out, void* item) { Remove(actor, out, item); return out; });
    At<void*>(g_actor, 0) = g_table;
    At<void*>(g_actor, 0x38) = g_animTable;
    At<void*>(g_actor, kProcess) = g_process;
    At<void*>(g_actor, player::kRace) = g_race;
    g_either.parents = g_both.parents = g_parents;
    g_either.count = g_both.count = 2;
    g_both.useAll = 1;

    Item sword(0x29, 1, &g_either), greatsword(0x29, 5, &g_both), bow(0x29, 7, &g_both), bound(0x29, 1, &g_either, 0x2000),
        fist(0x29, 0, &g_either), staff(0x29, 8, &g_either);
    Item heal(0x16, 0, &g_either), fire(0x16, 0, &g_either);
    const auto holds = [](Item& i, bool left) { return Hand(left) == i.bytes; };
    const auto cast = [](Item& spell, Slot* slot) { Real<void(void*, void*, void*, void*)>(0x6DC4F0)(At<void*>(g_base, 0x31A42F8), g_actor, spell.bytes, slot); };
    const auto swordAnd = [&](Item& spell) { Reset(); Give(sword, 1); PutOn(sword, nullptr, &g_right); cast(spell, &g_left); };
    const auto swordStays = [&] { return holds(sword, false) && Worn(sword.bytes, false); };

    puts("A sword and a healing spell");
    swordAnd(heal);
    Check(swordStays() && holds(heal, true), "both are out");
    Press(); Check(swordStays() && !Hand(true) && g_message.empty(), "the key: the left hand is empty, the sword stays out");
    State(0); Check(!Hand(true) && swordStays(), "sheathing changes nothing");
    State(3); Press(); Check(swordStays() && holds(heal, true), "the key again: the spell is back");
    Press(); Press(100); Press(100); Check(!Hand(true), "pressing quickly counts once");
    Press(); Check(holds(heal, true), "and it still comes back");
    for (int i = 0; i < 20; ++i) Press();
    Check(swordStays() && holds(heal, true) && Of(sword.bytes).count == 1, "ten times back and forth");
    State(0); Press(); Check(swordStays() && !Hand(true), "also while sheathed: drawing then only brings out the sword");
    Press(); Check(holds(heal, true), "and back");

    puts("Other things in your hands");
    Reset(); cast(heal, &g_left); Press(); Check(!Hand(true) && !Hand(false), "right hand empty: the spell is put away");
    Press(); Check(holds(heal, true) && !Hand(false), "and comes back to the left hand");
    Reset(); cast(heal, &g_left); cast(fire, &g_right); Press(); Check(!Hand(true) && holds(fire, false), "another spell in the right hand stays");
    Press(); Check(holds(heal, true) && holds(fire, false), "and back");
    Reset(); cast(fire, &g_left); cast(fire, &g_right); Check(holds(fire, true) && holds(fire, false), "the same spell in both");
    Press(); Check(!Hand(true) && holds(fire, false), "only the left one is put away");
    Press(); Check(holds(fire, true) && holds(fire, false), "and back");
    swordAnd(heal); Give(staff, 1); PutOn(staff, nullptr, &g_left); Press(); Check(!Hand(true) && swordStays() && Of(staff.bytes).count == 1, "a staff");
    Press(); Check(holds(staff, true) && swordStays(), "and back");
    Reset(); Give(sword, 2); PutOn(sword, nullptr, &g_left); PutOn(sword, nullptr, &g_right);
    Special* rightOne = Worn(sword.bytes, false);
    Check(Worn(sword.bytes, true) && rightOne, "the same sword in each hand");
    Press(); Check(!Hand(true) && !Worn(sword.bytes, true) && Worn(sword.bytes, false) == rightOne, "only the left one is put away");
    Press(); Check(holds(sword, true) && Worn(sword.bytes, true) && Worn(sword.bytes, false) == rightOne && Of(sword.bytes).count == 2, "and back");

    puts("The same copy");
    Special *improved = NewSpecial(1.5f, true), *other = NewSpecial(1.2f);
    Reset(); Give(sword, 3, { other, improved }); PutOn(sword, improved, &g_left);
    Press(); Check(!Hand(true) && Of(sword.bytes).special.size() == 2, "an improved favorite is put away");
    Press(); Check(Worn(sword.bytes, true) == improved, "the same one comes back, not one of the others");
    improved = NewSpecial(1.5f);
    Reset(); Give(sword, 2, { improved }); PutOn(sword, nullptr, &g_left);
    Press(); Press(); Check(holds(sword, true) && Worn(sword.bytes, true) && Worn(sword.bytes, true) != improved, "an ordinary one, with an improved one in the inventory");
    improved = NewSpecial(1.5f); other = NewSpecial(1.2f);
    Reset(); Give(sword, 2, { other, improved }); PutOn(sword, improved, &g_left); Press();
    Special *otherNew = NewSpecial(1.2f), *improvedNew = NewSpecial(1.5f);
    Give(sword, 2, { otherNew, improvedNew });  // loading a save made in between
    Press(); Check(Worn(sword.bytes, true) == improvedNew, "after loading a save it is found by how far it was improved");

    puts("What stays");
    const auto stays = [&](Item& item, Slot* slot, bool weapon, const char* text, const char* what) {
        Reset();
        if (weapon) { Give(item, 1); PutOn(item, nullptr, slot); }
        else At<void*>(g_process, 0xF0) = item.bytes;
        Press();
        Check(holds(item, true) && g_message == text && !g_away.item && !g_gone, what);
    };
    stays(greatsword, &g_right, true, "Your weapon needs both hands.", "a greatsword");
    stays(bow, &g_right, true, "Your weapon needs both hands.", "a bow");
    stays(bound, &g_left, true, "A bound weapon would be gone.", "a bound sword");
    Item shield(0x1A, 0, &g_left), torch(0x1F, 0, &g_left), scroll(0x17, 0, &g_either);
    for (Item* item : { &shield, &torch, &scroll }) stays(*item, nullptr, false, "Shields, torches and scrolls stay in your left hand.", item == &shield ? "a shield" : item == &torch ? "a torch" : "a scroll");
    Reset(); Give(sword, 1); PutOn(sword, nullptr, &g_right); Press();
    Check(swordStays() && !Hand(true) && g_message == "There is nothing in your left hand.", "nothing in the left hand: a message");
    At<void*>(g_process, 0xF0) = fist.bytes; g_message.clear(); Press(); Check(swordStays() && !g_message.empty(), "a fist is nothing");

    puts("In between");
    swordAnd(heal); Press(); cast(fire, &g_left); Press();
    Check(!Hand(true) && swordStays(), "you chose another spell: that one is put away");
    Press(); Check(holds(fire, true), "and that one comes back");
    swordAnd(heal); Press(); Give(greatsword, 1); PutOn(greatsword, nullptr, &g_right); Press();
    Check(holds(greatsword, false) && holds(greatsword, true) && g_message == "Your weapon needs both hands.", "you took a greatsword: it stays");
    g_message.clear(); PutOn(sword, nullptr, &g_right); Press(); Check(swordStays() && holds(heal, true), "back to the sword: the spell can come back");
    swordAnd(heal); Press(); g_known = false; Press();
    Check(!Hand(true) && !g_away.item && !g_message.empty(), "a save of a character without that spell: it is not given");
    Reset(); Give(sword, 1); PutOn(sword, nullptr, &g_left); Press(); Give(sword, 0); Press(); Check(!Hand(true) && !g_away.item && !g_message.empty(), "you sold the weapon: a message");
    Reset(); Give(sword, 1); PutOn(sword, nullptr, &g_left); Press(); PutOn(sword, nullptr, &g_right); Press();
    Check(swordStays() && !Hand(true), "your only one is in the right hand now: it stays there");

    puts("Not now");
    const auto refuses = [&](const char* what, auto set) {
        swordAnd(heal); set(); Press();
        Check(swordStays() && holds(heal, true) && !g_away.item, what);
    };
    refuses("sitting or riding", [] { At<uint32_t>(g_actor, player::kActorState + 8) = 3 << 14; });
    refuses("in a kill move", [] { At<uint32_t>(g_actor, kFlags) = 1 << 14; });
    refuses("as a werewolf or vampire lord", [] { At<uint32_t>(g_race, player::kRaceFlags) = 0; });
    refuses("while drawing", [] { State(2); });
    refuses("while sheathing", [] { State(5); });

    uint8_t* name = g_base + 0x1999670;
    name[0] = 'V'; Check(FindGame(g_base) != nullptr, "refuses if a command has another name"); name[0] = 'U';
    Check(!FindGame(g_base), "accepts it again");
    uint8_t* call = FindCode(g_base, "33 F6 84 C0 75 3C 4D 8B 06 B8 01 00 00 00 48 8B 0D ?? ?? ?? ?? 4C 8B CB");
    if (call) { call[5] = 0x3D; Check(FindGame(g_base) != nullptr, "refuses if something looks different"); }
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
