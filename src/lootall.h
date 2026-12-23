// Shift + the use button empties the container or dead body you are looking at, without opening its window.
//
// Using something works as always: locks, keys, traps, scripts and the opening lid are the game's own business. Only
// when the game is about to ask for the container window, and Shift is held, everything is taken instead, with the same
// function the window's Take All button uses. By then the game has also decided what kind of window it would be, so
// other people's containers ("Steal from"), pickpocketing and followers are recognised and open normally.
//
// While Shift is held, the prompt says "Take All" where it would say "Search", both in the words of the game's language.
#pragma once
#include "hotkey.h"
#include "patterns.inc"
#include "player.h"
#include <string>

namespace lootall {

constexpr Logger Log{ "LootAll" };

struct Filter { void* owner; int32_t mode, pickpocketing; bool fromContainer, onlyOwn; };  // decides what is listed

struct Game {
    // opening
    uint32_t* handle;       // of the container whose window is wanted
    uint32_t* noHandle;
    int* mode;              // 0 normal, 1 owned by someone else, 2 pickpocketing, 3 follower
    void** player;
    void(__fastcall* askForWindow)(void* queue, void* name, uint32_t type, void* data);
    bool(__fastcall* use)(void* base, void* ref, void* user, uint8_t unknown, void* item, int32_t count);
    void** useSlot;
    // what is inside
    bool(__fastcall* lookup)(uint32_t* handle, void** ref);  // adds a reference
    void*(__fastcall* inventory)(void* ref);
    uint8_t*(__fastcall* contents)(void* ref);
    void(__fastcall* prepareBody)(void* actor, void* inventory);
    void*(__fastcall* entryAt)(void* inventory, int32_t index);  // a new one each time, null after the last
    bool(__fastcall* isListed)(Filter* filter, void* entry);
    void(__fastcall* clearEntry)(void* entry);
    void(__fastcall* freeEntry)(void* entry, size_t size);
    // taking it
    int32_t(__fastcall* getCount)(void* entry);
    bool(__fastcall* moveItem)(void* menu, void* entry, uint32_t count, bool fromContainer);
    uint8_t* batchMove;     // set while moving many items
    uint32_t(__fastcall* lidState)(void* ref);
    void(__fastcall* moveLid)(void* ref, void* user);
} g_game{};

constexpr size_t kUse = 0x37, kType = 0x1A, kFormId = 0x14, kReferences = 0x20, kEntrySize = 0x18, kOnlyOwn = 0x14;
constexpr size_t kMenuNoRefresh = 0xB9;
constexpr uint8_t kActor = 0x3E;
using player::kPlayerFlags, player::kUpdateCrosshair;
constexpr uint32_t kOpen = 1, kOpening = 2, kGold = 0xF;

bool(*g_shiftDown)() = &hotkey::ShiftDown;

void* g_used = nullptr;       // the container the player used last, only compared
bool g_usedWithShift = false;
volatile LONG g_wanted = 0;   // handle of what is to be emptied
uint32_t g_open = 0;          // handle of an emptied container whose lid is still open
ULONGLONG g_openSince = 0;

class Ref {  // keeps an object in memory while it is needed
    void* m_ref = nullptr;
public:
    explicit Ref(uint32_t handle) { g_game.lookup(&handle, &m_ref); }
    ~Ref() {
        if (!m_ref) return;
        void* counted = static_cast<uint8_t*>(m_ref) + kReferences;
        if (((InterlockedDecrement(&At<LONG>(counted, 8))) & 0x3FF) == 0) At<void(__fastcall**)(void*)>(counted, 0)[1](counted);
    }
    Ref(const Ref&) = delete;
    Ref& operator=(const Ref&) = delete;
    void* get() const { return m_ref; }
};

bool IsActor(void* ref) { return At<uint8_t>(ref, kType) == kActor; }

// ---------------------------------------------------------------- taking everything

struct Taken { uint32_t items, gold; };

Taken Empty(void* ref) {
    Taken taken{};
    void* inventory = g_game.inventory(ref);
    if (!inventory) return taken;
    if (IsActor(ref)) g_game.prepareBody(ref, inventory);  // as the window does it, here and below
    const uint8_t* contents = g_game.contents(ref);
    Filter filter{ ref, 0, 0, true, contents && contents[kOnlyOwn] };
    std::vector<void*> entries;  // all of them first, because taking one changes the list
    for (int32_t i = 0; void* entry = g_game.entryAt(inventory, i); ++i) entries.push_back(entry);
    uint8_t menu[0x200] = {};    // the game's function notes in it what has been done
    menu[kMenuNoRefresh] = 1;
    *g_game.batchMove = 1;
    for (void* entry : entries) {
        if (g_game.isListed(&filter, entry)) {
            const int32_t count = g_game.getCount(entry);
            const bool gold = At<uint32_t>(At<void*>(entry, 0), kFormId) == kGold;
            if (count > 0 && g_game.moveItem(menu, entry, count, true)) (gold ? taken.gold : taken.items) += count;
        }
        g_game.clearEntry(entry);
        g_game.freeEntry(entry, kEntrySize);
    }
    *g_game.batchMove = 0;
    return taken;
}

std::string Describe(const Taken& taken) {
    std::string text;
    if (taken.items) text = std::to_string(taken.items) + (taken.items == 1 ? " item" : " items");
    if (taken.gold) text += (text.empty() ? "" : " and ") + std::to_string(taken.gold) + " gold";
    return text.empty() ? "Nothing to take" : "Took " + text;
}

void CloseLid(uint32_t handle) {  // some lids are still on their way up, those are closed as soon as they are open
    g_open = 0;
    const Ref ref(handle);
    if (!ref.get()) return;
    const uint32_t state = g_game.lidState(ref.get());
    if (state == kOpen) g_game.moveLid(ref.get(), *g_game.player);
    else if (state == kOpening && GetTickCount64() - g_openSince < 10000) g_open = handle;
}

void RefreshPrompt(void* player);

void __fastcall OnUpdate(void* player) {  // on the main thread
    RefreshPrompt(player);
    if (g_open) CloseLid(g_open);
    const uint32_t handle = static_cast<uint32_t>(InterlockedExchange(&g_wanted, 0));
    if (!handle || *g_game.handle != handle || *g_game.mode != 0) return;
    {
        const Ref ref(handle);
        if (!ref.get()) return;
        const std::string text = Describe(Empty(ref.get()));
        hotkey::g_notify(text.c_str(), nullptr, true);
        if (static bool told = false; !told) {
            told = true;
            Log("First use: %s", text.c_str());
        }
    }
    At<uint8_t>(player, kPlayerFlags) |= kUpdateCrosshair;  // it is empty now
    *g_game.handle = *g_game.noHandle;                      // as when the window closes
    g_openSince = GetTickCount64();
    CloseLid(handle);
}

// ---------------------------------------------------------------- instead of the window

// A lid can take a moment to open, so what counts is whether Shift was held when the button was pressed.
bool __fastcall HookUse(void* base, void* ref, void* user, uint8_t unknown, void* item, int32_t count) {
    if (user && user == *g_game.player) {
        g_used = ref;
        g_usedWithShift = g_shiftDown();
    }
    return g_game.use(base, ref, user, unknown, item, count);
}

void __fastcall HookAskForWindow(void* queue, void* name, uint32_t type, void* data) {
    const uint32_t handle = *g_game.handle;
    bool take = false;
    if (*g_game.mode == 0) {
        const Ref ref(handle);
        if (ref.get()) take = IsActor(ref.get()) ? g_shiftDown() : ref.get() == g_used && g_usedWithShift;
    }
    g_used = nullptr;
    g_open = 0;
    if (take) InterlockedExchange(&g_wanted, static_cast<LONG>(handle));
    else g_game.askForWindow(queue, name, type, data);
}

// ---------------------------------------------------------------- "Take All" under the crosshair

struct GameText { const char* text; uint16_t length, capacity; };
using GetText_t = bool(__fastcall*)(void* base, void* ref, GameText* out, uint64_t last);

struct Prompt {
    GetText_t container, person;            // the game's functions that write the text
    void **containerSlot, **personSlot;
    const char **search, **takeAll, **empty;  // the game's words
    void(__fastcall* setText)(GameText* text, const char* to, uint32_t length);
} g_prompt{};
bool g_lootable = false;  // whether the last text was one that changes with Shift

// Locked, owned by someone else, alive: all of those have another word than "Search".
void SayTakeAll(GameText* out) {
    const char *search = *g_prompt.search, *takeAll = *g_prompt.takeAll, *empty = *g_prompt.empty;
    if (!out || !out->text || !search || !takeAll || !*takeAll) return;
    const std::string text = out->text;
    const size_t length = strlen(search);
    if (!length || text.compare(0, length, search) != 0 || text[length] != '\n') return;
    if (empty && *empty && text.size() >= strlen(empty) && text.compare(text.size() - strlen(empty), std::string::npos, empty) == 0) return;
    g_lootable = true;
    if (g_shiftDown()) g_prompt.setText(out, (takeAll + text.substr(length)).c_str(), 0);
}

bool __fastcall HookContainerText(void* base, void* ref, GameText* out, uint64_t last) {
    g_lootable = false;
    const bool shown = g_prompt.container(base, ref, out, last);
    if (shown) SayTakeAll(out);
    return shown;
}

bool __fastcall HookPersonText(void* base, void* ref, GameText* out, uint64_t last) {
    g_lootable = false;
    const bool shown = g_prompt.person(base, ref, out, last);
    if (shown) SayTakeAll(out);
    return shown;
}

void RefreshPrompt(void* player) {  // when Shift goes down or up while you are looking at something
    static bool wasDown = false;
    const bool down = g_shiftDown();
    if (down != wasDown && g_lootable) At<uint8_t>(player, kPlayerFlags) |= kUpdateCrosshair;
    wasDown = down;
}

bool FindPrompt(uint8_t* base) {
    constexpr size_t kGetText = 0x260 / 8;
    Prompt p{};
    void** containers = FindFunctionTable(base, ".?AVTESObjectCONT@@");
    void** people = FindFunctionTable(base, ".?AVTESNPC@@");
    uint8_t* container = FindCode(base, "48 8B C4 48 89 48 08 57 48 81 EC 60 01 00 00 48 89 58 10 48 8B CA 48 89 68 18 49 8B F8 4C 89 68 E8 48 8B DA "
        "4C 89 70 E0 4C 89 78 D8 E8");
    uint8_t* person = FindCode(base, kPatternPersonText);
    uint8_t* setText = FindCode(base, kPatternSetText);
    if (!containers || !people || !container || !person || !setText || !player::SlotIs(base, containers, kGetText, container) ||
        !player::SlotIs(base, people, kGetText, person)) return false;
    uint8_t* words = container + 0x16A;
    if (!Pattern("74 09 4C 8B 05 ?? ?? ?? ?? EB 21 45 84 F6 74 09 4C 8B 05 ?? ?? ?? ?? EB 13 4C 8B 05 ?? ?? ?? ?? 40 84 F6 75 07 4C 8B 05 ?? ?? ?? ?? "
            "4C 8D 4C 24 30").Matches(words) || !Pattern("48 8B 05 ?? ?? ?? ?? 48 89 44 24 20").Matches(container + 0x1DE)) return false;
    p.takeAll = reinterpret_cast<const char**>(Rip(words + 0x5));
    p.search = reinterpret_cast<const char**>(Rip(words + 0x28));
    p.empty = reinterpret_cast<const char**>(Rip(container + 0x1E1));
    // Each word is followed by the name of its setting.
    const auto named = [&](const char** word, const char* name) {
        return InsideImage(base, reinterpret_cast<const uint8_t*>(word)) && InsideImage(base, reinterpret_cast<const uint8_t*>(word[1])) &&
            strcmp(word[1], name) == 0;
    };
    if (!named(p.takeAll, "sTakeAll") || !named(p.search, "sSearch") || !named(p.empty, "sEmpty")) return false;
    p.containerSlot = &containers[kGetText];
    p.personSlot = &people[kGetText];
    p.container = reinterpret_cast<GetText_t>(*p.containerSlot);
    p.person = reinterpret_cast<GetText_t>(*p.personSlot);
    p.setText = reinterpret_cast<decltype(p.setText)>(setText);
    g_prompt = p;
    return true;
}

bool InstallPrompt() {
    return SwapSlot(g_prompt.containerSlot, reinterpret_cast<void*>(&HookContainerText)) &&
        SwapSlot(g_prompt.personSlot, reinterpret_cast<void*>(&HookPersonText));
}

// ---------------------------------------------------------------- finding the code

template <class F> bool Set(uint8_t* base, F& function, uint8_t* address) {
    function = reinterpret_cast<F>(address);
    return InsideImage(base, address);
}

// Null on success, otherwise what was not found.
const char* FindGame(uint8_t* base, CallHook& ask) {
    Game g{};
    if (const char* missing = hotkey::FindGame(base)) return missing;
    uint8_t* open = FindCode(base, "48 8D 54 24 68 48 8B CF E8 ?? ?? ?? ?? 8B 08 89 0D ?? ?? ?? ?? 89 2D ?? ?? ?? ?? 85 ED 75 37 33 C0 80 7F 1A 3E "
        "48 0F 44 C7 48 85 C0 75 28 45 33 C9 45 0F B6 C6 48 8B 15 ?? ?? ?? ?? 48 8B CF E8 ?? ?? ?? ?? 8B 0D ?? ?? ?? ?? 84 C0 41 0F 44 CE "
        "89 0D ?? ?? ?? ?? 48 8B 15 ?? ?? ?? ?? 48 81 C2 30 01 00 00 45 33 C9 45 8B C6 48 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 90");
    if (!open || !Set(base, g.askForWindow, Rip(open + 0x72))) return "opening the container window";
    g.handle = reinterpret_cast<uint32_t*>(Rip(open + 0x11));
    g.mode = reinterpret_cast<int*>(Rip(open + 0x17));
    g.player = reinterpret_cast<void**>(Rip(open + 0x38));

    uint8_t* close = FindCode(base, "33 ED 48 89 6C 24 60 48 8D 54 24 60 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 90 48 8B 5C 24 60 48 85 DB 74 65 "
        "48 8B CB E8 ?? ?? ?? ?? 90 83 F8 01 75 10 48 8B 15 ?? ?? ?? ?? 48 8B CB E8 ?? ?? ?? ?? 90");
    if (!close || reinterpret_cast<uint32_t*>(Rip(close + 0xF)) != g.handle || reinterpret_cast<void**>(Rip(close + 0x34)) != g.player ||
        !Pattern("8B 05 ?? ?? ?? ?? 89 05 ?? ?? ?? ?? 48 85 DB").Matches(close + 0x88) || reinterpret_cast<uint32_t*>(Rip(close + 0x90)) != g.handle ||
        !Set(base, g.lookup, Rip(close + 0x14)) || !Set(base, g.lidState, Rip(close + 0x27)) || !Set(base, g.moveLid, Rip(close + 0x3C)))
        return "closing the container window";
    g.noHandle = reinterpret_cast<uint32_t*>(Rip(close + 0x8A));

    uint8_t* fill = FindCode(base, "48 8B CB E8 ?? ?? ?? ?? 48 8B C8 E8 ?? ?? ?? ?? 88 44 24 39 EB 05 C6 44 24 39 00 48 8B 4F 48 E8 ?? ?? ?? ?? "
        "C6 44 24 38 00 48 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B D0 4C 8D 44 24 28 48 8B 4F 48 E8 ?? ?? ?? ?? C6 44 24 38 01 "
        "48 8B CB E8 ?? ?? ?? ?? 48 8B D0 4C 8D 44 24 28 48 8B 4F 48 E8 ?? ?? ?? ??");
    if (!fill || !Set(base, g.contents, Rip(fill + 4)) || !InsideImage(base, Rip(fill + 0xC)) || !Pattern("0F B6 41 14 C3").Matches(Rip(fill + 0xC)) ||
        !Set(base, g.inventory, Rip(fill + 0x4F)) || !InsideImage(base, Rip(fill + 0x60))) return "what is in a container";
    uint8_t* list = Rip(fill + 0x60) + 0x78;
    if (!Pattern("74 0B 48 8B D5 48 8B CF E8 ?? ?? ?? ?? 33 D2 48 8B CD E8 ?? ?? ?? ?? 48 8B F8 BE 01 00 00 00 48 85 C0 74 5F 0F 1F 40 00 "
            "48 8B D7 49 8B CE E8 ?? ?? ?? ?? 84 C0 74 1E 4C 8D 44 24 68 48 8B D7 49 8B CF E8 ?? ?? ?? ?? 48 8D 50 18 48 8B CF E8 ?? ?? ?? ?? "
            "EB 1A 48 85 FF 74 15 48 8B CF E8 ?? ?? ?? ?? BA 18 00 00 00 48 8B CF E8 ?? ?? ?? ?? 8B D6 48 8B CD").Matches(list) ||
        !Set(base, g.prepareBody, Rip(list + 0x9)) || !Set(base, g.entryAt, Rip(list + 0x13)) || !Set(base, g.isListed, Rip(list + 0x2F)) ||
        !Set(base, g.clearEntry, Rip(list + 0x5E)) || !Set(base, g.freeEntry, Rip(list + 0x6B))) return "the list of items";
    if (!Pattern("48 89 5C 24 20 56 57 41 56 48 83 EC 40 4C 8B F1 48 8B F2 48 8B CA E8 ?? ?? ?? ?? 41 80 7E 10 00 0F B6 F8 74 1C "
            "41 83 7E 08 02 75 15").Matches(reinterpret_cast<uint8_t*>(g.isListed))) return "which items are listed";

    uint8_t* takeAll = FindCode(base, kPatternTakeAll);
    if (!takeAll || !Set(base, g.getCount, Rip(takeAll + 0xBF)) || !Set(base, g.moveItem, Rip(takeAll + 0xD0)) ||
        !Pattern("8B 41 10 C3").Matches(reinterpret_cast<uint8_t*>(g.getCount)) ||
        !Pattern("48 8B C4 44 88 48 20 44 89 40 18 55 56 57").Matches(reinterpret_cast<uint8_t*>(g.moveItem))) return "Take All";
    g.batchMove = Rip(takeAll + 0x0C, 1);

    if (!FindCode(base, kPatternUpdateCrosshair)) return "the text under the crosshair";

    void** table = FindFunctionTable(base, ".?AVTESObjectCONT@@");
    const uint8_t* use = FindCode(base, "48 89 5C 24 20 56 57 41 56 48 81 EC 60 01 00 00 33 F6 48 8B DA 4C 8B F1 8B FE 4D 85 C0 74 09 "
        "41 80 78 1A 3E 49 0F 44 F8 48 89 AC 24 80 01");
    if (!table || !use || !player::SlotIs(base, table, kUse, use)) return "using a container";
    g.useSlot = &table[kUse];
    g.use = reinterpret_cast<decltype(g.use)>(table[kUse]);

    ask = { open + 0x71, reinterpret_cast<void*>(&HookAskForWindow) };
    g_game = g;
    return nullptr;
}

bool Install(uint8_t* base, CallHook& ask) {
    return ask.Prepare() && player::OnUpdate(base, &OnUpdate) && SwapSlot(g_game.useSlot, reinterpret_cast<void*>(&HookUse)) && ask.Apply();
}

void Start(uint8_t* base) {
    CallHook ask;
    if (const char* missing = FindGame(base, ask)) Log("DISABLED: not recognised in this game version, or changed by another mod: %s", missing);
    else if (!Install(base, ask)) Log("DISABLED: could not change the game's code");
    else Log("ACTIVE: hold Shift and press the use button to take everything from a container or body");
    if (g_game.useSlot && *g_game.useSlot == reinterpret_cast<void*>(&HookUse) && !(FindPrompt(base) && InstallPrompt()))
        Log("The prompt still says \"Search\" while Shift is held: not recognised in this game version");
}

}  // namespace lootall
