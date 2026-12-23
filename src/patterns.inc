// Code the mod relies on, taken from game version 1.7.104.0. ?? matches any byte (addresses).
#pragma once
static const char kPatternSetText[] =  // changing a text such as the one under the crosshair
    "40 57 41 54 41 55 41 56 41 57 48 83 EC 30 48 C7 44 24 20 FE FF FF FF "
    "48 89 5C 24 60 48 89 6C 24 68 48 89 74 24 70 48 8B FA 48 8B F1 45 33 ED 48 85 D2 74 17 48 C7 C3 FF FF FF FF 0F 1F 44 00 00 "
    "48 FF C3 44 38 2C 1A 75 F7 EB 03 41 8B DD 44 8B F3 45 85 C0 45 0F 45 F0 41 FF C6 4C 8B 39";
static const char kPatternPersonText[] =  // the text under the crosshair for a person or animal
    "48 8B C4 56 57 41 54 41 56 41 57 48 83 EC 50 48 C7 40 D0 FE FF FF FF 48 89 58 08 48 89 68 18 4D 8B F8 48 8B EA "
    "45 32 F6 48 85 D2 0F 84 ?? ?? ?? ?? 33 F6 80 7A 1A 3E";
static const char kPatternUpdateCrosshair[] =  // where the game reacts to player::kUpdateCrosshair
    "48 8B CE E8 ?? ?? ?? ?? F6 86 EC 0B 00 00 02 74 0F 48 8B CE E8 ?? ?? ?? ?? 80 A6 EC 0B 00 00 FD";
static const char kPatternStoreOne[] =
    "48 89 5C 24 10 48 89 74 24 18 57 48 83 EC 60 48 8B 79 18 48 8B F1 48 85 FF 74 14 48 8B 4F 48 E8 "
    "?? ?? ?? ?? 48 85 C0 74 06 48 8B 58 08 EB 02 33 DB 48 85 DB 0F 84 FE 00 00 00 48 8B 46 28 48 8D "
    "15 ?? ?? ?? ?? 48 89 6C 24 70 48 8D 4C 24 20 0F 29 74 24 50 0F 29 7C 24 40 F2 0F 10 70 10 0F B6 "
    "68 28 E8 ?? ?? ?? ?? F2 48 0F 2C F6 40 84 ED 74 0E F3 0F 10 7C 24 20 F3 0F 10 74 24 24 EB 0C F3 "
    "0F 10 7C 24 28 F3 0F 10 74 24 2C 48 8B 0B E8 ?? ?? ?? ?? 0F 57 C9 F3 0F 5F C1 0F 2F C1 76 26 0F "
    "57 C9 8B C6 F3 48 0F 2A C8 F3 0F 59 C8 F3 0F 58 CF 0F 2F CE 76 0F F3 0F 5C F7 F3 0F 5E F0 F3 48 "
    "0F 2C C6 EB 02 8B C6 44 0F B6 CD 44 8B C0 48 8B D3 48 8B CF E8 ?? ?? ?? ?? 0F 28 7C 24 40 0F 28 "
    "74 24 50 48 8B 6C 24 70 84 C0 74 22 48 8B 15 ?? ?? ?? ?? 48 8B 4F 48 48 8B 5C 24 78 48 8B B4 24 "
    "80 00 00 00 48 83 C4 60 5F E9 ?? ?? ?? ?? 83 3D ?? ?? ?? ?? 02 75 21 48 8B 15 ?? ?? ?? ?? 45 33 "
    "C9 48 8B 0D ?? ?? ?? ?? 48 81 C2 30 01 00 00 45 8D 41 03 E8 ?? ?? ?? ?? 48 8B 5C 24 78 48 8B B4 "
    "24 80 00 00 00 48 83 C4 60 5F C3";
static const char kPatternTakeAll[] =
    "40 53 41 55 41 57 48 83 EC 40 C6 05 ?? ?? ?? ?? 01 44 0F B6 FA 48 8B 59 48 4C 8B E9 80 7B 50 00 "
    "0F 85 D9 00 00 00 8B 43 48 85 C0 0F 84 CE 00 00 00 48 8B 5B 38 48 89 6C 24 60 48 8D 2C C3 48 3B "
    "DD 0F 84 B3 00 00 00 48 89 74 24 68 48 89 7C 24 70 0F 29 7C 24 20 0F 57 FF 4C 89 74 24 78 0F 29 "
    "74 24 30 48 8B 33 48 8B 7E 08 48 85 FF 74 69 48 8B 0F E8 ?? ?? ?? ?? 0F 28 F0 48 8B CF F3 0F 5F "
    "F7 E8 ?? ?? ?? ?? 48 8B CE 44 8B F0 E8 ?? ?? ?? ?? 8B C8 E8 ?? ?? ?? ?? 84 C0 74 3C 45 84 FF 74 "
    "1A 0F 2F F7 76 15 0F 57 C0 F3 49 0F 2A C6 F3 0F 5E C6 0F 2F 05 ?? ?? ?? ?? 72 1D 48 8B CF E8 ?? "
    "?? ?? ?? 44 8B C0 41 B1 01 48 8B D7 49 8B CD E8 ?? ?? ?? ?? 84 C0 74 09 48 83 C3 08 48 3B DD 75 "
    "82 0F 28 74 24 30 4C 8B 74 24 78 48 8B 7C 24 70 48 8B 74 24 68 0F 28 7C 24 20 48 8B 6C 24 60 48 "
    "8B 15 ?? ?? ?? ?? 45 33 C9 48 8B 0D ?? ?? ?? ?? 48 81 C2 30 01 00 00 C6 05 ?? ?? ?? ?? 00 45 8D "
    "41 03 48 83 C4 40 41 5F 41 5D 5B E9 ?? ?? ?? ??";
