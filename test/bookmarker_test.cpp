// Runs the book marker on the real SkyrimSE.exe code with a made-up set of loaded files and books.
// Real game code: finding a file, its place in the load order, finding a record by ID, reading and setting a
// name, and "which skill does this teach?". Only the shared text storage and the locks are replaced.
// The addresses are for game version 1.7.104.0; the DLL itself does not use them.
#include "gamedata.h"
#include "../src/bookmarker.h"
using namespace bookmarker;

static std::vector<void*> g_books;
static void** g_table;
static int g_updates, g_texts;

static void Update(void*, float) { ++g_updates; }
static void SetText(char** string, const char* text) { *string = _strdup(text); ++g_texts; }
static void TempText(char** out, uint32_t size) { *out = static_cast<char*>(malloc(size)); }
static void Frame() { static uint8_t player[0x1000]; reinterpret_cast<void(__fastcall*)(void*, float)>(g_table[0xAD])(player, 0.016f); }

static uint8_t* Book_(const std::string& fileName, uint32_t id, const char* name, int skill = -1, bool tome = false) {
    auto* book = static_cast<uint8_t*>(calloc(1, 0x130));
    At<void*>(book, 0) = g_base + 0x1816DE0;
    At<void*>(book, 0x30) = g_base + 0x1817080;
    At<uint8_t>(book, 0x1A) = 0x1B;
    At<const char*>(book, 0x38) = name;
    At<uint8_t>(book, 0x110) = static_cast<uint8_t>((skill >= 0 ? 1 : 0) | (tome ? 4 : 0));
    At<int>(book, 0x118) = skill;
    Add(fileName, id, book);
    g_books.push_back(book);
    return book;
}
static const char* Shown(const void* book) { return Real<const char*(const void*)>(0x146720)(static_cast<const uint8_t*>(book) + 0x30); }
static bool Is(const void* book, const char* text) { return Shown(book) && strcmp(Shown(book), text) == 0; }

