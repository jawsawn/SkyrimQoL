// Starts the game's own menu player (Scaleform) inside a test, without starting the game, and loads the
// game's real menu files into it. Only memory, file access and the parts that need a running game are
// replaced. The addresses are for game version 1.7.104.0; the DLL itself does not use them.
#pragma once
#include "image.h"
#include "../src/menuvalue.h"
#include <functional>
#include <map>
#include <string>

namespace menuplayer {

inline std::map<std::string, std::vector<uint8_t>> g_files;  // lower-case name without folder -> contents

// ---- the game's archive "Skyrim - Interface.bsa"
inline std::vector<uint8_t> Unpack(const uint8_t* p, size_t size) {  // LZ4 frame
    std::vector<uint8_t> out;
    const uint8_t flags = p[4];
    const uint8_t* const end = p + size;
    p += 7 + (flags & 8 ? 8 : 0);
    while (p + 4 <= end) {
        uint32_t n;
        memcpy(&n, p, 4);
        p += 4;
        if (!n) break;
        const uint8_t* const stop = p + (n & 0x7FFFFFFF);
        if (n >> 31) out.insert(out.end(), p, stop);
        else for (const uint8_t* q = p; q < stop;) {
            const auto length = [&](size_t len) { if (len == 15) for (uint8_t b = 255; b == 255;) len += b = *q++; return len; };
            const uint8_t token = *q++;
            const size_t plain = length(token >> 4);
            out.insert(out.end(), q, q + plain);
            q += plain;
            if (q >= stop) break;
            const size_t back = q[0] | q[1] << 8;
            q += 2;
            for (size_t copy = length(token & 15) + 4, from = out.size() - back; copy--; ++from) out.push_back(uint8_t(out[from]));
        }
        p = stop + (flags & 16 ? 4 : 0);
    }
    return out;
}

inline bool ReadArchive(const std::wstring& path) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    std::vector<uint8_t> d(GetFileSize(f, nullptr));
    DWORD got = 0;
    ReadFile(f, d.data(), static_cast<DWORD>(d.size()), &got, nullptr);
    CloseHandle(f);
    const uint32_t* head = reinterpret_cast<uint32_t*>(d.data());
    if (d.size() < 36 || memcmp(d.data(), "BSA", 4) != 0 || head[1] != 105) return false;
    const uint32_t flags = head[3], folders = head[4], fileCount = head[5], folderNames = head[6];
    const uint8_t* at = d.data() + 36 + folders * 24;
    const char* name = reinterpret_cast<const char*>(at + folderNames + folders + fileCount * 16);
    for (uint32_t i = 0; i < folders; ++i) {
        const uint32_t files = At<uint32_t>(d.data() + 36 + i * 24, 8);
        at += 1 + *at;
        for (uint32_t k = 0; k < files; ++k, at += 16, name += strlen(name) + 1) {
            uint32_t size, offset;
            memcpy(&size, at + 8, 4);
            memcpy(&offset, at + 12, 4);
            const bool packed = ((flags & 4) != 0) != ((size & 0x40000000) != 0);
            size &= 0x3FFFFFFF;
            const uint8_t* p = d.data() + offset;
            if (flags & 0x100) { size -= 1 + *p; p += 1 + *p; }
            g_files[name] = packed ? Unpack(p + 4, size - 4) : std::vector<uint8_t>(p, p + size);
        }
    }
    return true;
}

// ---- the interface the menu player reads files through
struct File {
    int refs = 1;
    char path[8] = {};
    const std::vector<uint8_t>* data;
    int at = 0;
    explicit File(const std::vector<uint8_t>* d) : data(d) {}
    virtual void* Destroy(unsigned) { return this; }
    virtual const char* GetPath() { return path; }
    virtual bool IsValid() { return true; }
    virtual bool IsWritable() { return false; }
    virtual int Tell() { return at; }
    virtual int64_t TellL() { return at; }
    virtual int Length() { return static_cast<int>(data->size()); }
    virtual int64_t LengthL() { return static_cast<int64_t>(data->size()); }
    virtual int Error() { return 0; }
    virtual int Write(const void*, int) { return 0; }
    virtual int Read(void* to, int n) {
        n = std::min(n, Length() - at);
        if (n > 0) { memcpy(to, data->data() + at, n); at += n; }
        return n;
    }
    virtual int Skip(int n) { n = std::min(n, Length() - at); at += n; return n; }
    virtual int Available() { return Length() - at; }
    virtual bool Flush() { return true; }
    virtual int Seek(int to, int from) { return at = from == 0 ? to : from == 1 ? at + to : Length() - to; }
    virtual int64_t SeekL(int64_t to, int from) { return Seek(static_cast<int>(to), from); }
    virtual bool ChangeSize(int) { return false; }
    virtual int CopyFrom(void*, int) { return -1; }
    virtual bool Close() { return true; }
};

