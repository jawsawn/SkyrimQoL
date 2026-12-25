// Looks at containers and bodies with the game's own crosshair code from the real SkyrimSE.exe, and shows the result in
// the game's real HUD. Only the world around it (who you are, what is where, locks) is replaced.
// The addresses are for game version 1.7.104.0; the DLL itself does not use them.
#include "menuplayer.h"
#include "../src/containermarker.h"
#include "../src/previewback.h"
using namespace menuplayer;
using namespace preview;

struct Item {
    uint8_t bytes[0x300] = {};
    std::string name;
    int value;
    bool playable = true;
    static bool IsPlayable(void* self) { return reinterpret_cast<Item*>(self)->playable; }
    Item(const char* n, int v, uint8_t type = 0x20) : name(n), value(v) {
        static void* table[0x100];
        table[kIsPlayable] = reinterpret_cast<void*>(&IsPlayable);
        At<void*>(bytes, 0) = table;
        bytes[kType] = type;
    }
};
static Item g_gold("Gold", 1), g_sword("Iron Sword", 25, kWeapon), g_potion("Potion of Minor Healing", 17), g_pick("Lockpick", 2), g_ruby("Ruby", 100),
    g_leather("Leather", 10), g_arrow("Iron Arrow", 1, kAmmo), g_torch("Torch", 2, kLight), g_boots("Hide Boots", 10), g_random("", 0, kRandomLoot), g_nameless("", 500),
    g_hiddenWeapon("Hidden Weapon", 900, kWeapon), g_hiddenArrow("Hidden Arrow", 900, kAmmo), g_wallTorch("Wall Torch", 900, kLight), g_hidden("Hidden Thing", 900),
    g_odd("Salt & <Pepper>", 3);

struct Special { uint8_t display[0x40] = {}; bool named = false; float health = 0; bool random = false; };  // what is special about one item
static int g_created;

struct Thing {  // a container or a person in the world
    uint8_t ref[0x400] = {}, base[0x300] = {};
    std::string name;
    std::vector<Given> given;
    std::vector<Given*> pointers;
    std::vector<Stack> stacks;
    std::vector<Stacks> links;
    struct { Stacks* first; void* owner; float weight, armor; } inventory{};
    bool changed = false, dead = true;
    uint8_t lock[0x20] = {}, own[0x20] = {};
    int locked = 0;  // 1: its own lock, 2: the lock of the other side
    static bool IsDead(void* self, bool) { return reinterpret_cast<Thing*>(self)->dead; }
    static void Nothing() {}
    Thing(const char* n, bool person, std::vector<Given> g, std::vector<Stack> s = {}, bool hasChanges = false) : name(n), given(g), stacks(s) {
        static void* table[0x200];
        for (void*& f : table) f = reinterpret_cast<void*>(&Nothing);
        table[kIsDead] = reinterpret_cast<void*>(&IsDead);
        At<void*>(ref, 0) = table;
        At<uint32_t>(ref, 0x14) = 0x1234;
        ref[kType] = person ? kActor : 0x3D;
        At<void*>(ref, kBase) = base;
        At<void*>(base, 0) = FindFunctionTable(g_base, person ? ".?AVTESNPC@@" : ".?AVTESObjectCONT@@");
        base[kType] = person ? kPerson : kContainer;
        for (Given& one : given) pointers.push_back(&one);
        At<void*>(base, (person ? 0x88 : 0x30) + 8) = pointers.data();
        At<uint32_t>(base, (person ? 0x88 : 0x30) + 0x10) = static_cast<uint32_t>(pointers.size());
        links.resize(stacks.size());
        for (size_t i = 0; i < stacks.size(); ++i) links[i] = { &stacks[i], i + 1 < stacks.size() ? &links[i + 1] : nullptr };
        inventory.first = links.empty() ? nullptr : links.data();
        inventory.owner = ref;
        changed = hasChanges || !s.empty();
        At<void*>(own, 0x10) = lock;
    }
    void Lock(int how) { locked = how; lock[0x10] = how ? 1 : 0; }
};

static Thing* g_target;
static uint8_t g_message[0x80], g_player[0x1000], g_pick2[0x20], g_strings[0x1000], g_settings[0x200];
static std::string g_seen;
static int g_sent;

