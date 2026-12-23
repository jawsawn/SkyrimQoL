// Lets the game's own script loader from the real SkyrimSE.exe read the game's real sleep script, then follows the
// script step by step for different people and beds.
// The addresses are for game version 1.7.104.0; the DLL itself does not use them.
#include "menuplayer.h"
#include "../src/werewolfrest.h"
#include <set>
using namespace werewolfrest;
using Bytes = std::vector<uint8_t>;

// ---- a file in the game's archive, as the game's own reader sees it
static const Bytes* g_file;
static Bytes g_got;         // everything the loader received
static size_t g_at, g_seeks;
static uint32_t StreamRead(void*, uint8_t* to, uint64_t count, uint64_t* got) {
    *got = std::min<uint64_t>(count, g_file->size() - g_at);
    memcpy(to, g_file->data() + g_at, *got);
    g_at += *got;
    return 0;
}
static uint32_t StreamSeek(void*, int64_t by, int from, uint64_t* now) {
    ++g_seeks;
    g_at = static_cast<size_t>(from == 0 ? by : from == 1 ? g_at + by : g_file->size() + by);
    *now = g_at;
    return 0;
}
static void* g_streamTable[0x20];
struct Reader {  // the game's object that reads a script file
    uint8_t stream[0x40] = {}, store[0x40] = {};
    explicit Reader(const Bytes& file) {
        for (void*& f : g_streamTable) f = reinterpret_cast<void*>(&menuplayer::Nothing);
        g_streamTable[0x30 / 8] = reinterpret_cast<void*>(&StreamRead);
        g_streamTable[0x40 / 8] = reinterpret_cast<void*>(&StreamSeek);
        g_file = &file;
        g_at = 0;
        At<void*>(stream, 0) = g_streamTable;
        At<uint32_t>(stream, 8) = static_cast<uint32_t>(file.size());
        At<uint32_t>(stream, 0x10) = 0x1000000;  // still in use afterwards
        static void** const table = FindFunctionTable(g_base, ".?AVStore@SkyrimScript@@");
        At<void*>(store, 0) = table;
        At<void*>(store, 0x28) = stream;
        At<uint16_t>(store, 0x38) = 0x101;  // open, no error
    }
    uint32_t Read(uint32_t count, uint8_t* to) { return reinterpret_cast<uint32_t(*)(void*, uint32_t, uint8_t*)>(At<void**>(store, 0)[kRead])(store, count, to); }
};
static Bytes ReadIn(const Bytes& file, const std::vector<uint32_t>& pieces) {  // pieces: sizes, used in turn
    Reader reader(file);
    Bytes out(file.size());
    for (size_t at = 0, i = 0; at < out.size(); ++i) {
        const uint32_t n = std::min<uint32_t>(pieces[i % pieces.size()], static_cast<uint32_t>(out.size() - at));
        if (reader.Read(n, out.data() + at)) break;
        at += n;
    }
    return out;
}