inline void* OpenFile(void*, const char* path) {
    std::string name = path;
    name = name.substr(name.find_last_of("/\\") + 1);
    for (char& c : name) c = static_cast<char>(tolower(c));
    const auto it = g_files.find(name);
    return it == g_files.end() ? nullptr : new File(&it->second);
}

// ---- the font settings file, read through the game's own stream interface
struct Stream {
    virtual void* Destroy(unsigned) { return this; }
    virtual bool Good() { return true; }
    virtual void Seek(int) {}
    virtual uint32_t Position() { return 0; }
    virtual void Info(uint32_t (&out)[8]) { out[2] = 0; }
    uint32_t done = 0;
    uint32_t(*read)(Stream*, char*, uint32_t, uint32_t*, uint32_t) = [](Stream* s, char* to, uint32_t n, uint32_t*, uint32_t) {
        const auto& f = g_files["fontconfig.txt"];
        n = std::min(n, static_cast<uint32_t>(f.size() - s->at));
        memcpy(to, f.data() + s->at, n);
        s->at += n;
        return n;
    };
    size_t at = 0;
};
inline Stream* FontSettings(void*) { static Stream s; return &s; }
inline bool Yes(void*) { return true; }

// ---- parts of the game that are not running
inline void* Allocate(void*, size_t size, size_t align, bool) { 
    void* p = _aligned_malloc(size ? size : 1, align > 16 ? align : 16);
    memset(p, 0, size);
    return p;
}
inline void Free(void*, void*, bool) {}
inline void Nothing() {}
inline void* Self(void* self) { return self; }
inline uint64_t Zero() { return 0; }

inline LONG CALLBACK OnCrash(EXCEPTION_POINTERS* e) {
    const auto code = e->ExceptionRecord->ExceptionCode;
    if (code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_ILLEGAL_INSTRUCTION && code != EXCEPTION_INT_DIVIDE_BY_ZERO) return EXCEPTION_CONTINUE_SEARCH;
    printf("CRASH %08lX at %llX, address %llX\n", code, static_cast<uint8_t*>(e->ExceptionRecord->ExceptionAddress) - g_base,
        static_cast<unsigned long long>(e->ExceptionRecord->ExceptionInformation[1]));
    auto* sp = reinterpret_cast<uint8_t**>(e->ContextRecord->Rsp);
    for (int i = 0, n = 0; i < 400 && n < 14; ++i)
        if (sp[i] > g_base + 0x1000 && sp[i] < g_base + 0x17C7000) printf("  stack %llX\n", static_cast<long long>(sp[i] - g_base)), ++n;
    fflush(stdout);
    ExitProcess(3);
}

