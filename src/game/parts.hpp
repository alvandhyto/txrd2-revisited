// Tuning parts: part ids, their names and values as the game writes them, and the parts fitted to a car record
// (docs/specs/parts.md).
#pragma once

#include "base/bytes.hpp"

#include <array>
#include <utility>
#include <vector>

namespace txrd2r {

class TextBank;
class PaintTable;
class SaveState;

// parts.md §1: ids 0-781.
constexpr int kPartCount = 0x30E;

// parts.md §1 (0x35E210): an id's category and its four indices. `category` is -1 for an id outside every leaf
// category.
struct PartCode {
    int category = -1;
    int a = 0, b = 0, c = 0, d = 0;
};
PartCode decode_part(int id);
// The reverse: -1 when the indices don't name a part of that category.
int encode_part(int category, int a, int b, int c, int d);

// How many values each of a category's four indices has.
struct PartSizes {
    int a = 0, b = 0, c = 0, d = 0;
};
PartSizes part_sizes(int category);

// frontend.md §15.9 (0x31AD20): a part's state string by category (NORMAL, LEVEL n, ----, COLORED, TYPE n …).
u32 part_state_string(int category, int x);

// parts.md §2: the name (0x319C50) and the value (0x3198A0) the game shows for a part. `paints` names the wheels
// (nullptr: a wheel reads NORMAL).
std::vector<u16> part_name(const TextBank& bank, int id);
std::vector<u16> part_value(const TextBank& bank, const PaintTable* paints, int id);
std::vector<u16> part_words(const TextBank& bank, const PaintTable* paints, int id); // both, or the name of a part without levels (0x319E00)
// EQUIPMENT's and PARTS's wheel text: 2347 NORMAL for 0, else the design's name and its number among the wheels of
// that design (0x31A1C0).
std::vector<u16> wheel_text(const TextBank& bank, const PaintTable* paints, int wheel);

// frontend.md §15.10 (0x35FE70 engine parts, 0x35FBC0 turbo parts): 2 CRITICAL, 1 MODERATE, 0 neither, from the
// engine layout and the six level / maker bytes after record +0x0A (engine) or +0x12 (turbo).
int parts_set_status(int layout, const std::array<int, 6>& bytes, bool turbo);
// The texts of one EQUIPMENT section for a car record, in the order the PARTS LIBRARY sheets lay them out (§17.3):
// 0 engine, 1 turbo, 2 power, 3 drivetrain, 4 body, 5 tyres, 6 wheels, 7 dress up. `turbo`: the car has one.
std::vector<std::vector<u16>> equipment_texts(const TextBank& bank, const PaintTable* paints,
                                              const std::vector<u8>& record, bool turbo, int section);

// frontend.md §17.5: PARTS LIBRARY's EQUIPMENT rows. A row of a section (as equipment_texts) takes parts of these
// categories; empty for a row that takes none. The tyres' and the wheels' rows are 0 front and rear, 1 front, 2 rear.
constexpr int kTireSection = 5, kWheelSection = 6, kDressUpSection = 7;
std::vector<int> slot_categories(int section, int row);
// What a row's list offers on this car: NORMAL, the owned parts of its categories (for engine parts and mufflers of the
// car's layout), and the fitted one. A part without a list (single_part) is left out once fitted. A tyre or wheel for front
// and rear needs two copies, those on the car counted.
std::vector<int> slot_candidates(const SaveState& save, const std::vector<u8>& record, int section, int row);
// ROM SETTINGS' part list (frontend.md §20.2): the owned parts of `category` (9: both muffler kinds), its NORMAL one, and
// what the car wears, engine parts and mufflers of the car's engine layout only.
std::vector<int> emulation_parts(const SaveState& save, const std::vector<u8>& record, int category);
// The row can be chosen: there is more than NORMAL in its list. The others' names are dimmed.
bool slot_enabled(const std::vector<int>& candidates);
// RALLY KIT, CANARD, EYE-LINE and WINKER TUNE are one part each: no list of parts.
constexpr bool single_part(int category) { return category == 29 || category == 33 || category == 34 || category == 38; }
// The wheel's size list (§17.9): its rows, NORMAL SIZE and up to two "+n INCH UP", none past 20 inches; and what row `size`
// makes of an axle whose stock rim has `rim_inch`.
int wheel_size_rows(float front_inch, float rear_inch, int row);
u8 wheel_size(float rim_inch, int size);
// parts.md §5 (0x31C160): the car can wear parts of this category. `mask`: car database +0x2F0.
bool car_takes_part(u32 mask, int category);
// The record bytes (offset, value) fitting part `id` into the row writes.
std::vector<std::pair<u32, u8>> fit_part_bytes(int section, int row, int id);

// frontend.md §17.7: the record bytes a row's part lives in (cleared when it is taken off).
std::vector<u32> slot_bytes(int section, int row);
// The part fitted in a row, or −1 (a NORMAL row). For front and rear: the front one, else the rear one.
int slot_part(const std::vector<u8>& record, int section, int row);

// parts.md §5: what fitting and taking off change in a record besides the parts' own bytes, and in the inventory.
// Writes `bytes` (fit_part_bytes with the answers to the part's questions) for part `id`: a turbo kit sets the inter cooler,
// the turbine and the air cleaner to NORMAL, and a lower level than before puts the settings that hang on it back.
void fit_part(std::vector<u8>& record, int section, int row, int id, const std::vector<std::pair<u32, u8>>& bytes);
// The row's part off, with its settings; a turbo kit takes the other three with it.
void take_off_part(std::vector<u8>& record, int section, int row);
void take_off_all(std::vector<u8>& record);
// FULL AERO and WINKER TUNE don't come back to the inventory when they are taken off.
constexpr bool lost_when_removed(int category) { return category == 35 || category == 38; }
// The inventory for a car that went from `before` to `after`: a part it no longer wears is one more (a wheel or tyre per
// axle), one it now wears one fewer.
void swap_inventory(SaveState& save, const std::vector<u8>& before, const std::vector<u8>& after);

// parts.md §4 [I]: the ids of the parts fitted to a 216-byte car record (level-0 "NORMAL" parts left out).
std::vector<int> fitted_parts(const std::vector<u8>& record);

} // namespace txrd2r
