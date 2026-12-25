// What the PARTS LIBRARY and the PARTS SHOP pages share (docs/specs/frontend.md §17 and §24): the category header, the
// sheets' and lists' items, the questions a part has, and small helpers for composed texts.
#pragma once

#include "base/bytes.hpp"
#include "game/car_view.hpp"

#include <optional>
#include <vector>

namespace txrd2r::parts_screens {

// §17.3 the header 19,468: text 26 the category's name (strings 3409 +), sprite 27 the title (0 EQUIPMENT, 1 REMOVE PARTS,
// 2 PARTS SHOP), group 29 the eight icons, 30 the cursor frames over them.
inline constexpr u32 kHeader = 19468, kCategoryName = 3409;
inline constexpr i32 kHeaderName = 26, kHeaderTitle = 27, kHeaderIcons = 29, kHeaderFrames = 30;
inline constexpr int kCategories = 8;
struct Sheet {
    u32 entry;
    i32 bars_first, bars_last; // the label bars' sprites (palette 1, blue, outside row choosing) [I: by look]
    i32 help;                  // the "R1 … HELP" sprite, hidden while browsing [C by eye], or −1
    i32 first_text;  // the section's texts go to text boxes first_text, first_text + 1, …
    int shown_texts; // how many of them the sheet shows (dress up: six rows at a time)
    i32 badge;       // the CRITICAL / MODERATE sprite, or −1
    i32 hidden_row;  // a row group to hide (turbo: the fifth row, BOLT ON TURBO), or −1
};
// the badge's picture slots on these sheets: 8 CRITICAL!!, 9 MODERATE! [C: 19,469's pictures 7 and 8]
inline constexpr float kCriticalSlot = 8, kModerateSlot = 9;
inline constexpr i32 kPaletteProperty = 23, kOpacityProperty = 15;
inline constexpr float kDimmed = 0.3f; // a row's name when nothing can be chosen there [C: 0x29B450's mask]
// §17.3 DRESS UP shows five rows of more: the arrows up 0 and down 1 in group 71 (hidden while browsing), the sixth
// row's texts (group 19) and bar (70) only for the slide
inline constexpr int kDressUp = 7, kDressRows = 5;
inline constexpr i32 kDressUpArrow = 0, kDressDownArrow = 1, kDressArrows = 71, kDressSixth[2] = {19, 70};
// what row r of a list is made of: items first + r (the maker list's texts: two a row)
struct ListScreen {
    i32 equip, bars, cursor, arrows, texts;
    int rows; // on the screen, with the one for the slide
};
inline constexpr ListScreen kPartItems{2, 52, 61, 58, 8, 6}, // 19,495
    kStepItems{0, 32, 41, -1, 36, 4},                        // 19,494, the GT WING's steps
    kWheelRowItems{-1, 21, 27, -1, 24, 3};                   // 19,493, a wheel's axle and size
inline constexpr u32 kPartPicture = 19482;
inline constexpr i32 kTileArrows = 34;
inline constexpr i32 kPickUp = 0, kPickDown = 1, kTitlePill = 3;
inline constexpr int kPickRows = 5;
// 19,491: tile r is sprite 13 + r on a frame 22 + r, the cursor's glows are group 32, the name text 31, the Equip tag 8 with 9 (front) and 10 (rear) for the
// wheel under the cursor, arrows 11 / 12; a tile's picture is the wheel's number less one, NORMAL's 169
inline constexpr i32 kTile = 13, kTileBack = 22, kTileCursor = 32, kTileName = 31, kTileEquip = 8, kTileFront = 9, kTileRear = 10,
              kTileLeft = 11, kTileRight = 12;
inline constexpr int kTilesShown = 8, kTileItems = 9;
inline constexpr float kNormalTile = 169;
inline constexpr int kBrakeCategory = 21, kRallyKit = 29, kBonnet = 30, kTrunklid = 31, kMudflap = 32, kCanard = 33, kEyeLine = 34,
              kGtWing = 36, kLight = 37;
inline constexpr bool is_muffler(int category) { return category == 10 || category == 11; }
// What is asked after the part, one list a step: how many rows, their text (string `text` + space +
// number, or string `text` + row), the help and the record byte.
struct Step {
    int category, rows;
    u32 text;
    bool numbered;
    u32 help, offset;
};
// The CANARD's list is its style, record +0x36: TYPE 1-3 [C: three captures]. GT WING: INSTALL POINT, STAY TYPE and END
// PLATE [C: 0x2A3FB0, 0x298350]; LIGHT: the colour, YELLOW, BLUE, WHITE [C: the same].
inline constexpr u32 kTypeFormat = 3593, kDesignHelp = 3581, kDesignLow = 0x1C, kDesignHigh = 0x1D, kNumber = 806,
                     kStyleHelp = 3588;
// §17.6 a muffler's design: nine TYPEs (string 3593 "TYPE {n}"), index = record +0x1C + 3 × record +0x1D; help 3581
inline constexpr int kMufflerDesigns = 9;
inline constexpr Step kMufflerStep{10, kMufflerDesigns, kTypeFormat, true, kDesignHelp, kDesignLow};
inline constexpr Step kSteps[] = {{kBrakeCategory, 4, 2485, false, 3582, 0x26}, // the caliper's colour, BLACK to WATER BLUE
                           {kCanard, 3, kTypeFormat, true, kStyleHelp, 0x36},   {kGtWing, 2, 3592, true, 3583, 0x3A},
                           {kGtWing, 4, 3590, true, 3584, 0x3B},                {kGtWing, 3, 3591, true, 3585, 0x3C},
                           {kLight, 3, 2489, false, 3589, 0x3E}};
// `discs`: the car has a disc on an axle; drums have no caliper to colour
inline std::vector<Step> steps_for(int category, bool discs)
{
    if (is_muffler(category)) return {kMufflerStep};
    if (category == kBrakeCategory && !discs) return {};
    std::vector<Step> out;
    for (const Step& s : kSteps)
        if (s.category == category) out.push_back(s);
    return out;
}
// label / value palettes [I by eye: navy names on the blue bars, black values]
inline constexpr u32 kLabelPalette = 4, kValuePalette = 0;

inline std::vector<u16> operator+(std::vector<u16> a, const std::vector<u16>& b)
{
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

// §17.8: the car's view for a list of this category; nothing where ours shows no car
inline std::optional<CarView::View> car_picture(int category)
{
    switch (category) {
    case kBrakeCategory: return CarView::View::Brake;
    case kRallyKit: return CarView::View::RallyKit;
    case kBonnet: return CarView::View::Bonnet;
    case kTrunklid: return CarView::View::Trunklid;
    case kMudflap: return CarView::View::Mudflap;
    case kCanard: return CarView::View::Canard;
    case kEyeLine: return CarView::View::EyeLine;
    case kGtWing: return CarView::View::GtWing;
    case kLight: return CarView::View::Light;
    default: return std::nullopt;
    }
}

// §24.4: the picture beside a list or the makers, by part category; an engine part for a rotary has its own three
inline int part_picture(int category, int layout)
{
    const int rotary = layout == 3 ? 3 : 0;
    switch (category) {
    case 1: case 2: case 3: return 2 + category + rotary;
    case 5: return 17;
    case 6: return 9;
    case 7: return 16;
    case 12: return 2;
    case 13: return 12;
    case 14: return 15;
    case 15: return 1;
    case 17: case 18: case 19: return 10;
    case 20: return 13;
    case 22: return 11;
    case 23: return 18;
    case 25: case 26: case 27: case 28: return 14;
    default: return 0;
    }
}

} // namespace txrd2r::parts_screens