static void FindRef(void*, void** out) { *out = g_target->ref; At<uint32_t>(g_target->ref, 0x28) = 5; }
static Thing* Of(void* ref) { return reinterpret_cast<Thing*>(ref); }
static void* OwnLock(void* ref) { return Of(ref)->locked == 1 ? Of(ref)->own : nullptr; }
static void* OtherLock(void* ref) { return Of(ref)->locked == 2 ? Of(ref)->lock : nullptr; }
static void* Changes(void* list) { Thing* t = Of(static_cast<uint8_t*>(list) - 0x70); return t->changed ? &t->inventory : nullptr; }
static const char* RefName(void* ref) { return Of(ref)->name.c_str(); }
static int NameLength(void* item) { return static_cast<int>(reinterpret_cast<Item*>(item)->name.size()); }
static const char* ItemName(void* item) { return reinterpret_cast<Item*>(item)->name.c_str(); }
static int ItemValue(void* item) { return reinterpret_cast<Item*>(item)->value; }
static void* Cast(void* object, int, void*, void*, int) { return At<uint8_t>(object, kType) == kRandomLoot ? object : nullptr; }
static void* Message() { return g_message; }
static void Send(void*, void*, int, void* message) { const char* t = At<const char*>(message, 0x18); g_seen = t ? t : ""; ++g_sent; }
static void* FindSpecial(void* list, uint32_t type) { auto* s = static_cast<Special*>(list); return type == 0x99 && s->named ? s->display : nullptr; }
static bool HasSpecial(void* list, uint32_t type) { return type == 0x25 && static_cast<Special*>(list)->health != 0; }
static float Health(void* list) { const float h = static_cast<Special*>(list)->health; return h ? h : 1.0f; }
static void AddSpecial(void*, void*) { ++g_created; }
static bool IsRandom(void* list) { return static_cast<Special*>(list)->random; }
static void NoRef(void*, void** out) { *out = nullptr; }
static void* NoRider(void*, void** out) { *out = nullptr; return out; }
static bool Yes1() { return true; }

