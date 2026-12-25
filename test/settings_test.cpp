// Reads SkyrimQoL.ini the way the features do: the shipped file, a changed one, and the layout from before version 0.28.
// usage: settings_test [SkyrimSE.exe, not needed], started from the folder that contains dist
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include "../src/common.h"

static int g_failures = 0;
static void Check(bool ok, const char* what) { printf("  %s  %s\n", ok ? "ok  " : "FAIL", what); g_failures += !ok; }

static wchar_t g_ini[MAX_PATH];
static void Write(const std::string& text) {
    std::ofstream(g_ini, std::ios::binary) << text;
    WritePrivateProfileStringW(nullptr, nullptr, nullptr, g_ini);
}
static std::wstring Text(const wchar_t* feature, const wchar_t* key, const wchar_t* fallback) {
    wchar_t value[64];
    SettingText(feature, key, fallback, value, 64);
    return value;
}

struct Number { const wchar_t *feature, *key; const char* name; int standard; };
constexpr Number kNumbers[] = {
    { L"FPS", L"FPSLimit", "FPSLimit", 120 }, { L"FPS", L"VSync", "FPSVSync", 0 },
    { L"HorseWhistle", L"RunToYou", "HorseWhistleRunToYou", 0 }, { L"FasterIntro", L"Speed", "FasterIntroSpeed", 200 },
    { L"FasterIntro", L"UntilDragon", "FasterIntroUntilDragon", 1 }, { L"ChopWood", L"Chance", "ChopWoodChance", 33 },
    { L"ChopWood", L"Amount", "ChopWoodAmount", 1 }, { L"ContainerPreview", L"Background", "ContainerPreviewBackground", 50 },
    { L"CheaperTraining", L"GoldPerLevel", "CheaperTrainingGoldPerLevel", 10 },
    { L"CheaperTraining", L"ExtraGold", "CheaperTrainingExtraGold", 0 }, { L"FastWait", L"Speed", "FastWaitSpeed", 500 },
};
struct Word { const wchar_t *feature, *key; const char* name; const wchar_t* standard; };
constexpr Word kWords[] = {
    { L"ContainerMarker", L"Symbol", "ContainerMarkerSymbol", L"dot" }, { L"BookMarker", L"Symbol", "BookMarkerSymbol", L"dot" },
    { L"UnlearnedMarker", L"Symbol", "UnlearnedMarkerSymbol", L"dot" }, { L"StoreAll", L"Key", "StoreAllKey", L"V" },
    { L"HorseWhistle", L"Key", "HorseWhistleKey", L"H" }, { L"LeftHandKey", L"Key", "LeftHandKeyLetter", L"G" },
};
static std::string Narrow(const wchar_t* w) { std::string s; for (; *w; ++w) s += static_cast<char>(*w); return s; }

int main() {
    if (!SiblingPath(L"SkyrimQoL.ini", g_ini) || GetFileAttributesW(g_ini) != INVALID_FILE_ATTRIBUTES) return puts("a settings file is in the way"), 2;
    std::stringstream file, code;
    file << std::ifstream("dist/SkyrimQoL.ini", std::ios::binary).rdbuf();
    code << std::ifstream("src/main.cpp", std::ios::binary).rdbuf();
    if (file.str().empty() || code.str().empty()) return puts("start it from the folder that contains dist"), 2;

    puts("The shipped file");
    std::map<std::string, std::string> shipped;
    std::string line, above;
    bool twice = false, ordered = true, oneLine = true, plain = true;
    int sections = 0;
    std::string feature, groups;
    for (std::stringstream s(file.str()); std::getline(s, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        for (char c : line) plain &= c >= ' ' && c <= '~';
        oneLine &= !(line[0] == ';' && above[0] == ';') && line.size() <= 130;
        sections += line[0] == '[';
        if (line.rfind("; ==== ", 0) == 0) groups += line.substr(7, line.find(':') - 7) + ", ";
        if (const size_t at = line.find('='); line[0] != ';' && at != std::string::npos) {
            const std::string name = line.substr(0, at);
            twice |= !shipped.emplace(name, line.substr(at + 1)).second;
            if (code.str().find("L\"" + name + "\"") != std::string::npos) feature = name;  // a switch
            else ordered &= name.rfind(feature, 0) == 0;                                     // below its own switch
        }
        above = line;
    }
    Check(plain && sections == 1 && !twice, "plain text, one section, nothing twice");
    Check(oneLine, "every description is one line of at most 130 characters");
    Check(ordered, "every other setting is below the switch of its feature");
    Check(groups == "ESSENTIALS, QUALITY AND FUN OF LIFE, BUG FIXES, ", "three groups: essentials first, bug fixes last");
    int switches = 0;
    bool known = true;
    const std::string text = code.str();
    for (size_t at = 0; (at = text.find("(Enabled(L\"", at)) != std::string::npos; ++at) {
        const size_t from = at + 11, to = text.find('"', from);
        const std::string name = text.substr(from, to - from);
        ++switches;
        if (!shipped.count(name) || shipped[name] != (name == "SkipLogos" ? "0" : "1")) { known = false; printf("        %s\n", name.c_str()); }
    }
    Check(known && switches == 34, "all 34 switches are there, on except SkipLogos");
    Check(shipped.size() == switches + std::size(kNumbers) + std::size(kWords), "and nothing that is not used");

    const auto numbers = [&](int add) { for (const Number& n : kNumbers) if (SettingInt(n.feature, n.key, -5) != n.standard + add) return false; return true; };
    const auto words = [&](const wchar_t* wanted) { for (const Word& w : kWords) if (Text(w.feature, w.key, L"?") != (wanted ? wanted : w.standard)) return false; return true; };
    Write(file.str());
    Check(numbers(0) && words(nullptr), "its values are the standard ones");
    Check(SettingInt(L"Features", L"SkipLogos", 1) == 0 && SettingInt(L"Features", L"PowerCooldowns", 0) == 1, "switches are read");

    puts("Changed values");
    std::string now = "[Features]\r\n", old = "[Features]\r\nFPS=0\r\n", both;
    for (const Number& n : kNumbers) now += n.name + ("=" + std::to_string(n.standard + 7)) + "\r\n", old += "[" + Narrow(n.feature) + "]\r\n";
    for (const Word& w : kWords) now += w.name + std::string("=x\r\n");
    Write(now);
    Check(numbers(7) && words(L"x"), "every setting is read from below its switch");
    old = "[Features]\r\nFPS=0\r\n";
    std::map<std::string, std::string> parts;  // Windows reads only the first section of a name
    for (const Number& n : kNumbers) parts[Narrow(n.feature)] += Narrow(n.key) + "=" + std::to_string(n.standard + 9) + "\r\n";
    for (const Word& w : kWords) parts[Narrow(w.feature)] += Narrow(w.key) + "=y\r\n";
    for (const auto& [name, lines] : parts) old += "[" + name + "]\r\n" + lines;
    Write(old);
    Check(numbers(9) && words(L"y") && SettingInt(L"Features", L"FPS", 1) == 0, "a file from before 0.28 still works");
    Write(now + old.substr(old.find("[", 1)));
    Check(numbers(7) && words(L"x"), "with both, the new place counts");
    DeleteFileW(g_ini);
    Check(SettingInt(L"ChopWood", L"Chance", 33) == 33 && Text(L"StoreAll", L"Key", L"V") == L"V", "without a file: the standard values");
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
