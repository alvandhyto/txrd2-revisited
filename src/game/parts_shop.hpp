// The PARTS SHOP's rules (docs/specs/parts.md §7): what is on sale for a row, whether a part may be bought, and what
// buying, fitting and selling change in the save. The page is game/parts_shop_page.cpp.
#pragma once

#include "base/bytes.hpp"

#include <utility>
#include <vector>

namespace txrd2r {

class PaintTable;
class PartPrices;
class SaveState;

// The part that turns a car without a turbo into one, and what taking it off costs (thousands of CP).
constexpr int kBoltOnTurbo = 361;
constexpr u32 kTakeTurboOffPrice = 150;
constexpr u32 kBoltOnTurboByte = 0x11; // the record's: 1 while it is fitted

// Can the current car's parts be bought and sold at all: only an ordinary car's (record +0xC4 = 0).
bool shop_takes_car(const std::vector<u8>& record);

// The parts on sale for a row of a section (parts.hpp), in id order: engine parts and mufflers of the car's layout only.
// `maker`: 0-4 for the rows that are bought by maker, -1 for all.
std::vector<int> parts_for_sale(const SaveState& save, const std::vector<u8>& record, int section, int row, int maker);
// The engine rows and the turbo's last three are bought by maker.
constexpr bool sold_by_maker(int section, int row) { return section == 0 || (section == 1 && row > 0); }

// The rims' nine makers, by the number that names them (string 2335 + maker), and the maker of a rim by its design number
// (Paint::flag); 0 for none. Rims of makers 8 and 10 exist and are marked as on sale, but the shop has no row for them.
constexpr int kRimMakers[9] = {1, 2, 3, 4, 5, 6, 7, 9, 11};
int rim_maker(int design);
std::vector<int> rims_for_sale(const SaveState& save, const PaintTable& paints, int maker);

enum class PurchaseCheck {
    Fine,
    NoMoney,
    TooMany,    // 99 owned already, and the car can't wear one
    AboveKit,   // an inter cooler, turbine or air cleaner above the turbo kit's level: can be bought, not fitted
    SameLevel,  // as the part on the car
    LowerLevel, // than the part on the car
};
// `takes`: the car can wear the part (car_takes_part). Tyres, wheels and dress-up parts have no levels to compare.
PurchaseCheck check_purchase(const SaveState& save, const std::vector<u8>& record, int section, int row, int part, u32 price,
                             bool takes);

// Bought and put away: one more in the inventory, up to 99.
void buy_part(SaveState& save, int part, u32 price);
// Bought and fitted to the current car: `bytes` go into its record, what was in the row goes to the inventory (from both
// axles for row 0 of the tyres and wheels, which costs the price twice), a turbo kit sends the three other parts there too.
// The settings stay as they are.
void buy_and_fit(SaveState& save, int section, int row, u32 price, const std::vector<std::pair<u32, u8>>& bytes);

// What the shop pays: 0.6 of the price, cut to a whole number.
u32 selling_price(const PartPrices& prices, int part);
// Sells `count` of an owned part.
void sell_owned(SaveState& save, int part, int count, u32 each);
// Sells what the current car wears in a row, with its settings; a turbo kit's three companions go to the inventory. Front
// and rear tyres or wheels in one go pay nothing: the original takes the price for the front one and gives it for the rear.
void sell_fitted(SaveState& save, int section, int row, u32 price);

// Selling a fitted part of this category puts settings back, which the question says.
constexpr bool has_settings(int category)
{
    return category == 13 || category == 14 || (category >= 17 && category <= 20) || category == 36;
}

// Fits kBoltOnTurbo, or takes it off again: the turbo parts go to the inventory then.
void fit_bolt_on_turbo(SaveState& save, u32 price);
void take_bolt_on_turbo(SaveState& save);

} // namespace txrd2r
