// Looking up and down with the mouse is as fast at every frame rate.
//
// In third person, on a horse and on a dragon the game multiplies both mouse directions by the length of the frame. For
// left and right it divides by that length first, so the frame rate does not matter; for up and down it does not. At 120
// FPS you look up and down only about a third as fast as left and right. A fixed number is used for up and down instead,
// the one that makes both directions equally fast with the game's default settings.
#pragma once
#include "find.h"

namespace mouselook {

constexpr Logger Log{ "MouseLookFix" };

constexpr float kFrame = 0.02f / 0.85f;  // the game's scale for left and right, divided by the one for up and down
constexpr int kPlaces = 3;               // third person, horse, dragon

// Finds the address part of the three instructions that multiply up and down by the length of the frame.
bool FindGame(uint8_t* base, uint8_t* (&places)[kPlaces]) {
    const Pattern look("F3 0F 10 15 ?? ?? ?? ?? 0F 28 DA 0F 28 C1 0F C6 C0 55 F3 0F 59 D8 F3 0F 59 1D ?? ?? ?? ?? "
        "F3 0F 59 D1 F3 0F 59 15 ?? ?? ?? ?? F3 0F 58 93 D4 00 00 00");
    int found = 0;
    ForEachSection(base, IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_CNT_CODE, [&](uint8_t* p, size_t size) {
        for (uint8_t* end = p + size - look.bytes.size(); size > look.bytes.size() && p <= end; ++p)
            if (*p == 0xF3 && look.Matches(p) && found++ < kPlaces) places[found - 1] = p + 26;
    });
    if (found != kPlaces) return false;
    for (uint8_t* place : places)  // both directions use the same number, and it is the same one everywhere
        if (Rip(place) != Rip(place + 12) || Rip(place) != Rip(places[0]) || !InsideImage(base, Rip(place))) return false;
    return true;
}

bool Install(uint8_t* const (&places)[kPlaces]) {
    uint8_t* const frame = AllocNear(places[0], sizeof(float));
    if (!frame) return false;
    At<float>(frame, 0) = kFrame;
    for (uint8_t* place : places) {
        const int32_t distance = static_cast<int32_t>(frame - (place + 4));
        if (!WriteCode(place, &distance, sizeof(distance))) return false;
    }
    return true;
}

void Start(uint8_t* base) {
    uint8_t* places[kPlaces];
    if (FindGame(base, places) && Install(places)) Log("ACTIVE: the frame rate no longer changes how fast you look up and down");
    else Log("DISABLED: this game version is not recognised, or another mod changed the same code");
}

}  // namespace mouselook
