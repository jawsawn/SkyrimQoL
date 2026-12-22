// A made-up set of loaded data files and records, looked up by the game's own code (see image.h).
#pragma once
#include "image.h"
#include <map>
#include <string>

struct Entry_ { uint32_t id; void* record; Entry_* next; };
constexpr uint32_t kSlots = 4096;
static Entry_ g_entries[kSlots], g_end;
static uint8_t g_index[0x40], g_data[0x1000];
struct FileNode { void* file; FileNode* next; };
static std::map<std::string, uint8_t*> g_files;
static std::map<std::string, void*> g_named;  // "file:id" to record

static void Nothing() {}
static void Insert(uint32_t id, void* record) {
    uint32_t hash;
    Real<void(uint32_t*, uint32_t)>(0xCE2570)(&hash, id);
    Entry_* at = &g_entries[hash & (kSlots - 1)];
    if (!at->next) { *at = { id, record, &g_end }; return; }
    Entry_* free = g_entries;
    while (free->next) ++free;
    *free = { id, record, at->next };
    at->next = free;
}

static uint8_t* File(const std::string& name, bool loaded = true) {
    uint8_t*& file = g_files[name];
    if (file) return file;
    static int full = 0, light = 0;
    file = static_cast<uint8_t*>(calloc(1, 0x500));
    strcpy_s(reinterpret_cast<char*>(file) + 0x58, 260, name.c_str());
    const bool isLight = name.size() > 4 && name.substr(name.size() - 4) == ".esl";
    At<uint32_t>(file, 0x438) = isLight ? 0x200 : 0;
    At<uint8_t>(file, 0x478) = !loaded ? 0xFF : static_cast<uint8_t>(isLight ? 0xFE : full++);
    At<uint16_t>(file, 0x47A) = static_cast<uint16_t>(isLight ? light++ : 0);
    static FileNode first, *last = nullptr;
    FileNode* node = last ? new FileNode : &first;
    *node = { file, nullptr };
    if (last) last->next = node; else reinterpret_cast<FileNode&>(g_data[0xD60]) = *node, node = reinterpret_cast<FileNode*>(&g_data[0xD60]);
    last = node;
    return file;
}

// Puts a record into the game's index, under the ID it has with the current load order.
static void Add(const std::string& fileName, uint32_t id, void* record) {
    uint8_t* file = File(fileName);
    const uint32_t place = At<uint8_t>(file, 0x478);
    Insert(place == 0xFE ? 0xFE000000 | At<uint16_t>(file, 0x47A) << 12 | id : place << 24 | id, record);
    g_named[fileName + ":" + std::to_string(id)] = record;
}
[[maybe_unused]] static void* Named(const std::string& fileName, uint32_t id) { return g_named[fileName + ":" + std::to_string(id)]; }

static void StartData() {
    Stub(0xCE3250, &Nothing);  // lock and unlock
    Stub(0xCE3510, &Nothing);
    At<void*>(g_base, 0x17C91E8) = reinterpret_cast<void*>(&_stricmp);
    At<void*>(g_base, 0x17C9120) = reinterpret_cast<void*>(&strncmp);
    At<uint32_t>(g_index, 0xC) = kSlots;
    At<void*>(g_index, 0x18) = &g_end;
    At<void*>(g_index, 0x28) = g_entries;
    At<void*>(g_base, 0x21A3808) = g_index;
}
