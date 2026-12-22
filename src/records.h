// Looking up one of the game's records by the name of its data file and its ID in that file.
#pragma once
#include "find.h"

namespace records {

inline uint8_t** g_records = nullptr;  // everything loaded from the game's data files
inline void*(__fastcall* g_findFile)(void* records, const char* name) = nullptr;
inline bool(__fastcall* g_isLoaded)(void* file) = nullptr;
inline void(__fastcall* g_toLoadedId)(void* file, uint32_t* id) = nullptr;  // depends on the load order
inline void*(__fastcall* g_findRecord)(uint32_t id) = nullptr;

// Null if that file is not in use, or has no such record.
inline void* Find(const char* fileName, uint32_t id) {
    void* file = g_findFile(*g_records, fileName);
    if (!file || !g_isLoaded(file)) return nullptr;
    g_toLoadedId(file, &id);
    return g_findRecord(id);
}

inline bool Install(uint8_t* base) {
    if (g_records) return true;
    // The game's "get a record from this file" script function: every step from a file name and ID to a record.
    uint8_t* get = FindCode(base, "48 8B 0D ?? ?? ?? ?? 48 8B 16 E8 ?? ?? ?? ?? 48 8B D8 48 85 C0 74 2A 48 8B C8 E8 ?? ?? ?? ?? "
        "84 C0 74 1E 48 8D 94 24 48 04 00 00 48 8B CB E8 ?? ?? ?? ?? 8B 8C 24 48 04 00 00 E8 ?? ?? ?? ?? EB 33");
    if (!get) return false;
    g_records = reinterpret_cast<uint8_t**>(Rip(get + 3));
    g_findFile = reinterpret_cast<decltype(g_findFile)>(Rip(get + 11));
    g_isLoaded = reinterpret_cast<decltype(g_isLoaded)>(Rip(get + 27));
    g_toLoadedId = reinterpret_cast<decltype(g_toLoadedId)>(Rip(get + 47));
    g_findRecord = reinterpret_cast<decltype(g_findRecord)>(Rip(get + 59));
    return true;
}

}  // namespace records