static std::string LookAt(Thing& t) {
    g_target = &t;
    g_seen.clear();
    Real<void(void*)>(0x757A70)(g_player);
    return g_seen;
}
static std::string Lines(std::string text) {  // without the size tag, one line
    for (const char* tag : { "<font size='16'>", "</font>" })
        if (const size_t at = text.find(tag); at != std::string::npos) text.erase(at, strlen(tag));
    for (char& c : text) if (c == '\n') c = '|';
    return text;
}
static void Expect(Thing& t, const std::string& want, const char* what) {
    const std::string got = Lines(LookAt(t));
    Check(got == want, what);
    if (got != want) printf("        got  %s\n        want %s\n", got.c_str(), want.c_str());
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: preview_test <SkyrimSE.exe>"), 2;
    g_threadData[0] = 0;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    std::wstring folder = argv[1];
    folder.erase(folder.find_last_of(L"\\/") + 1);
    if (!ReadArchive(folder + L"Data\\Skyrim - Interface.bsa")) return puts("cannot read the interface files"), 2;
    Start();

    uint8_t* call = nullptr;
    const char* missing = FindGame(g_base, call);
    if (missing) printf("        %s\n", missing);
    Check(!missing, "found");
    if (missing) return 1;
    const auto at = [](auto* f) { return static_cast<uint32_t>(reinterpret_cast<uint8_t*>(f) - g_base); };
    Check(at(call) == 0x757BDE && at(g_game.inventory) == 0x22B2C0 && at(g_game.contents) == 0x2E8660 && at(g_game.nameLength) == 0x1E8420 &&
        at(g_game.name) == 0x229670 && at(g_game.customName) == 0x162E90 && at(g_game.value) == 0x2289C0 && at(g_game.ownLock) == 0x301580 &&
        at(g_game.otherLock) == 0x301360 && at(g_game.setText) == 0x10D710 && at(g_game.isRandomLoot) == 0x164840, "every function is the right one");
    Check(FindFunctionTable(g_base, ".?AVTESObjectCONT@@")[kGetText] == g_base + 0x281ED0 && FindFunctionTable(g_base, ".?AVTESNPC@@")[kGetText] == g_base + 0x3C1000,
        "containers and people have their own text");

    // The world around it.
    At<void*>(g_base, 0x3230778) = g_player;
    At<void*>(g_base, 0x31E0B70) = g_pick2;
    At<uint32_t>(g_pick2, 4) = 77;
    At<void*>(g_base, 0x21A05C8) = g_strings;
    At<const char*>(g_strings, 0x278) = "";  // colour
    At<void*>(g_base, 0x31DF408) = g_settings;
    At<const char*>(g_base, 0x20AD298) = "Search";
    At<const char*>(g_base, 0x20AED08) = "Unlock";
    At<const char*>(g_base, 0x20AEE58) = "Steal from";
    At<const char*>(g_base, 0x20AEDE0) = "Talk";
    At<const char*>(g_base, 0x20ADA48) = "(Empty)";
    Stub(0x17EBE0, &FindRef);
    Stub(0x285A30, &Zero);
    Stub(0x7AE170, &Yes1);
    Stub(0x116E1B0, &Message);
    Stub(0x1B47F0, &Send);
    Stub(0x38CFF0, &Zero);
    Stub(0x301580, &OwnLock);
    Stub(0x301360, &OtherLock);
    Stub(0x180C10, &Zero);
    Stub(0x164C20, &Changes);
    Stub(0x2F4A50, &Zero);
    Stub(0x75ADF0, &Zero);
    Stub(0x300440, &Zero);
    Stub(0x2F08D0, &RefName);
    Stub(0x1E8420, &NameLength);
    Stub(0x1E8460, &ItemName);
    Stub(0x1F3560, &ItemValue);
    Stub(0x1E1FD0, &Zero);
    uint8_t castCode[12];  // the menu player needs the real one
    memcpy(castCode, g_base + 0x15A97DA, sizeof(castCode));
    Stub(0x15A97DA, &Cast);
    Stub(0x17E840, &FindSpecial);
    Stub(0x17ED00, &NoRef);
    Stub(0x2410C0, &HasSpecial);
    Stub(0x1648C0, &Health);
    Stub(0x17E0E0, &AddSpecial);
    Stub(0x164840, &IsRandom);
    Stub(0x69C120, &Zero);
    Stub(0x2676C0, &NoRider);
    Stub(0x1665F0, &Zero);
    Stub(0x1667D0, &Zero);
    Stub(0x6AB8E0, &Zero);
    Stub(0x6ACD20, &Zero);
    Stub(0x6D3720, &Zero);
    Stub(0x3CCAA0, &Zero);
    Stub(0x686770, &Yes1);

    Thing plain("Chest", false, { { 2, &g_pick }, { 24, &g_gold }, { 1, &g_sword } });
    puts("Before");
    Expect(plain, "Search|Chest", "the game's own text");
    Check(Install(call), "installed");
    uint8_t* again = nullptr;
    Check(FindGame(g_base, again) != nullptr, "a second copy refuses");

    puts("Containers");
    Expect(plain, "Search|Chest|Iron Sword|Gold (24)|Lockpick (2)", "never touched: what the game's data puts in it, most valuable first");
    Thing nothing("Barrel", false, {});
    Expect(nothing, "Search|Barrel|(Empty)", "an empty one: the game's own (Empty), nothing added");
    Thing taken("Chest", false, { { 1, &g_sword }, { 24, &g_gold } }, { { &g_sword, nullptr, -1 }, { &g_ruby, nullptr, 2 } });
    Expect(taken, "Search|Chest|Ruby (2)|Gold (24)", "after you took the sword and put in two rubies");
    Thing allTaken("Chest", false, { { 1, &g_sword } }, { { &g_sword, nullptr, -1 } });
    Expect(allTaken, "Search|Chest|(Empty)", "everything taken: (Empty)");
    Thing six("Chest", false, { { 1, &g_ruby }, { 1, &g_sword }, { 1, &g_potion }, { 1, &g_leather }, { 5, &g_gold }, { 1, &g_pick } });
    Expect(six, "Search|Chest|Ruby|Iron Sword|Potion of Minor Healing|Leather|Gold (5)|Lockpick", "six kinds: all of them");
    Thing many("Chest", false, { { 3, &g_arrow }, { 1, &g_torch }, { 1, &g_ruby }, { 1, &g_sword }, { 1, &g_potion }, { 1, &g_leather }, { 5, &g_gold }, { 2, &g_pick }, { 1, &g_boots } });
    At<uint32_t>(g_torch.bytes, 0xEC) = 2;
    Expect(many, "Search|Chest|Ruby|Iron Sword|Potion of Minor Healing|Leather|Hide Boots|Gold (5)|+ 3 more", "nine kinds: six and + 3 more");
    Thing twice("Chest", false, { { 5, &g_gold }, { 7, &g_gold } });
    Expect(twice, "Search|Chest|Gold (12)", "gold listed twice in the game's data is one line");
    Thing shop("Chest", false, { { -3, &g_potion } });
    Expect(shop, "Search|Chest|Potion of Minor Healing (3)", "goods that shops restock");

    puts("Random loot");
    Thing undecided("Chest", false, { { 1, &g_random }, { 1, &g_sword } });
    Expect(undecided, "Search|Chest", "not decided yet: no list, and nothing is decided by looking");
    Thing decided("Chest", false, { { 1, &g_random }, { 1, &g_sword } }, { { &g_ruby, nullptr, 1 }, { &g_gold, nullptr, 40 } });
    Expect(decided, "Search|Chest|Ruby|Gold (40)|Iron Sword", "decided when the place loaded: what is in it");

    // Draugr chests and some others: 20 gold in the game's data, and random gold. `counts` asks the game itself.
    const auto counts = [](Thing& t) { return Real<int(void*, bool, bool)>(0x2E8520)(t.ref, false, false); };
    Special fromList;
    fromList.random = true;
    Extras random{ reinterpret_cast<Extra*>(&fromList), nullptr };
    const std::vector<Given> draugr{ { 20, &g_gold }, { 1, &g_random } };
    Thing full("Chest", false, draugr, { { &g_gold, &random, 35 }, { &g_ruby, &random, 1 } });
    Expect(full, "Search|Chest|Ruby|Gold (35)", "random gold replaces the fixed 20");
    Check(counts(full) == 2, "the game counts two kinds");
    Thing looted("Chest", false, draugr, { { &g_gold, &random, 0 } });
    Expect(looted, "Search|Chest|(Empty)", "after taking everything: (Empty) without 20 gold below it");
    Check(counts(looted) == 0, "the game counts nothing");
    Thing none("Chest", false, draugr, { { &g_ruby, &random, 1 } });
    Expect(none, "Search|Chest|Ruby|Gold (20)", "no random gold this time: the fixed 20 are really there");
    Check(counts(none) == 2, "the game counts them too");
    Thing fixedTaken("Chest", false, draugr, { { &g_gold, nullptr, -20 } });
    Expect(fixedTaken, "Search|Chest|(Empty)", "and gone after taking them");

    puts("Hidden things");
    g_hiddenWeapon.bytes[0x19E] = 0x80;
    g_hiddenArrow.bytes[0x118] = 2;
    g_hidden.playable = false;
    Thing secret("Chest", false, { { 1, &g_nameless }, { 1, &g_hiddenWeapon }, { 1, &g_hiddenArrow }, { 1, &g_wallTorch }, { 1, &g_hidden }, { 1, &g_leather } });
    Expect(secret, "Search|Chest|Leather", "things the game never shows are left out");
    secret.changed = true;  // the game only counts kinds once something has changed
    Check(Real<int(void*, bool, bool)>(0x2E8520)(secret.ref, false, false) == 1, "the game counts one as well");
    many.changed = true;
    Check(Real<int(void*, bool, bool)>(0x2E8520)(many.ref, false, false) == 9, "and nine in the other chest");

    puts("Locks");
    plain.Lock(1);
    Expect(plain, "Unlock|Chest|Very Easy", "its own lock: no list");
    plain.Lock(2);
    Expect(plain, "Unlock|Chest|Very Easy", "the other kind of lock: no list");
    plain.locked = 1;
    plain.lock[0x10] = 0;
    Expect(plain, "Search|Chest|Iron Sword|Gold (24)|Lockpick (2)", "unlocked: the list");
    plain.Lock(0);

    puts("Names");
    Special fine, renamed;
    fine.health = 1.2f;
    renamed.named = true;
    renamed.health = 1.2f;
    At<const char*>(renamed.display, 0x10) = "Sting (Fine)";
    At<float>(renamed.display, 0x2C) = 1.2f;
    Extras fineNode{ reinterpret_cast<Extra*>(&fine), nullptr }, renamedNode{ reinterpret_cast<Extra*>(&renamed), nullptr };
    Thing improved("Chest", false, {}, { { &g_sword, &fineNode, 1 }, { &g_boots, &renamedNode, 1 } });
    std::string got = Lines(LookAt(improved));
    Check(got.find("Iron Sword") != std::string::npos && got.find("Sting (Fine)") != std::string::npos, "an item with a name of its own shows it");
    printf("        %s\n", got.c_str());
    Check(g_created == 0, "no name is stored with an improved item");
    Stack direct{ &g_sword, &fineNode, 1 };
    Real<const char*(Stack*)>(0x229670)(&direct);
    Check(g_created == 1, "(asking the game directly would have)");
    Thing odd("Chest", false, { { 1, &g_odd } });
    Expect(odd, "Search|Chest|Salt &amp; &lt;Pepper>", "characters with a meaning on the screen");

    puts("People");
    Thing bandit("Bandit", true, { { 1, &g_random }, { 1, &g_sword } }, { { &g_gold, nullptr, 14 }, { &g_boots, nullptr, 1 } });
    Expect(bandit, "Search|Bandit|Iron Sword|Gold (14)|Hide Boots", "a body");
    bandit.dead = false;
    Expect(bandit, "Talk|Bandit", "alive: no list");
    Thing bare("Bandit", true, {});
    Expect(bare, "Search|Bandit|(Empty)", "an empty body: the game's own (Empty)");

    puts("Nothing is changed by looking");
    std::vector<uint8_t> before(reinterpret_cast<uint8_t*>(&taken), reinterpret_cast<uint8_t*>(&taken) + sizeof(taken));
    const auto stacks = taken.stacks;
    At<uint32_t>(taken.ref, 0x28) = 4;
    before.assign(reinterpret_cast<uint8_t*>(&taken), reinterpret_cast<uint8_t*>(&taken) + sizeof(taken));
    for (int i = 0; i < 1000; ++i) LookAt(taken);
    Check(memcmp(before.data(), &taken, sizeof(taken)) == 0 && memcmp(stacks.data(), taken.stacks.data(), stacks.size() * sizeof(Stack)) == 0, "a thousand looks later everything is the same");

    puts("With the symbol for safe containers");
    strcpy_s(containermarker::g_mark, " <font face='$SkyrimSymbolsFont'>\"</font>");
    Check(containermarker::Install(g_base), "both installed");
    Check(LookAt(plain) == "Search\nChest <font face='$SkyrimSymbolsFont'>\"</font><font size='16'>\nIron Sword\nGold (24)\nLockpick (2)</font>", "symbol and list");

    puts("A big chest");
    std::vector<Item*> owned;
    std::vector<Stack> pile;
    for (int i = 0; i < 1000; ++i) {
        owned.push_back(new Item(("Thing " + std::to_string(i)).c_str(), i % 777));
        pile.push_back({ owned.back(), nullptr, 1 + i % 5 });
    }
    Thing big("Chest", false, {}, pile);
    LARGE_INTEGER f, a, b;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&a);
    for (int i = 0; i < 100; ++i) LookAt(big);
    QueryPerformanceCounter(&b);
    const double ms = 1000.0 * (b.QuadPart - a.QuadPart) / f.QuadPart / 100;
    printf("        1000 kinds: %.3f ms, once per look\n", ms);
    Check(ms < 1 && g_seen.find("+ 994 more") != std::string::npos, "fast");

    puts("On the screen (the game's real HUD)");
    const std::string manyText = LookAt(many), oddText = LookAt(odd), chestText = LookAt(plain);
    memcpy(g_base + 0x15A97DA, castCode, sizeof(castCode));
    Menu hud("Interface/hudmenu.swf");
    hud.Frames(5);
    const std::string H = "_root.HUDMovieBaseInstance.", R = H + "RolloverText.";
    hud.Run(H + "InitExtensions");
    hud.Frames(3);
    const auto show = [&](const std::string& text) {
        hud.Run(H + "SetCrosshairTarget", { Bool(true), menuplayer::Text(text.c_str()), Bool(true), Bool(true), Num(1), Num(1), menuplayer::Text("") });
        hud.Frames(5);
        const MenuValue v = hud.Get(R + "text");
        std::string shown = v.type & 0x40 ? *static_cast<const char* const*>(v.object) : static_cast<const char*>(v.object);
        for (char& c : shown) if (c == '\r' || c == '\n') c = '|';
        printf("        %s   (%g lines, %g high)\n", shown.c_str(), hud.Number(R + "numLines"), hud.Number(R + "textHeight"));
        return shown;
    };
    Check(show("Search\nChest") == "Search|Chest", "without a list");
    const double small = hud.Number(R + "textHeight");
    Check(show(manyText).find("|Ruby|Iron Sword|Potion of Minor Healing|Leather|Hide Boots|Gold (5)|+ 3 more") != std::string::npos, "nine kinds");
    Check(hud.Number(R + "numLines") == 9 && hud.Number(R + "textHeight") > small && hud.Number(R + "textHeight") <= hud.Number(R + "_height"), "every line fits in the text field");
    Check(show(oddText).find("|Salt & <Pepper>") != std::string::npos, "special characters arrive as they are");
    Check(show(chestText).find("|Iron Sword|Gold (24)|Lockpick (2)") != std::string::npos, "with the symbol");

    puts("The background");
    previewback::Places places;
    missing = previewback::FindGame(g_base, places);
    if (missing) printf("        %s\n", missing);
    Check(!missing && at(places.crosshair) == 0x933688 && at(places.door) == 0x933761 && at(g_getMember) == 0xCF5A40 && at(g_release) == 0xCF6890, "found");
    if (missing) return 1;
    Check(previewback::Install(places), "installed");
    previewback::Places other;
    Check(previewback::FindGame(g_base, other) != nullptr, "a second copy refuses");
    const std::string B = H + "ContainerPreviewBack";
    // Through the changed calls of the game: iface, object, result, name, args, count, isDisplayObject.
    const auto through = [&](uint8_t* call) { return reinterpret_cast<decltype(g_callObject)>(Rip(call + 1)); };
    const MenuValue root = hud.Get("_root.HUDMovieBaseInstance");
    const auto tell = [&](bool on, const std::string& text) {
        const MenuValue args[10] = { Bool(on), menuplayer::Text(text.c_str()), Bool(true), Bool(false), Bool(false), Bool(true) };
        through(places.crosshair)(root.iface, root.object, nullptr, "SetCrosshairTarget", args, 10, true);
        hud.Frames(2);
    };
    const auto door = [&](bool on) {
        const MenuValue args[2] = { Bool(on), menuplayer::Text(on ? "Whiterun" : "") };
        through(places.door)(root.iface, root.object, nullptr, "SetLoadDoorInfo", args, 2, true);
        hud.Frames(2);
    };
    const auto drawn = [&] { return hud.Number(B + "._width") > 0; };
    const double elements = hud.Number(H + "HudElements.length");
    tell(true, "Search\nChest");
    Check(hud.Number(B + "._width") == -999, "nothing is added before the first list");
    const auto fits = [&](const std::string& text, int before) {  // compares with where the characters are
        tell(true, text);
        struct { double left, top, right, bottom; } seen{ 1e9, 1e9, -1e9, -1e9 };
        double above = 0;
        const int lines = static_cast<int>(hud.Number(R + "numLines"));
        for (int i = 0, n = 0; i < lines; ++i) {
            const int length = static_cast<int>(hud.Run(R + "getLineLength", { Num(i) }).number);
            const MenuValue line = hud.Run(R + "getLineMetrics", { Num(i) }), box = hud.Run(R + "getCharBoundaries", { Num(n) });
            const double y = ScriptValue(box, "y").number(), h = ScriptValue(box, "height").number(), x = ScriptValue(line, "x").number();
            n += length;
            if (i < before) { above = y + h; continue; }
            seen.left = std::min(seen.left, x);
            seen.right = std::max(seen.right, x + ScriptValue(line, "width").number());
            seen.top = std::min(seen.top, y);
            seen.bottom = std::max(seen.bottom, y + h);
        }
        const double x = hud.Number(R + "_x"), y = hud.Number(R + "_y");
        const MenuValue box = hud.Run(B + ".getBounds", { root });
        const double l = ScriptValue(box, "xMin").number(), r = ScriptValue(box, "xMax").number(), t = ScriptValue(box, "yMin").number(), b = ScriptValue(box, "yMax").number();
        printf("        text %.0f..%.0f x %.0f..%.0f, name above ends at %.0f, background %.0f..%.0f x %.0f..%.0f\n", x + seen.left, x + seen.right, y + seen.top, y + seen.bottom, y + above, l, r, t, b);
        return l < x + seen.left && l > x + seen.left - 20 && r > x + seen.right && r < x + seen.right + 20 && t <= y + seen.top && t >= y + above - 1 && b >= y + seen.bottom && b < y + seen.bottom + 15;
    };
    Check(fits(chestText, 2), "around three items, not the name");
    Check(fits(manyText, 2), "around nine lines");
    Check(fits(oddText, 2), "around one item");
    Check(fits("Steal from\nA\nB" + oddText.substr(oddText.find("<font size")), 3), "with a line more above the list");
    Check(hud.Number(H + "HudElements.length") == elements + 1, "added once");
    Check(hud.Run(B + ".getDepth").number < hud.Run(R + "getDepth").number && hud.Number(B + "._visible") == 1, "behind the text");
    tell(true, "Search\nChest");
    Check(!drawn(), "gone when there is no list");
    tell(true, chestText);
    Check(drawn(), "back");
    tell(false, "");
    Check(!drawn(), "gone when you look away");
    tell(true, chestText);
    door(true);
    Check(!drawn() && std::string(static_cast<const char*>(hud.Get(R + "text").type & 0x40 ? *static_cast<const char* const*>(hud.Get(R + "text").object) : static_cast<const char*>(hud.Get(R + "text").object))) == "Whiterun", "gone when a door's name takes its place");
    door(false);
    tell(true, chestText);
    int apart = 0;
    for (const char* mode : { "InventoryMode", "DialogueMode", "BookMode", "MovementDisabled", "CartMode", "SleepWaitMode", "JournalMode", "StealthMode", "Favor", "Swimming", "HorseMode", "WarHorseMode", "VATSPlayback", "TweenMode", "BarterMode" }) {
        hud.Run(H + "ShowElements", { menuplayer::Text(mode), Bool(true) });
        apart += hud.Number(B + "._visible") != hud.Number(R + "_visible");
        if (hud.Number(B + "._visible") != hud.Number(R + "_visible")) printf("        %s: text %g, background %g\n", mode, hud.Number(R + "_visible"), hud.Number(B + "._visible"));
        hud.Run(H + "ShowElements", { menuplayer::Text(mode), Bool(false) });
        apart += hud.Number(B + "._visible") != hud.Number(R + "_visible");
    }
    Check(apart == 0 && hud.Number(B + "._visible") == 1, "hidden and shown together with the text in every menu");
    QueryPerformanceCounter(&a);
    for (int i = 0; i < 200; ++i) {
        const MenuValue args[10] = { Bool(true), menuplayer::Text(manyText.c_str()), Bool(true), Bool(false), Bool(false), Bool(true) };
        through(places.crosshair)(root.iface, root.object, nullptr, "SetCrosshairTarget", args, 10, true);
    }
    QueryPerformanceCounter(&b);
    const double each = 1000.0 * (b.QuadPart - a.QuadPart) / f.QuadPart / 200;
    printf("        %.3f ms, once per look\n", each);
    Check(each < 1, "fast");

    puts("Another HUD");
    Menu strange("Interface/hudmenu.swf");
    strange.Frames(5);
    strange.Run(H + "InitExtensions");
    strange.Set(H + "HudElements", Num(1));
    const MenuValue strangeRoot = strange.Get("_root.HUDMovieBaseInstance");
    const MenuValue args[10] = { Bool(true), menuplayer::Text(chestText.c_str()), Bool(true), Bool(false), Bool(false), Bool(true) };
    through(places.crosshair)(strangeRoot.iface, strangeRoot.object, nullptr, "SetCrosshairTarget", args, 10, true);
    Check(g_dots && strange.Number(B + "._width") == -999, "no background is left behind, and dots from now on");
    memcpy(castCode, g_base + 0x15A97DA, sizeof(castCode));
    Stub(0x15A97DA, &Cast);
    plain.name = "Chest";
    Expect(plain, "Search|Chest <font face='$SkyrimSymbolsFont'>\"|\xE2\x80\xA2 Iron Sword|\xE2\x80\xA2 Gold (24)|\xE2\x80\xA2 Lockpick (2)</font>", "a dot before each item");
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
