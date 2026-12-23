// The symbol that marks containers and books, chosen by name in SkyrimQoL.ini so nobody has to type special characters.
// Only symbols that Skyrim's menu font contains are listed; anything else, such as emoji, would show as an empty box.
#pragma once
#include "common.h"

namespace symbol {

struct Named { const char* name; const char* text; };  // UTF-8, as the game stores names

constexpr Named kPlain[] = {
    { "dot", "\xE2\x80\xA2" },            // •
    { "coin", "\xC2\xA4" },               // ¤
    { "dagger", "\xE2\x80\xA0" },         // †
    { "doubledagger", "\xE2\x80\xA1" },   // ‡
    { "section", "\xC2\xA7" },            // §
    { "arrows", "\xC2\xBB" },             // »
    { "ring", "\xC2\xB0" },               // °
    { "cross", "\xC3\x97" },              // ×
    { "plus", "+" },
    { "star", "*" },
};

// From Skyrim's own symbol fonts. These switch the font inside the text. Book names also appear
// in places that would show that as raw text, so they are for containers only.
constexpr Named kCrosshairOnly[] = {
    { "diamond", "<font face='$SkyrimSymbolsFont'>\"</font>" },
    { "eye", "<font face='$MageScriptFont'>E</font>" },
    { "magestar", "<font face='$MageScriptFont'>N</font>" },
    { "dragon", "<font face='$DragonFont'>D</font>" },
    { "daedric", "<font face='$DaedricFont'>O</font>" },
};

constexpr size_t kSize = 64;

inline const char* Find(const char* value, bool crosshair) {
    for (const Named& s : kPlain)
        if (!_stricmp(value, s.name) || !strcmp(value, s.text)) return s.text;
    if (crosshair)
        for (const Named& s : kCrosshairOnly)
            if (!_stricmp(value, s.name)) return s.text;
    return nullptr;
}

// Up to three ordinary characters can be used as they are. < > & would be read as formatting.
inline bool IsSimple(const char* value) {
    const size_t len = strlen(value);
    if (!len || len > 3) return false;
    for (const char* c = value; *c; ++c)
        if (*c <= ' ' || *c > '~' || strchr("<>&", *c)) return false;
    return true;
}

// Writes a space and the symbol to `mark`. False if the value is not usable; the dot is used then.
inline bool Make(const char* value, bool crosshair, char (&mark)[kSize]) {
    const char* text = Find(value, crosshair);
    const bool ok = text || (IsSimple(value) && !Find(value, true));  // "eye" is not three ordinary characters
    _snprintf_s(mark, _TRUNCATE, " %s", text ? text : ok ? value : kPlain[0].text);
    return ok;
}

inline void Read(const wchar_t* section, bool crosshair, char (&mark)[kSize], const Logger& log) {
    wchar_t ini[MAX_PATH], value[64] = L"dot";
    if (SiblingPath(L"SkyrimQoL.ini", ini)) GetPrivateProfileStringW(section, L"Symbol", L"dot", value, 64, ini);
    char text[256] = "";
    WideCharToMultiByte(CP_UTF8, 0, value, -1, text, sizeof(text), nullptr, nullptr);
    if (Make(text, crosshair, mark)) return;
    // Windows reads the file with its old character set, but Notepad saves UTF-8: a pasted symbol arrives as that.
    char bytes[256] = "";
    WideCharToMultiByte(CP_ACP, 0, value, -1, bytes, sizeof(bytes), nullptr, nullptr);
    if (!Make(bytes, crosshair, mark)) log("Symbol=%s cannot be used here, using \"dot\" instead", bytes);
}

}  // namespace symbol