static const char kPatternGetSelected[] =
    "40 53 48 83 EC 50 48 C7 44 24 30 FE FF FF FF 48 8B D9 80 79 50 00 0F 85 B9 00 00 00 33 C0 48 89 "
    "44 24 38 89 44 24 40 8B 41 10 24 8F 3C 08 0F 94 C0 88 44 24 20 4C 8D 4C 24 38 4C 8D 05 ?? ?? ?? "
    "?? 48 8B 51 18 48 8B 49 08 E8 ?? ?? ?? ?? 44 8B 44 24 40 41 8B C0 25 8F 00 00 00 3C 03 75 57 0F "
    "57 C0 F2 0F 10 4C 24 48 66 0F 2F C8 72 48 8B 43 48 0F 57 C0 F2 48 0F 2A C0 66 0F 2F C8 73 37 48 "
    "8B 53 38 F2 48 0F 2C C9 8B C9 48 8B 1C CA 41 C1 E8 06 41 F6 C0 01 74 15 4C 8B 44 24 48 48 8D 54 "
    "24 38 48 8B 4C 24 38 E8 ?? ?? ?? ?? 90 48 8B C3 48 83 C4 50 5B C3 41 C1 E8 06 41 F6 C0 01 74 15 "
    "4C 8B 44 24 48 48 8D 54 24 38 48 8B 4C 24 38 E8 ?? ?? ?? ?? 90 33 C0 48 83 C4 50 5B C3";
static const char kPatternGetFilterFlag[] =
    "40 53 48 83 EC 50 48 C7 44 24 30 FE FF FF FF 33 DB 48 89 5C 24 38 89 5C 24 40 8B 41 20 24 8F 3C "
    "08 0F 94 C0 88 44 24 20 4C 8D 4C 24 38 4C 8D 05 ?? ?? ?? ?? 48 8B 51 28 48 8B 49 18 E8 ?? ?? ?? "
    "?? 8B 4C 24 40 8B C1 25 8F 00 00 00 3C 03 75 06 F2 0F 2C 5C 24 48 C1 E9 06 F6 C1 01 74 15 4C 8B "
    "44 24 48 48 8D 54 24 38 48 8B 4C 24 38 E8 ?? ?? ?? ?? 90 8B C3 48 83 C4 50 5B C3";
static const char kPatternUpdateList[] =
    "40 57 48 83 EC 30 48 C7 44 24 20 FE FF FF FF 48 89 5C 24 48 4C 8B CA 44 8B 05 ?? ?? ?? ?? 65 48 "
    "8B 04 25 58 00 00 00 BA 68 07 00 00 4A 8B 3C C0 48 03 FA 8B 1F 89 5C 24 40 C7 07 46 00 00 00 C6 "
    "41 50 01 33 D2 49 8B C9 E8 ?? ?? ?? ?? 90 89 1F 48 8B 5C 24 48 48 83 C4 30 5F C3";
static const char kPatternMenuInput[] =
    "48 83 EC 28 44 8B 42 08 41 83 F8 06 75 26 48 8B 49 10 48 85 C9 74 1D 48 8B 52 10 48 85 D2 74 14 "
    "48 8B 01 48 8B 52 10 FF 90 68 01 00 00 33 C0 48 83 C4 28 C3 B8 02 00 00 00 48 83 C4 28 C3";
static const char kPatternKeyEvent[] =
    "8B 41 04 4C 8B D9 83 F8 20 73 61 4C 8D 14 80 42 89 54 91 10 8B 41 04 48 FF C0 48 8D 04 80 44 89 "
    "04 81 8B 41 04 48 8D 0C 80 45 88 4C";
static const char kPatternQuestCheck[] =
    "49 8B CC E8 ?? ?? ?? ?? 84 C0 74 2A 48 8B D3 49 8B CC E8 ?? ?? ?? ?? 84 C0 75 1B 41 B0";