inline void ResolveImports() {
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(g_base + reinterpret_cast<IMAGE_DOS_HEADER*>(g_base)->e_lfanew);
    auto* imp = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(g_base + nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
    for (; imp->Name; ++imp) {
        const HMODULE m = LoadLibraryExA(reinterpret_cast<char*>(g_base + imp->Name), nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        auto* names = reinterpret_cast<IMAGE_THUNK_DATA64*>(g_base + (imp->OriginalFirstThunk ? imp->OriginalFirstThunk : imp->FirstThunk));
        auto* addrs = reinterpret_cast<IMAGE_THUNK_DATA64*>(g_base + imp->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++addrs) {
            const char* fn = IMAGE_SNAP_BY_ORDINAL64(names->u1.Ordinal) ? reinterpret_cast<const char*>(IMAGE_ORDINAL64(names->u1.Ordinal))
                : reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(g_base + names->u1.AddressOfData)->Name;
            void* p = m ? reinterpret_cast<void*>(GetProcAddress(m, fn)) : nullptr;
            addrs->u1.Function = reinterpret_cast<ULONGLONG>(p ? p : reinterpret_cast<void*>(&Zero));
        }
    }
}

// ---- the menu player
inline uint8_t g_manager[0x100];
inline void* g_loader;

inline void Start() {
    AddVectoredExceptionHandler(1, OnCrash);
    ResolveImports();
    Stub(0xCDE810, &Nothing);
    Stub(0xCDE250, &Allocate);
    Stub(0xCDE6A0, &Free);
    At<uint32_t>(g_base, 0x369AC98) = 2;
    Stub(0x11740D0, &OpenFile);
    Stub(0x1174150, &OpenFile);
    Stub(0xF011E0, &Self);       // opens the font settings and the translation file
    At<void*>(g_base, 0x1A9AAE0 + 0x08) = reinterpret_cast<void*>(&Yes);
    At<void*>(g_base, 0x1A9AAE0 + 0x18) = reinterpret_cast<void*>(&FontSettings);
    Stub(0x117E640, &Nothing);   // reads the translation
    Real<void*(void*)>(0x116F630)(g_manager);
    g_loader = At<void*>(g_manager, 8);
}

template <class R, class... A> R Call(void* object, size_t slot, A... args) {  // one of the object's own functions
    return reinterpret_cast<R(*)(void*, A...)>(At<void*>(At<void*>(object, 0), slot))(object, args...);
}

inline void* Load(const char* name) {
    void* def = Real<void*(void*, const char*, uint32_t, void*)>(0xDF2C10)(g_loader, name, 0x82, nullptr);
    if (!def) return nullptr;
    struct { uint64_t flags, align; uint8_t sizes[32]; uint64_t zero[2]; float one; int32_t none[3]; } memory{ 0, 0x10, {}, {}, 1.0f, { -1, -1, 0 } };
    memcpy(memory.sizes, g_base + 0x1A3FB10, 16);
    memcpy(memory.sizes + 16, g_base + 0x1A3F420, 16);
    void* movie = Call<void*>(def, 0xC0, static_cast<void*>(&memory), true);
    return movie;
}

// ---- what a menu tells the game ("TopicClicked", "ItemSelect"...)
inline std::vector<std::string> g_told;
inline std::function<std::string()> g_note;  // added to each entry
struct Listener {
    virtual void* Destroy(unsigned) { return this; }
    virtual void Callback(void*, const char* name, const MenuValue* args, uint32_t count) {
        std::string line = name;
        for (uint32_t i = 0; i < count; ++i) {
            char text[64] = " ?";
            if ((args[i].type & kTypeMask) == kNumber) sprintf_s(text, " %g", args[i].number);
            line += text;
        }
        if (g_note) line += g_note();
        g_told.push_back(line);
    }
    int refs = 1000, unused = 0;
    uint32_t type = 9;
};

inline MenuValue Num(double n) { MenuValue v{}; v.type = kNumber; v.number = n; return v; }
inline MenuValue Bool(bool b) { MenuValue v{}; v.type = kBoolean; v.boolean = b; return v; }
inline MenuValue Text(const char* s) { MenuValue v{}; v.type = 4; v.object = const_cast<char*>(s); return v; }

class Menu {  // a loaded menu file, with input sent the way the game sends it
public:
    void* movie;
    uint8_t object[0x48] = {};  // stands in for the game's menu object, which only has to know its movie
    explicit Menu(const char* file) : movie(Load(file)) {
        if (!movie) { printf("could not load %s\n", file); ExitProcess(3); }
        static Listener listener;
        Call<void>(static_cast<uint8_t*>(movie) + 0x10, 0x10, 9u, static_cast<void*>(&listener));
        struct { int w, h, left, top, width, height, zero[4]; float scale, aspect; int more[6]; } view{ 1920, 1080, 0, 0, 1920, 1080, {}, 1, 1, {} };
        Call<void>(movie, 0xC8, static_cast<void*>(&view));
        Call<float>(movie, 0x128, 0.0f, 2u);
        At<void*>(object, 0x10) = movie;
    }
    MenuValue Get(const std::string& path) const { MenuValue v{}; Call<bool>(movie, 0x88, &v, path.c_str()); return v; }
    double Number(const std::string& path) const {
        const MenuValue v = Get(path);
        return (v.type & kTypeMask) == kNumber ? v.number : (v.type & kTypeMask) == kBoolean ? v.boolean : -999;
    }
    void Set(const std::string& path, MenuValue v) const { Call<bool>(movie, 0x80, path.c_str(), &v, 0u); }
    MenuValue Run(const std::string& path, std::vector<MenuValue> args = {}) const {
        MenuValue r{};
        if (!Call<bool>(movie, 0xB8, path.c_str(), &r, static_cast<const MenuValue*>(args.data()), static_cast<uint32_t>(args.size())))
            printf("could not run %s\n", path.c_str());
        return r;
    }
    void Frames(int n) const { while (n--) Call<float>(movie, 0x128, 1 / 30.0f, 0u); }
    void Mouse(uint32_t type, float x, float y, float wheel = 0) {  // 1 move, 2 press, 3 release, 4 wheel
        struct { uint32_t type; float x, y, wheel; uint32_t button, mouse; } event{ type, x, y, wheel, 0, 0 };
        struct { uint64_t a, b; void* event; } data{ 0, 0, &event };
        struct { uint64_t a; uint32_t type, c; void* data; } message{ 0, 6, 0, &data };
        Real<uint32_t(void*, void*)>(0x116EDE0)(object, &message);
    }
    void Move(float x, float y) { Mouse(1, x, y); Frames(2); }
    void Click(float x, float y) { Mouse(2, x, y); Frames(1); Mouse(3, x, y); Frames(1); }
    double RowUnderCursor() const {
        MenuValue clip = Run("_global.Mouse.getTopMostEntity");
        for (int i = 0; i < 8 && (clip.type & kTypeMask) == kDisplayObject; ++i) {
            MenuValue row{}, parent{};
            Real<bool(void*, void*, const char*, MenuValue*, bool)>(0xCF5A40)(clip.iface, clip.object, "itemIndex", &row, true);
            if ((row.type & kTypeMask) == kNumber) return row.number;
            Real<bool(void*, void*, const char*, MenuValue*, bool)>(0xCF5A40)(clip.iface, clip.object, "_parent", &parent, true);
            clip = parent;
        }
        return -1;
    }
};

}  // namespace menuplayer