// ---- a small reader for script files, and an imitation of the script engine for this one script
struct Step { uint8_t op; std::vector<std::string> args; };
struct Parsed { std::map<std::string, std::vector<Step>> functions; std::map<std::string, std::string> locals; };
struct Parser {
    const Bytes& b;
    size_t p = 0;
    std::vector<std::string> names;
    uint32_t U(int n) { uint32_t v = 0; while (n--) v = v << 8 | b.at(p++); return v; }
    std::string S() { const uint32_t n = U(2); p += n; return std::string(b.begin() + p - n, b.begin() + p); }
    std::string N() { return names.at(U(2)); }
    std::string V() {
        switch (U(1)) {
            case 0: return "none";
            case 1: return N();
            case 2: return "\"" + N() + "\"";
            case 3: return "#" + std::to_string(static_cast<int>(U(4)));
            case 4: U(4); return "#float";
            default: return U(1) ? "#1" : "#0";
        }
    }
    Parsed Run() {
        static const int args[] = { 0,3,3,3,3,3,3,3,3,3,2,2,2,2,2,3,3,3,3,3,1,2,2,-3,-2,-3,1,3,3,3,2,2,3,3,4,4 };
        Parsed out;
        p = 16;
        S(); S(); S();
        for (uint32_t n = U(2); n--;) names.push_back(S());
        if (U(1)) { p += 8; for (uint32_t n = U(2); n--;) { p += 7; const uint32_t k = U(2); p += 2 * k; } }
        for (uint32_t n = U(2); n--;) p += 3;
        const auto function = [&](const std::string& name) {
            p += 9;
            for (uint32_t n = U(2); n--;) p += 4;
            for (uint32_t n = U(2); n--;) { const std::string local = N(), type = N(); if (name == "OnSleepStop" || name == "CanGetRestedBonus") out.locals[local] = type; }
            auto& steps = out.functions[name];
            for (uint32_t n = U(2); n--;) {
                Step s{ static_cast<uint8_t>(U(1)), {} };
                for (int k = abs(args[s.op]); k--;) s.args.push_back(V());
                if (args[s.op] < 0) for (int k = atoi(V().c_str() + 1); k--;) s.args.push_back(V());
                steps.push_back(s);
            }
        };
        U(2);  // one script in the file
        p += 2 + 4 + 2 + 2 + 4 + 2;
        for (uint32_t n = U(2); n--;) { p += 8; V(); }
        for (uint32_t n = U(2); n--;) { p += 6 + 4; const uint32_t f = U(1); if (f & 4) p += 2; else { if (f & 1) function("get"); if (f & 2) function("set"); } }
        for (uint32_t n = U(2); n--;) { p += 2; for (uint32_t k = U(2); k--;) { const std::string name = N(); function(name); } }
        return out;
    }
};
struct Person { bool werewolf = false, loverStone = false, spouseHere = false, inn = false, home = false, children = false, woman = false; };
static std::string Sleep(const Parsed& script, const Person& who, const std::set<std::string>& had = {}, const char* first = "OnSleepStop") {  // what you have after waking up, and what you are told
    std::map<std::string, std::string> v;
    std::set<std::string> spells = had;
    std::string told;
    for (const auto& l : script.locals) v[l.first] = l.second == "Bool" ? "#0" : "none";
    const auto value = [&](const std::string& a) { return v.count(a) ? v[a] : a; };
    const auto truth = [&](const std::string& a) { const std::string x = value(a); return x != "none" && x != "#0" && x != "\"\""; };
    const auto flag = [](bool b) { return std::string(b ? "#1" : "#0"); };
    const std::function<void(const std::string&)> run = [&](const std::string& name) {
        const auto& steps = script.functions.at(name);
        for (size_t i = 0, count = 0; i < steps.size(); ++i) {
            if (++count > 1000) { told += " STUCK"; return; }
            const Step& s = steps[i];
            const auto& a = s.args;
            switch (s.op) {
                case 0x0A: v[a[0]] = flag(!truth(a[1])); break;
                case 0x0D: case 0x0E: v[a[0]] = script.locals.count(a[0]) && script.locals.at(a[0]) == "Bool" ? flag(truth(a[1])) : value(a[1]); break;
                case 0x0F: v[a[0]] = flag(value(a[1]) == value(a[2])); break;
                case 0x13: v[a[0]] = flag(atoi(value(a[1]).c_str() + 1) >= atoi(value(a[2]).c_str() + 1)); break;
                case 0x1A: told += "returns " + value(a[0]); return;
                case 0x14: i += atoi(a[0].c_str() + 1) - 1; break;
                case 0x16: if (!truth(a[0])) i += atoi(a[1].c_str() + 1) - 1; break;
                case 0x1C: v[a[2]] = flag(who.werewolf); break;  // the only property it asks for
                case 0x19: v[a[2]] = "player"; break;
                case 0x17: {
                    const std::string &f = a[0], &on = a[1], &to = a[2];
                    if (f == "Show") told += (told.empty() ? "" : ",") + on.substr(2, on.find("Message") - 2);
                    else if (f == "HasSpell") v[to] = flag(who.loverStone);
                    else if (f == "IsRunning") v[to] = flag(on.find("Marriage") != std::string::npos ? who.spouseHere : who.children);
                    else if (f == "GetStage") v[to] = "#10";
                    else if (f == "GetActorRef") v[to] = "spouse";
                    else if (f == "GetCurrentLocation") v[to] = "here";
                    else if (f == "GetLocation") v[to] = who.children ? "here" : "there";
                    else if (f == "HasKeyword") v[to] = flag(a[3].find("Inn") != std::string::npos ? who.inn : who.home);
                    else if (f == "GetActorBase") v[to] = "base";
                    else if (f == "GetSex") v[to] = who.woman ? "#1" : "#0";
                    else if (f == "AddSpell") spells.insert(a[3].substr(2, a[3].size() - 6));
                    else if (f == "RemoveSpell") spells.erase(a[3].substr(2, a[3].size() - 6));
                    else if (f.find("Remove") == 0) run(f);
                    else told += " UNKNOWN " + f;
                    break;
                }
                default: told += " UNKNOWN STEP " + std::to_string(s.op);
            }
        }
    };
    v["showMessages"] = "#1";
    run(first);
    std::string all;
    for (const auto& s : spells) all += (all.empty() ? "" : "+") + s;
    return (all.empty() ? "nothing" : all) + " / " + told;
}
static void Expect(const std::string& got, const std::string& want, const char* what) {
    Check(got == want, what);
    if (got != want) printf("        got  %s\n        want %s\n", got.c_str(), want.c_str());
}

