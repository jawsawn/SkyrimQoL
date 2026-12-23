// Adds a symbol to the name of every book that raises a skill or starts a quest.
//
// A book's name is stored once, in the game's record of that book, and everything reads it from there: the
// world, inventories, containers and shops. So the names are changed there, in memory, once a game is running.
// Book names are not written to saves, so without the mod the symbols are simply gone.
//
// Nothing in the game's code is changed. Its own functions are used to look up a book and to set a name.

#pragma once
#include "booklist.h"
#include "player.h"
#include "records.h"
#include "symbol.h"

namespace bookmarker {

using namespace records;

constexpr Logger Log{ "BookMarker" };

constexpr size_t kName = 0x30;                             // the part of a book record that handles its name
constexpr size_t kLists = 0x10, kListSize = 0x18, kBookType = 0x1B;  // the game keeps one list per type of record

struct List { void** items; uint64_t capacity; uint32_t count; };

void** g_bookTable = nullptr;
int(__fastcall* g_getSkill)(void* book) = nullptr;  // -1 if it teaches none
const char*(__fastcall* g_getName)(void* namePart) = nullptr;
void(__fastcall* g_setName)(void* string, const char* name) = nullptr;

void* g_sample = nullptr;  // a marked book, and where it is in the list
uint32_t g_sampleIndex = 0, g_listCount = 0;
bool g_off = false;
char g_mark[symbol::kSize] = " \xE2\x80\xA2";  // what is added to the name

bool IsBook(void* record) {
    return record && At<void**>(record, 0) == g_bookTable && At<void**>(record, kName)[5] == reinterpret_cast<void*>(g_getName);
}

const char* Name(void* book) { return g_getName(static_cast<uint8_t*>(book) + kName); }

bool HasMark(const char* name) {
    const size_t len = name ? strlen(name) : 0, extra = strlen(g_mark);
    return len > extra && memcmp(name + len - extra, g_mark, extra) == 0;
}

bool Mark(void* book) {  // true if the book has the symbol afterwards
    const char* name = Name(book);
    if (HasMark(name)) return true;
    char marked[512];
    const size_t len = name ? strlen(name) : 0, extra = strlen(g_mark) + 1;
    if (!len || len + extra > sizeof(marked)) return false;
    memcpy(marked, name, len);
    memcpy(marked + len, g_mark, extra);
    g_setName(static_cast<uint8_t*>(book) + kName + 8, marked);
    return true;
}

// Null if that file is not in use, or has no such book.
void* FindBook(const char* fileName, uint32_t id) {
    void* record = records::Find(fileName, id);
    return IsBook(record) ? record : nullptr;
}

void MarkAll(const List& books) {
    for (uint32_t i = 0; i < books.count; ++i)
        if (books.items[i] && !IsBook(books.items[i])) {
            g_off = true;
            Log("DISABLED: the game's list of books is not what was expected");
            return;
        }
    int skill = 0, quest = 0;
    for (const uint32_t id : kSkillBooks)
        if (void* book = FindBook("Skyrim.esm", id)) skill += Mark(book);
    for (const Book& entry : kQuestBooks)
        if (void* book = FindBook(entry.file, entry.id)) quest += Mark(book);
    for (uint32_t i = 0; i < books.count; ++i)  // skill books added by other mods
        if (void* book = books.items[i]; book && g_getSkill(book) != -1 && !HasMark(Name(book))) skill += Mark(book);

    g_sample = nullptr;
    g_listCount = books.count;
    for (uint32_t i = 0; i < books.count && !g_sample; ++i)
        if (books.items[i] && HasMark(Name(books.items[i]))) { g_sample = books.items[i]; g_sampleIndex = i; }
    if (!g_sample) g_off = true;
    Log("%d skill books and %d books that start a quest marked, out of %u books", skill, quest, books.count);
}

void __fastcall OnUpdate(void*) {
    if (g_off || !*g_records) return;
    const List& books = At<List>(*g_records, kLists + kListSize * kBookType);
    if (!books.items || !books.count) return;
    // The game reads its data files again when creations are switched on or off, which brings back the old names.
    if (g_sample && books.count == g_listCount && books.items[g_sampleIndex] == g_sample && HasMark(Name(g_sample))) return;
    MarkAll(books);
}

bool Install(uint8_t* base) {
    // Where the lists of records are made: 138 of them, 18h bytes each, starting at +10h.
    uint8_t* make = FindCode(base, "48 89 0D ?? ?? ?? ?? 48 83 C1 10 48 8D 05 ?? ?? ?? ?? 48 89 44 24 20 4C 8D 0D ?? ?? ?? ?? "
        "BA 18 00 00 00 44 8D 42 72");
    uint8_t* skill = FindCode(base, "F6 81 10 01 00 00 01 74 07 8B 81 18 01 00 00 C3 B8 FF FF FF FF C3");
    uint8_t* setName = FindCode(base, "40 55 56 57 41 56 41 57 48 83 EC 30 48 C7 44 24 20 FE FF FF FF 48 89 5C 24 78 4C 8B F1 "
        "44 8B 05 ?? ?? ?? ?? 65 48 8B 04 25 58 00 00 00 B9 68 07 00 00 4E 8B 3C C0 4C 03 F9 41 8B 1F 89 5C 24 60 "
        "C7 44 24 68 64 00 00 00 41 C7 07 64 00 00 00 48 8D 2D ?? ?? ?? ?? 48 85 D2 48 0F 45 EA 49 8B 0E 48 85 C9 "
        "0F 84 83 00 00 00 41 B8 04 00 00 00 48 8D 15");
    g_bookTable = FindFunctionTable(base, ".?AVTESObjectBOOK@@");
    void** nameTable = FindFunctionTable(base, ".?AVTESFullName@@");
    if (!records::Install(base) || !make || !skill || !setName || !g_bookTable || !nameTable) return false;
    if (Rip(make + 3) != reinterpret_cast<uint8_t*>(g_records)) return false;
    auto* getName = static_cast<uint8_t*>(nameTable[5]);  // add rcx, 8 / jmp: the text is 8 bytes into the name part
    if (!InsideImage(base, getName) || !Pattern("48 83 C1 08 E9").Matches(getName)) return false;

    g_getSkill = reinterpret_cast<decltype(g_getSkill)>(skill);
    g_getName = reinterpret_cast<decltype(g_getName)>(getName);
    g_setName = reinterpret_cast<decltype(g_setName)>(setName);
    return player::OnUpdate(base, &OnUpdate);
}

void Start(uint8_t* base) {
    symbol::Read(L"BookMarker", false, g_mark, Log);
    if (Install(base)) Log("ACTIVE: books that raise a skill or start a quest are marked with%s", g_mark);
    else Log("DISABLED: this game version is not recognised, or another mod changed the same code");
}

}  // namespace bookmarker
