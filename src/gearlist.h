// Weapons and armor that exist in several versions, where the game picks one by the player's level when it
// hands the item out. Level and record ID of each version, weakest first, from the game's own leveled lists.
#pragma once
#include <cstdint>

namespace forgeupgrade {

struct Version { int level; uint32_t id; };  // level 0: no such version
struct Gear { const char* file; Version versions[7]; };

inline constexpr Gear kGear[] = {
    { "Skyrim.esm", { { 2, 0x03B0BF }, { 4, 0x03B0C0 }, { 6, 0x03B0C1 } } },  // Lunar Iron Mace
    { "Skyrim.esm", { { 2, 0x03B0C2 }, { 4, 0x03B0C3 }, { 6, 0x03B0C4 } } },  // Lunar Iron Sword
    { "Skyrim.esm", { { 2, 0x03B0C5 }, { 4, 0x03B0C6 }, { 6, 0x03B0C7 } } },  // Lunar Iron War Axe
    { "Skyrim.esm", { { 4, 0x03B0B6 }, { 6, 0x03B0B9 }, { 8, 0x03B0BC } } },  // Lunar Steel Mace
    { "Skyrim.esm", { { 4, 0x03B0B8 }, { 6, 0x03B0BB }, { 8, 0x03B0BE } } },  // Lunar Steel War Axe
    { "Skyrim.esm", { { 4, 0x03B0B7 }, { 6, 0x03B0BA }, { 8, 0x03B0BD } } },  // Lunar Steel Sword
    { "Skyrim.esm", { { 1, 0x0F1B2C }, { 5, 0x0F1B2D }, { 10, 0x0F1B2E }, { 15, 0x0F1B2F }, { 20, 0x0F1B30 }, { 25, 0x0F1B31 } } },  // Mage's Circlet
    { "Skyrim.esm", { { 1, 0x0AB702 }, { 12, 0x0F5D1A }, { 19, 0x0F5D1B }, { 27, 0x0F5D1C }, { 36, 0x0F5D1D } } },  // Gauldur Blackblade
    { "Skyrim.esm", { { 1, 0x0A5DEF }, { 12, 0x0F5D1F }, { 19, 0x0F5D20 }, { 27, 0x0F5D21 }, { 36, 0x0F5D22 } } },  // Gauldur Blackbow
    { "Skyrim.esm", { { 1, 0x0D37CE }, { 6, 0x0F5D2A }, { 12, 0x0F5D2B }, { 19, 0x0F5D2C }, { 27, 0x0F5D2D } } },  // The Pale Blade
    { "Skyrim.esm", { { 1, 0x07A917 }, { 19, 0x0F6524 }, { 27, 0x0F6525 }, { 36, 0x0F6526 }, { 46, 0x0F6527 } } },  // Nightingale Blade
    { "Skyrim.esm", { { 1, 0x07E5C3 }, { 19, 0x0F6529 }, { 27, 0x0F652A }, { 36, 0x0F652B }, { 46, 0x0F652C } } },  // Nightingale Bow
    { "Skyrim.esm", { { 1, 0x0F8313 }, { 11, 0x0F8314 }, { 19, 0x0F8315 }, { 27, 0x0F8316 }, { 36, 0x0F8317 }, { 46, 0x0F8318 } } },  // Chillrend
    { "Skyrim.esm", { { 1, 0x0FCC0C }, { 19, 0x05DB85 }, { 32, 0x0FCC0D } } },  // Nightingale Boots
    { "Skyrim.esm", { { 1, 0x05DB87 }, { 19, 0x0FCC10 }, { 32, 0x0FCC11 } } },  // Nightingale Gloves
    { "Skyrim.esm", { { 1, 0x05DB88 }, { 19, 0x0FCC13 }, { 32, 0x0FCC12 } } },  // Nightingale Hood
    { "Skyrim.esm", { { 1, 0x05DB86 }, { 19, 0x0FCC0E }, { 32, 0x0FCC0F } } },  // Nightingale Armor
    { "Skyrim.esm", { { 1, 0x0F1AC1 }, { 19, 0x0F71CD }, { 27, 0x0F71CE }, { 36, 0x0F71CF }, { 46, 0x0F71D0 } } },  // Dragonbane
    { "Skyrim.esm", { { 1, 0x09E023 }, { 18, 0x10EB62 }, { 25, 0x10EB64 }, { 32, 0x10EB63 }, { 40, 0x10EB65 } } },  // Shield of Solitude
    { "Dragonborn.esm", { { 1, 0x0397F6 }, { 45, 0x039FB1 }, { 60, 0x039FB4 } } },  // Miraak's Sword
    { "Dragonborn.esm", { { 1, 0x039FA6 }, { 45, 0x039FAC }, { 60, 0x039FAD } } },  // Miraak's Staff
    { "Dragonborn.esm", { { 1, 0x039D1E }, { 45, 0x039D20 }, { 60, 0x039D22 } } },  // Miraak's Robes
    { "Dragonborn.esm", { { 1, 0x039D2B }, { 45, 0x039D2E }, { 60, 0x039D2F } } },  // Miraak (mask, light)
    { "Dragonborn.esm", { { 1, 0x039FA1 }, { 45, 0x039FA2 }, { 60, 0x039FA3 } } },  // Miraak (mask, heavy)
};

}  // namespace forgeupgrade