// ---- the game's own script loader
static std::vector<std::pair<uint8_t*, size_t>> g_blocks;
static void* Allocate(void*, size_t size, size_t align, bool) {
    void* p = menuplayer::Allocate(nullptr, size, align, false);
    g_blocks.push_back({ static_cast<uint8_t*>(p), size });
    return p;
}
static void* AllocateBriefly(void*, size_t size, size_t align) { return Allocate(nullptr, size, align, false); }
static int g_errors;
static void LoaderError(void*, const char* text) { ++g_errors; printf("        loader: %.200s\n", text ? text : ""); }
static bool LoadWithGame(const Bytes& file, bool hooked, const char* name = "PlayerSleepQuestScript") {
    Reader reader(file);
    void* table[12];
    memcpy(table, At<void*>(reader.store, 0), sizeof(table));
    if (!hooked) table[kRead] = g_base + 0x9CEF50;
    static uint32_t(*inner)(void*, uint32_t, uint8_t*);
    inner = reinterpret_cast<decltype(inner)>(table[kRead]);
    table[kRead] = reinterpret_cast<void*>(+[](void* s, uint32_t n, uint8_t* to) { const uint32_t e = inner(s, n, to); g_got.insert(g_got.end(), to, to + n); return e; });
    At<void*>(reader.store, 0) = table;
    uint8_t loader[0x40] = {}, log[0x200] = {};
    static uint8_t type[0x1000];
    memset(type, 0, sizeof(type));
    At<void*>(loader, 0) = FindFunctionTable(g_base, ".?AVCompiledScriptLoader@BSScript@@");
    At<void*>(loader, 8) = log;
    At<void*>(loader, 0x10) = reader.store;
    g_got.clear();
    g_blocks.clear();
    g_seeks = 0;
    return Real<bool(void*, const char*, void*)>(0x14A42C0)(loader, name, type);
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: werewolfrest_test <SkyrimSE.exe>"), 2;
    g_threadData[0] = 0;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    std::wstring folder = argv[1];
    folder.erase(folder.find_last_of(L"\\/") + 1);
    if (!menuplayer::ReadArchive(folder + L"Data\\Skyrim - Misc.bsa")) return puts("cannot read the scripts"), 2;
    if (!menuplayer::ReadArchive(folder + L"Data\\ccqdrsse001-survivalmode.bsa")) return puts("cannot read Survival Mode"), 2;
    menuplayer::ResolveImports();
    AddVectoredExceptionHandler(1, menuplayer::OnCrash);
    Stub(0xCDE810, &menuplayer::Nothing);
    Stub(0xCDE250, &Allocate);
    Stub(0xCDE6A0, &menuplayer::Free);
    Stub(0xCDF660, &AllocateBriefly);  // memory only needed while loading
    Stub(0xCDFC60, &menuplayer::Nothing);
    At<uint32_t>(g_base, 0x369AC98) = 2;
    Stub(0x149A2D0, &menuplayer::Zero);  // how many errors there were
    Stub(0x149A1F0, &menuplayer::Zero);
    Stub(0x1499D90, &LoaderError);
    Stub(0x1499F20, &LoaderError);

    const Bytes original = menuplayer::g_files["playersleepquestscript.pex"];
    Check(original.size() == kFiles[0].size, "the game's sleep script");
    const Parsed before = Parser{ original }.Run();
    puts("As the game is");
    Person wolf, man;
    wolf.werewolf = true;
    Expect(Sleep(before, man), "Rested / Rested", "a bed anywhere: Rested");
    Expect(Sleep(before, wolf), "nothing / BeastBlood", "a werewolf gets nothing");
    Check(LoadWithGame(original, false) && g_got.size() == original.size() && g_got == original, "the game's loader takes the script, from start to end");
    printf("        %zu blocks of memory, %zu jumps in the file\n", g_blocks.size(), g_seeks);
    LoadWithGame(original, false);  // again, as the names in it are only stored the first time
    const auto blocks = g_blocks;

    void** table = FindGame(g_base);
    Check(table && static_cast<uint8_t*>(table[kRead]) == g_base + 0x9CEF50 && static_cast<uint8_t*>(table[kGetSize]) == g_base + 0x9CEE30, "found");
    if (!table) return 1;
    Check(Install(table), "installed");
    Check(!FindGame(g_base), "a second copy refuses");

    puts("The script on its way into memory");
    const Bytes changed = ReadIn(original, { kFiles[0].size });
    std::vector<size_t> where;
    for (size_t i = 0; i < changed.size(); ++i) if (changed[i] != original[i]) where.push_back(i);
    Check(where == std::vector<size_t>{ 0x9F2, 0x9F6, 0xD80 }, "exactly three bytes differ");
    Check(ReadIn(original, { 1 }) == changed && ReadIn(original, { 1, 2, 4 }) == changed && ReadIn(original, { 7, 1000, 3 }) == changed, "the same in pieces of any size");
    Check(LoadWithGame(original, true) && g_errors == 0, "the game's loader takes it");
    Check(g_got == changed, "and got the changed bytes");
    int differences = 0, others = 0;
    Check(g_blocks.size() == blocks.size(), "it built the same things from it");
    for (size_t i = 0; i < blocks.size() && i < g_blocks.size(); ++i)
        for (size_t k = 0; k + 4 <= std::min(blocks[i].second, g_blocks[i].second); k += 4) {
            const uint32_t a = At<uint32_t>(blocks[i].first, k), b = At<uint32_t>(g_blocks[i].first, k);
            if ((a == 1 && b == 0) || (a == 25 && b == 1)) ++differences;
            else if (a != b && a < 0x1000 && b < 0x1000) ++others;
        }
    printf("        changed numbers in memory: %d, other small numbers: %d\n", differences, others);
    Check(differences == 2, "both numbers arrived in memory");

    puts("After sleeping");
    const Parsed after = Parser{ changed }.Run();
    int same = 0, wolves = 0, total = 0;
    for (int i = 0; i < 64; ++i) {
        Person p{ false, (i & 1) != 0, (i & 2) != 0, (i & 4) != 0, (i & 8) != 0, (i & 16) != 0, (i & 32) != 0 }, w = p;
        w.werewolf = true;
        for (const std::set<std::string>& had : { std::set<std::string>{}, std::set<std::string>{ "Rested" }, std::set<std::string>{ "WellRested", "BYOHAdoptionSleepAbilityMale" } }) {
            ++total;
            const std::string normal = Sleep(before, p, had);
            if (normal.find("UNKNOWN") != std::string::npos || normal.find("STUCK") != std::string::npos) printf("        %s\n", normal.c_str());
            same += Sleep(after, p, had) == normal;
            wolves += Sleep(after, w, had) == normal;
        }
    }
    printf("        %d kinds of nights\n", total);
    Check(same == total, "nothing changes for anyone else");
    Check(wolves == total, "a werewolf gets exactly what anyone else would");
    Expect(Sleep(after, wolf), "Rested / Rested", "a werewolf in any bed: Rested");
    Person inn = wolf, home = wolf, family = wolf, stone = wolf;
    inn.inn = home.home = family.home = family.spouseHere = family.children = stone.loverStone = true;
    Expect(Sleep(after, inn), "WellRested / WellRested", "in an inn: Well Rested");
    printf("        at home: %s\n", Sleep(after, home).c_str());
    Check(Sleep(after, home).find("WellRested") == 0, "at home: Well Rested");
    printf("        with spouse and children: %s\n", Sleep(after, family).c_str());
    Check(Sleep(after, family).find("MarriageSleepAbility") != std::string::npos && Sleep(after, family).find("Adoption") != std::string::npos, "with spouse and children: both of theirs");
    Expect(Sleep(after, stone), "nothing / ", "with the Lover Stone: nothing, as for everyone");

    puts("Survival Mode");
    const Bytes survival = menuplayer::g_files["survival_needexhaustion.pex"], survivalChanged = ReadIn(survival, { 1, 2, 4 });
    where.clear();
    for (size_t i = 0; i < survival.size(); ++i) if (survival[i] != survivalChanged[i]) where.push_back(i);
    Check(survival.size() == kFiles[1].size && where == std::vector<size_t>{ 0x2BD0 }, "exactly one byte differs");
    Check(ReadIn(survival, { kFiles[1].size }) == survivalChanged, "the same in one piece");
    const Parsed cold = Parser{ survival }.Run(), warm = Parser{ survivalChanged }.Run();
    const auto may = [](const Parsed& script, const Person& who) { return Sleep(script, who, {}, "CanGetRestedBonus"); };
    Expect(may(cold, man), "nothing / returns #1", "before: anyone may get the bonus");
    Expect(may(cold, wolf), "nothing / BeastBloodreturns #0", "before: a werewolf may not");
    Expect(may(warm, man), "nothing / returns #1", "now: anyone");
    Expect(may(warm, wolf), "nothing / returns #1", "now: a werewolf too");
    Expect(may(warm, stone), "nothing / returns #0", "with the Lover Stone still nobody");
    Check(LoadWithGame(survival, false, "Survival_NeedExhaustion") && g_got == survival, "the game's loader takes the original");
    Check(LoadWithGame(survival, true, "Survival_NeedExhaustion") && g_errors == 0 && g_got == survivalChanged, "and the changed one");

    puts("Other scripts");
    Bytes edited = original;
    edited[0x700] ^= 1;
    Check(ReadIn(edited, { 1, 2, 4 }) == edited, "the sleep script changed by another mod is left alone");
    edited = original;
    edited.push_back(0);
    Check(ReadIn(edited, { 1, 2, 4 }) == edited, "also if only its size differs");
    edited = original;
    edited[0xB00] ^= 1;
    const Bytes late = ReadIn(edited, { 5 });
    Check(late[0xD80] == edited[0xD80], "a difference further down stops the rest");
    size_t scripts = 0, touched = 0;
    for (const auto& f : menuplayer::g_files) {
        if (f.first.size() < 4 || f.first.substr(f.first.size() - 4) != ".pex" || f.first == "playersleepquestscript.pex" || f.first == "survival_needexhaustion.pex") continue;
        ++scripts;
        touched += ReadIn(f.second, { 1, 2, 4, 40 }) != f.second;
    }
    printf("        %zu other scripts of the game\n", scripts);
    Check(scripts > 5000 && touched == 0, "every other script arrives unchanged");
    Reader first(original), *second = new Reader(original);
    Bytes a(kFiles[0].size), b(kFiles[0].size);
    g_at = 0;
    bool ok = first.Read(0x800, a.data()) == 0;
    g_at = 0;
    ok &= second->Read(kFiles[0].size, b.data()) == 0;
    Check(ok && b == changed, "it is changed again each time a game is loaded");
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
