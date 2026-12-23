// Maps the real SkyrimSE.exe into memory (without starting it) and runs two pieces of the game's own
// code on fake containers: the one that builds the on-screen text, and the one that resets a location.
// Checks the text before and after the hook, and that everything marked survives a reset.
// Only functions that need a running game are replaced with stubs.
// The addresses below are for game version 1.7.104.0; the DLL itself does not use them.
#include "../src/containermarker.h"
using namespace containermarker;
#include <algorithm>
#include <string>
#include <vector>

static int g_failures = 0;
static void Check(bool ok, const char* what) {
    printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++g_failures;
}

static uint8_t* MapImage(const wchar_t* path) {
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return nullptr;
    std::vector<uint8_t> d(GetFileSize(f, nullptr));
    DWORD got;
    ReadFile(f, d.data(), static_cast<DWORD>(d.size()), &got, nullptr);
    CloseHandle(f);
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(d.data() + reinterpret_cast<IMAGE_DOS_HEADER*>(d.data())->e_lfanew);
    auto* base = static_cast<uint8_t*>(VirtualAlloc(nullptr, nt->OptionalHeader.SizeOfImage, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    memcpy(base, d.data(), nt->OptionalHeader.SizeOfHeaders);
    auto* sec = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i)
        memcpy(base + sec[i].VirtualAddress, d.data() + sec[i].PointerToRawData, std::min(sec[i].SizeOfRawData, sec[i].Misc.VirtualSize));
    return base;
}

static uint8_t* g_base;
static void Stub(uint32_t rva, void* fn) {  // mov rax, fn / jmp rax
    uint8_t* at = g_base + rva;
    at[0] = 0x48; at[1] = 0xB8; memcpy(at + 2, &fn, 8); at[10] = 0xFF; at[11] = 0xE0;
}
template <class F> static void* Ptr(F* fn) { return reinterpret_cast<void*>(fn); }

// ---- fake container
enum : uint8_t { kRespawns = 2, kShowOwner = 4 };
static uint8_t g_type[0x100], g_ref[0x100], g_owner[8], g_ui[0x300];
static void* g_vtable[0x100];
static std::string g_name, g_text;
static int g_items, g_contentsReset, g_removed;
static bool g_owned, g_steal;

static void* Null() { return nullptr; }
static const char* Name(void* ref) { return ref == g_ref ? g_name.c_str() : nullptr; }
static const char* OwnerName(void*) { return "Belethor"; }
static void* Owner(void*) { return g_owned ? g_owner : nullptr; }
static int ItemCount(void*, int, int) { return g_items; }
static bool IsStealing(void*) { return g_steal; }
static void Format(const char** out, const char* fmt, ...) {  // the game's string class starts with its char*
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    g_text = buf;
    *out = g_text.c_str();
}
static void* Fill(void* p, int v, size_t n) { return memset(p, v, n); }
static errno_t Copy(char* d, rsize_t n, const char* s) { return strcpy_s(d, n, s); }
static errno_t Append(char* d, rsize_t n, const char* s) { return strcat_s(d, n, s); }
static void ResetInventory(void*, bool leveledOnly) { if (!leveledOnly) ++g_contentsReset; }
static void SetDeleted(void*, bool on) { if (on) ++g_removed; }

constexpr uint32_t kPlaced = 0x000B1176, kPlacedByLightPlugin = 0xFE001800, kCreated = 0xFF000D62;
static void Make(int flags, uint32_t id) {
    memset(g_type, 0, sizeof(g_type));
    memset(g_ref, 0, sizeof(g_ref));
    g_type[0x1A] = kTypeContainer;
    g_type[0xB9] = static_cast<uint8_t>(flags);
    *reinterpret_cast<void***>(g_ref) = g_vtable;
    *reinterpret_cast<uint32_t*>(g_ref + 0x14) = id;
    g_ref[0x1A] = 0x3D;
    *reinterpret_cast<int*>(g_ref + 0x28) = 100;  // reference count
    *reinterpret_cast<void**>(g_ref + 0x40) = g_type;
}

static std::string Text(int flags, uint32_t id = kPlaced) {
    Make(flags, id);
    const char* out = nullptr;
    reinterpret_cast<bool(__fastcall*)(void*, void*, const char**)>(g_base + 0x281ED0)(g_type, g_ref, &out);
    return out ? out : "";
}

enum class After { Kept, Emptied, Removed };
// forced: a script resets the location; otherwise its reset time has passed.
static After Reset(int flags, uint32_t id, bool forced) {
    Make(flags, id);
    g_contentsReset = g_removed = 0;
    uint8_t isForced = forced, due = 1, zoneAllows = 1;
    uint32_t now = 1000;
    void* zone = nullptr;
    void* args[] = { &isForced, &now, &due, &zone, &zoneAllows };
    void* ref = g_ref;
    reinterpret_cast<int(__fastcall*)(void**, void**)>(g_base + 0x2D2CB0)(args, &ref);
    return g_removed ? After::Removed : g_contentsReset ? After::Emptied : After::Kept;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) return puts("usage: image_test <SkyrimSE.exe>"), 2;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    uint8_t* base = g_base = MapImage(argv[1]);
    if (!base) return puts("cannot read the exe"), 2;
    static const uint8_t start[] = { 0x48,0x8B,0xC4,0x48,0x89,0x48,0x08,0x57 };
    if (memcmp(base + 0x281ED0, start, sizeof(start)) != 0) return puts("this test only knows game version 1.7.104.0"), 2;
    const std::vector<uint8_t> original(base + 0x1000, base + 0x1000 + 0x17C64E8);

    // On-screen text. The five strings are "Take All", "Steal from", "Unlock", "Search" and "Empty".
    for (uint32_t s : { 0x20AD508, 0x20AEE58, 0x20AED08, 0x20AD298, 0x20ADA48 })
        *reinterpret_cast<uint64_t*>(base + s) += reinterpret_cast<uint64_t>(base) - 0x140000000;
    *reinterpret_cast<void**>(base + 0x21A05C8) = g_ui;
    *reinterpret_cast<const char**>(g_ui + 0x278) = "";
    *reinterpret_cast<void**>(base + 0x17C91F0) = Ptr(&Copy);
    *reinterpret_cast<void**>(base + 0x17C91D8) = Ptr(&Append);
    Stub(0x301580, Ptr(&Null));  // lock
    Stub(0x301360, Ptr(&Null));
    Stub(0x2E8520, Ptr(&ItemCount));
    Stub(0x2F4A50, Ptr(&IsStealing));
    Stub(0x75ADF0, Ptr(&Null));
    Stub(0x300440, Ptr(&Owner));
    Stub(0x1E8460, Ptr(&OwnerName));
    Stub(0x2F08D0, Ptr(&Name));
    Stub(0x127190, Ptr(&Format));
    Stub(0x15A97F8, Ptr(&Fill));
    // Location reset
    for (uint32_t f : { 0x2F39C0, 0x300AB0, 0x172810, 0x618240, 0x16FF80, 0x1701B0, 0x2E64A0, 0x1D9EB0, 0x164C20, 0x2F60C0,
            0x17ED00, 0x1DA8F0, 0x2D5380, 0x2E5A50, 0x2E5A60, 0x2E6A40, 0x2E5AC0 })
        Stub(f, Ptr(&Null));
    g_vtable[0x450 / 8] = Ptr(&ResetInventory);
    g_vtable[0x118 / 8] = Ptr(&SetDeleted);

    const std::string search = std::string(*reinterpret_cast<const char**>(base + 0x20AD298)) + "\n";
    const std::string steal = std::string(*reinterpret_cast<const char**>(base + 0x20AEE58)) + "\n";
    g_name = "Chest";
    g_items = 3;

    puts("Before the hook");
    Check(search == "Search\n" && Text(kRespawns) == "Search\nChest", "the game's own text is \"Search\", then \"Chest\"");
    Check(Text(0) == Text(kRespawns), "nothing tells the two kinds of container apart (the behaviour being changed)");

    puts("Installing");
    const std::vector<uint8_t> before(base + 0x1000, base + 0x1000 + 0x17C64E8);
    Check(Install(base), "hook installed in the real exe");
    if (!g_getName) return 1;
    size_t changed = 0, outside = 0;
    for (size_t i = 0; i < before.size(); ++i)
        if (before[i] != base[0x1000 + i]) { ++changed; outside += i + 0x1000 < 0x282008 || i + 0x1000 > 0x28200B; }
    Check(changed > 0 && changed <= 4 && outside == 0, "only the address in one call was changed");

    puts("After the hook");
    Check(Text(0) == search + "Chest \xE2\x80\xA2", "does not respawn: marked");
    Check(Text(kRespawns) == search + "Chest", "respawns: not marked");
    Check(Text(0, kCreated) == search + "Chest", "created during play: not marked");
    g_items = 0;
    Check(Text(0) == search + "Chest \xE2\x80\xA2\nEmpty", "empty container: marked, \"Empty\" still shown");
    g_items = 3;
    g_owned = g_steal = true;
    Check(Text(kShowOwner) == steal + "Belethor's Chest \xE2\x80\xA2", "owned container: owner's name and \"Steal from\" are kept");
    Check(Text(kShowOwner | kRespawns) == steal + "Belethor's Chest", "owned and respawning: not marked");
    g_owned = g_steal = false;
    g_name = "";
    Check(Text(0) == search, "no name: left empty");
    g_name.assign(127 - strlen(g_mark), 'x');
    Check(Text(0) == search + g_name + " \xE2\x80\xA2", "longest name that still fits: marked");
    g_name.assign(250, 'x');
    Check(Text(0) == search + g_name, "overlong name: unchanged, no overflow");
    g_name = "Chest";
    Make(0, kPlaced);
    g_type[0x1A] = 0x2B;
    Check(strcmp(HookGetName(g_ref), "Chest") == 0, "anything that is not a container is never marked");

    puts("Other symbols");
    const auto as = [](const char* value) { return symbol::Make(value, true, g_mark); };
    Check(as("star") && Text(0) == search + "Chest *" && as("*") && Text(0) == search + "Chest *", "star, by name or as it is");
    Check(as("Coin") && Text(0) == search + "Chest \xC2\xA4" && as("\xC2\xA4") && Text(0) == search + "Chest \xC2\xA4", "coin, by name or as it is");
    Check(as("[S]") && Text(0) == search + "Chest [S]", "up to three ordinary characters");
    Check(as("diamond") && Text(0) == search + "Chest <font face='$SkyrimSymbolsFont'>\"</font>", "Skyrim's own diamond");
    g_name.assign(127 - strlen(g_mark), 'x');
    Check(Text(0) == search + g_name + g_mark, "longest name that fits with it");
    g_name.assign(128 - strlen(g_mark), 'x');
    Check(Text(0) == search + g_name, "one more: not marked, not cut off");
    g_name = "Chest";
    char mark[symbol::kSize];
    bool refused = true;
    for (const char* bad : { "", "abcd", "<b>", "&", "\xF0\x9F\x98\x80", "\xE2\x98\x85" }) refused &= !symbol::Make(bad, true, mark) && !strcmp(mark, " \xE2\x80\xA2");
    Check(refused, "emoji, formatting and long words are refused, the dot is used");
    bool fits = true;
    for (const auto& s : symbol::kCrosshairOnly) fits &= strlen(s.text) + 2 <= symbol::kSize && !symbol::Make(s.name, false, mark);
    Check(fits, "Skyrim's own symbols are refused for books");

    puts("Reading the setting");
    wchar_t ini[MAX_PATH];
    SiblingPath(L"SkyrimQoL.ini", ini);
    const auto read = [&](const char* line) {
        FILE* f = nullptr;
        if (_wfopen_s(&f, ini, L"wb")) return std::string("cannot write");
        fprintf(f, "[ContainerMarker]\r\n%s\r\n", line);
        fclose(f);
        WritePrivateProfileStringW(nullptr, nullptr, nullptr, ini);
        symbol::Read(L"ContainerMarker", true, g_mark, Log);
        DeleteFileW(ini);
        return std::string(g_mark);
    };
    Check(GetFileAttributesW(ini) == INVALID_FILE_ATTRIBUTES, "no settings file in the way");
    Check(read("Symbol=dagger") == " \xE2\x80\xA0", "by name");
    Check(read("Symbol=\xE2\x80\xA0") == " \xE2\x80\xA0" && read("Symbol=\xC2\xBB") == " \xC2\xBB", "pasted into a file that Notepad saved as UTF-8");
    Check(GetACP() != 1252 || read("Symbol=\x86") == " \xE2\x80\xA0", "pasted into a file with the old character set");
    Check(read("Symbol=") == " \xE2\x80\xA2" && read("Symbol=\xF0\x9F\x93\xA6") == " \xE2\x80\xA2" && read("") == " \xE2\x80\xA2", "empty, emoji or missing: the dot");

    puts("Against the game's own location reset, all flag combinations");
    int marked = 0, lost = 0, emptied = 0, unmarkedSafe = 0;
    for (int flags = 0; flags < 256; ++flags)
        for (uint32_t id : { kPlaced, kPlacedByLightPlugin, kCreated }) {
            const bool star = Text(flags, id).find(g_mark) != std::string::npos;
            const After timed = Reset(flags, id, false), forced = Reset(flags, id, true);
            const bool survives = timed == After::Kept && forced == After::Kept;
            marked += star;
            lost += star && !survives;
            emptied += timed == After::Emptied;
            unmarkedSafe += !star && survives;
        }
    printf("        %d of 768 marked, %d emptied by a timed reset\n", marked, emptied);
    Check(marked == 256 && lost == 0, "everything marked keeps its contents, in timed and forced resets");
    Check(emptied == 256 && unmarkedSafe == 0, "everything not marked is emptied, or can be removed");
    Check(Reset(0, kCreated, true) == After::Removed, "a forced reset removes containers created during play");

    puts("Fail-safe");
    Check(!Install(base) && Text(0) == search + "Chest \xE2\x80\xA2", "a second mod doing the same: no double marker");
    const auto code = base + 0x281FB6;
    const auto restore = [&] { memcpy(code, before.data() + 0x281FB6 - 0x1000, 105); };
    for (uint32_t at : { 0x281FC1u, 0x2F3875u, 0x1E6012u, 0x1C3685u }) {
        restore();
        base[at] ^= 0x01;
        const std::vector<uint8_t> was(code, code + 105);
        Check(!Install(base) && memcmp(was.data(), code, 105) == 0, "changed game code is rejected and left alone");
        base[at] ^= 0x01;
    }
    restore();
    Check(memcmp(code, original.data() + 0x281FB6 - 0x1000, 105) == 0 && Text(0) == search + "Chest", "restored to the original");
    Check(Install(base) && Text(0) == search + "Chest \xE2\x80\xA2", "restored code is accepted again");

    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