int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || !MapImage(argv[1])) return puts("usage: bookmarker_test <SkyrimSE.exe>"), 2;
    g_threadData[0] = 0;
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    setvbuf(stdout, nullptr, _IONBF, 0);
    puts("Finding the game code");
    const bool installed = bookmarker::Install(g_base);
    Check(installed, "everything found, and called on every player update");
    if (!installed) return 1;
    g_table = player::FunctionTable(g_base);
    const auto at = [](auto fn, uint32_t rva) { return reinterpret_cast<uint8_t*>(fn) == g_base + rva; };
    Check(at(g_records, 0x219DED8) && at(g_findFile, 0x1BD730) && at(g_isLoaded, 0x1CC700) && at(g_toLoadedId, 0x1CE440) && at(g_findRecord, 0x1E5860) &&
        at(g_getSkill, 0x27FEB0) && at(g_getName, 0x146720) && at(g_setName, 0x20D150) && at(g_bookTable, 0x1816DE0), "at the expected addresses");
    Stub(0x745200, &Update);
    Stub(0xEB1430, &SetText);   // the game's shared text storage
    Stub(0xCDDF40, &TempText);  // short-lived memory
    Stub(0xCDDFD0, &Nothing);
    At<void*>(g_base, 0x17C91E0) = reinterpret_cast<void*>(static_cast<errno_t(*)(char*, rsize_t, const char*, rsize_t)>(&strncpy_s));
    At<void*>(g_base, 0x17C91F0) = reinterpret_cast<void*>(static_cast<errno_t(*)(char*, rsize_t, const char*)>(&strcpy_s));
    StartData();

    puts("Before the game has loaded its data");
    Frame();
    Check(g_updates == 1 && !g_off, "nothing happens");
    *g_records = g_data;
    Frame();
    Check(!g_off && !g_texts, "nothing happens while the list of books is empty");

    puts("In the game");
    const std::string missing = "ccbgssse019-staffofsheogorath.esl", switchedOff = "ccbgssse003-zombies.esl";
    for (const char* name : { "Skyrim.esm", "Update.esm", "Dawnguard.esm", "HearthFires.esm", "Dragonborn.esm" }) File(name);
    File("other.esl");
    File(switchedOff, false);
    int i = 0;
    for (const uint32_t id : kSkillBooks) Book_("Skyrim.esm", id, "Skill Book", i++ % 18 + 6);
    for (const Book& b : kQuestBooks) if (b.file != missing && b.file != switchedOff) Book_(b.file, b.id, "Quest Book");
    uint8_t* read = static_cast<uint8_t*>(g_named["Skyrim.esm:" + std::to_string(kSkillBooks[7])]);
    At<uint8_t>(read, 0x110) = 8;  // what the game leaves after a skill book was read
    At<int>(read, 0x118) = -1;
    uint8_t* plain = Book_("Skyrim.esm", 0x01ACB4, "The Book of the Dragonborn");
    uint8_t* tome = Book_("Skyrim.esm", 0x0A26E2, "Spell Tome: Flames", -1, true);
    uint8_t* sameId = Book_("Update.esm", 0x0ED608, "Other File, Same ID");
    uint8_t* sameLight = Book_("other.esl", 0x819, "Other Light File, Same ID");
    uint8_t* modSkill = Book_("other.esl", 0x900, "Skill Book From a Mod", 10);
    uint8_t* noName = Book_("Update.esm", 0x000901, nullptr, 11);
    uint8_t* emptyName = Book_("Update.esm", 0x000902, "", 11);
    static char longName[600];
    memset(longName, 'x', 599);
    uint8_t* tooLong = Book_("Update.esm", 0x000903, longName, 12);
    auto* lost = static_cast<uint8_t*>(g_named["Skyrim.esm:" + std::to_string(0x0ED608)]);
    At<const char*>(lost, 0x38) = "<ID=0000ABCD>Lost Legends";  // the other way the game stores a name
    List& list = At<List>(g_data, 0x298);
    list = { g_books.data(), g_books.size(), static_cast<uint32_t>(g_books.size()) };

    LARGE_INTEGER t0, t1, f;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t0);
    Frame();
    QueryPerformanceCounter(&t1);
    printf("        %u books took %.2f ms\n", list.count, 1000.0 * (t1.QuadPart - t0.QuadPart) / f.QuadPart);
    const auto countSkill = [] { int n = 0; for (uint32_t id : kSkillBooks) n += Is(g_named["Skyrim.esm:" + std::to_string(id)], "Skill Book \xE2\x80\xA2"); return n; };
    const auto countQuest = [] { int n = 0; for (const Book& b : kQuestBooks) if (auto it = g_named.find(std::string(b.file) + ":" + std::to_string(b.id)); it != g_named.end()) n += Is(it->second, "Quest Book \xE2\x80\xA2"); return n; };
    const int quests = static_cast<int>(std::size(kQuestBooks)) - 3;  // two files are not in use, one name differs
    Check(countSkill() == 90, "all 90 skill books have a star");
    Check(Is(read, "Skill Book \xE2\x80\xA2"), "also one that was already read");
    Check(countQuest() == quests, "all quest books have a star");
    Check(Is(lost, "Lost Legends \xE2\x80\xA2") && !strcmp(At<const char*>(lost, 0x38), "<ID=0000ABCD>Lost Legends \xE2\x80\xA2"), "a name stored with a text number keeps it");
    Check(Is(plain, "The Book of the Dragonborn") && Is(tome, "Spell Tome: Flames"), "an ordinary book and a spell tome have none");
    Check(Is(sameId, "Other File, Same ID") && Is(sameLight, "Other Light File, Same ID"), "books from other files with the same ID have none");
    Check(Is(modSkill, "Skill Book From a Mod \xE2\x80\xA2"), "a skill book added by a mod has one");
    Check(!At<void*>(noName, 0x38) && Is(emptyName, "") && Is(tooLong, longName), "missing, empty and overlong names are left alone");
    Check(!g_off, "still running");

    puts("Later");
    const int texts = g_texts;
    for (int n = 0; n < 1000; ++n) Frame();
    Check(g_texts == texts && countSkill() == 90, "1000 more updates change nothing: one star each");
    for (void* b : g_books) if (HasMark(Shown(b))) At<const char*>(b, 0x38) = "Fresh";
    Frame();
    int marked = 0;
    for (void* b : g_books) marked += Is(b, "Fresh \xE2\x80\xA2");
    Check(marked == 90 + quests + 2, "after the game reads its files again, the stars come back");  // + the two with other names
    std::vector<void*> fewer(g_books.begin() + 1, g_books.end());
    list = { fewer.data(), fewer.size(), static_cast<uint32_t>(fewer.size()) };
    Frame();
    Check(!g_off && Is(fewer[0], "Fresh \xE2\x80\xA2"), "a changed list of books is fine too");

    puts("If the game's list were something else");
    static uint8_t notABook[0x130];
    At<void*>(notABook, 0) = g_base + 0x17F9F80;
    fewer[3] = notABook;
    fewer.pop_back();
    --list.count;
    const int before = g_texts;
    Frame();
    Frame();
    Check(g_off && g_texts == before, "it switches itself off and changes nothing");
    printf("%s\n", g_failures ? "FAILED" : "PASSED");
    return g_failures != 0;
}
