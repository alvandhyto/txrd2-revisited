// The car's licence plate picture (docs/formats/car_model.md §10 "Number plate"): a 128×64 4-bit background with
// the record's six characters copied in from a 240×160 font sheet, both archive pictures.
#pragma once

#include "base/bytes.hpp"
#include "formats/tim2.hpp"

#include <optional>
#include <string>

namespace txrd2r {

class Vfs;

inline constexpr int kPlateTypeCount = 18; // record +0xBC: 0 = the car's own plate, 1-17 the NUMBER PLATE designs
inline constexpr int kPlateChars = 6;      // record +0xBD … +0xC2: cells of the font sheet (10 = blank)

// One row of the table at 0x3988B0 (32 bytes per plate type) [C].
struct PlateStyle {
    int background; // archive entry of the 128×64 4-bit background
    int font;       // archive entry of the 240×160 4-bit font sheet (12 × 5 cells)
    int palette;    // which 16 colours of the sheet's palette data the characters take
    int threshold;  // sheet pixels with a colour slot ≥ this are copied
    int x, y;       // where the first cell goes on the plate
    int cell_w, cell_h;
};

// nullptr for type 0 or out of range.
const PlateStyle* plate_style(int type);

// [C: 0x362BE0] the model description's plate type: types 5 and 6 (the backlit designs) become 3 and 4 when the
// build is asked for an unlit plate (its third argument 0).
int plate_draw_type(int type, bool lit);

// [C: 0x17CBA0] builds the plate: the background's pixels, each character's 20×32 cell copied over them where the
// sheet's slot is ≥ the threshold (slot kept as is), and palette slots threshold…15 taken from the sheet's palette.
std::optional<Tim2Picture> compose_number_plate(const Vfs& vfs, int type, const u8 chars[kPlateChars], bool lit,
                                                std::string* error);

} // namespace txrd2r
