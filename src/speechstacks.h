// Gives Speech experience for everything that is bought or sold, not only for one item of a stack.
//
// The game takes the value of a single item, without its enchantment, whatever number changes hands. Here it is the value
// that the menu shows for the item, times the number.
#pragma once
#include "find.h"

namespace speechstacks {

constexpr Logger Log{ "SpeechStacks" };

int(__fastcall* g_value)(void* entry) = nullptr;  // with the enchantment, as shown in the menu

struct Places {
    uint8_t* calls[2];  // where buying and selling ask for the value
};

float __fastcall HookValue(void* entry, int count) {
    return static_cast<float>(g_value(entry)) * static_cast<float>(std::max(count, 1));
}

// Null on success, otherwise what was not found.
const char* FindGame(uint8_t* base, Places& places) {
    // The number is in r14 at both places.
    uint8_t* count = FindCode(base, "48 8B 43 28 F2 4C 0F 2C 70 10 4C 89 B4 24 D0 00 00 00");
    uint8_t* buy = FindCode(base, "48 8B 1D ?? ?? ?? ?? 48 8B 33 49 8B CC E8 ?? ?? ?? ?? 0F 28 D0 C7 44 24 20 00 00 00 00 "
        "45 33 C9 41 8D 51 11 48 8B CB FF 96 B8 07 00 00 4C 8B CF 45 8B C6 49 8B D4");
    uint8_t* sell = FindCode(base, "48 8B 1D ?? ?? ?? ?? 48 8B 33 49 8B CC E8 ?? ?? ?? ?? 0F 28 D0 C7 44 24 20 00 00 00 00 "
        "45 33 C9 41 8D 51 11 48 8B CB FF 96 B8 07 00 00 4C 8B 35 ?? ?? ?? ?? 49 8B 1C 24");
    if (!count || !buy || !sell || buy < count || buy - count > 0x100 || sell < buy || sell - buy > 0x200) return "trading";
    const uint8_t* value = Rip(buy + 14);
    const Pattern oneItem("40 53 48 83 EC 30 0F 29 74 24 20 48 8B D9 E8 ?? ?? ?? ?? 48 8B 0B 0F 28 F0 E8");
    if (Rip(sell + 14) != value || !InsideImage(base, value) || !oneItem.Matches(value)) return "the value of one item";
    uint8_t* shown = FindCode(base, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 48 83 EC 40 48 8B 79 08 33 ED "
        "4C 8B 31 0F 29 7C 24 20 48 85 FF 74 05 48 8B 3F EB 03 48 8B FD 48 8B D7 0F 29 74 24 30 49 8B CE E8 ?? ?? ?? ?? 48 8B F0 "
        "48 85 FF 74 19 48 8B CF E8 ?? ?? ?? ?? F3 0F 10 35 ?? ?? ?? ?? 0F 28 F8 F3 0F 5F FE EB 0B");
    if (!shown) return "the value in the menu";
    g_value = reinterpret_cast<decltype(g_value)>(shown);
    places = { { buy + 13, sell + 13 } };
    return nullptr;
}

bool Install(const Places& places) {
    uint8_t* stub = AllocNear(places.calls[0], 32);
    if (!stub) return false;
    const uint8_t jump[] = { 0x44, 0x89, 0xF2, 0xFF, 0x25, 0, 0, 0, 0 };  // mov edx, r14d / jmp [rip+0], followed by the address
    float(__fastcall* const hook)(void*, int) = &HookValue;
    memcpy(stub, jump, sizeof(jump));
    memcpy(stub + sizeof(jump), &hook, 8);
    DWORD old;
    if (!VirtualProtect(stub, 32, PAGE_EXECUTE_READ, &old)) return false;
    FlushInstructionCache(GetCurrentProcess(), stub, 32);
    for (uint8_t* call : places.calls) {
        const auto distance = static_cast<int32_t>(stub - (call + 5));
        if (!WriteCode(call + 1, &distance, 4)) return false;
    }
    return true;
}

void Start(uint8_t* base) {
    Places places;
    const char* missing = FindGame(base, places);
    if (!missing && !Install(places)) missing = "could not be changed";
    if (missing) Log("DISABLED: not recognised in this game version, or changed by another mod: %s", missing);
    else Log("ACTIVE: trading gives Speech experience for every item of a stack, enchantments included");
}

}  // namespace speechstacks
