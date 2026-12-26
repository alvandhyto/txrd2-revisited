// What the pages about cars share: STATE CAR's SPEC and EQUIPMENT sheets (docs/specs/frontend.md §15.7, §15.9, §22.5),
// the "No. n/ N" selector with its dots (§12.1) and the car's logo.
#pragma once

#include "base/bytes.hpp"
#include "formats/text.hpp"

#include <vector>

namespace txrd2r {

class CarDatabase;
struct CarSpec;
class PaintTable;
class Renderer2D;
class ScreenView;
class TextRenderer;
class Vfs;

inline constexpr u32 kSpecSheetEntry = 19536, kEquipmentEntry = 19538, kCarSelectorEntry = 19590;

// Whose car the SPEC sheet is about. The two rows on when it was bought and how far it went are for a garage car only,
// and PLAYER'S CAR (0x2BE380) words them unlike a dealer looking at a trade-in (0x28C430).
enum class SpecSheetFor { Owner, TradeIn, DealersCar };
void fill_spec_sheet(ScreenView& v, const TextBank& bank, const CarDatabase& db, const std::vector<u8>& record, SpecSheetFor who,
                     bool metric = false);
// `page` 0-3; `paints` names the wheels.
void fill_equipment_sheet(ScreenView& v, const TextBank& bank, const CarDatabase& db, const PaintTable* paints,
                          const std::vector<u8>& record, int page);
// STATE CAR as the dealers show it: both sheets and the tabs SPEC and EQUIPMENT. `page` -1: SPEC is in front, else EQUIPMENT's.
void fill_state_car(ScreenView& spec, ScreenView& equipment, ScreenView& tabs, const TextBank& bank, const CarDatabase& db,
                    const PaintTable* paints, const std::vector<u8>& record, SpecSheetFor who, int page, bool metric = false);

// How far a car went, as it is shown: miles, or km.
long shown_mileage(float km, bool metric);

// A car's maker, name and model code, the three words the dealers' messages leave open.
std::vector<TextArg> car_name_args(const TextBank& bank, const CarDatabase& db, const std::vector<u8>& record);

// Fills screen 19,590 for car `cursor` of `count`. `first`: the car on the first dot, kept by the page.
inline constexpr int kCarSelectorDots = 20;
void fill_car_selector(ScreenView& v, int cursor, int count, int& first);

// Screen 19,591: a swatch for each dealer colour of the car, its halves the colour's two paints. (0x21E340)
inline constexpr u32 kColourSelectorEntry = 19591;
void fill_colour_swatches(ScreenView& v, const CarSpec* car);

// Screen 19,724's pictures, one per car id (§12.1).
class CarLogo {
public:
    void load(const Vfs& vfs);
    void draw(Renderer2D& r, int car) const;

private:
    long long offset_ = -1;
};

} // namespace txrd2r
