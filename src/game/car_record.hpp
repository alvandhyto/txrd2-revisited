// Car records (the 216 bytes a car in the garage or in a dealer's stock is kept in, docs/specs/frontend.md §12.3) made
// from the game's data, and what a car is worth with the parts on it.
#pragma once

#include "base/bytes.hpp"
#include "formats/car_db.hpp"

#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class SaveState;
class Vfs;

// 0x32DD40: puts car `id` in a record: its number, engine layout, state and database price.
void set_record_car(std::vector<u8>& record, const CarDatabase& db, int id);
// A new car: an empty record (0x186A80) with the car in it.
std::vector<u8> new_car_record(const CarDatabase& db, int id);

// The game's ready-made cars (rivals, tuned cars …): archive entry 3101, 388 bytes each (docs/formats/car_db.md §4).
class PresetCars {
public:
    static constexpr u32 kEntry = 3101, kSize = 388;
    static std::optional<PresetCars> load(const Vfs& vfs, std::string* error);
    explicit PresetCars(std::vector<u8> data) : data_(std::move(data)) {}

    int count() const { return static_cast<int>(data_.size() / kSize); }
    // 0x328660: preset `n` as a car record; empty when there is no such preset.
    std::vector<u8> record(const CarDatabase& db, int n) const;
    int course(int n) const { return data_[kSize * static_cast<u32>(n) + 72]; } // where its driver races

private:
    std::vector<u8> data_;
};

// The TUNED CAR DEALER's four cars, FF, FR, MR and 4WD (0x2386B0, frontend.md §22.2): presets 507 on, four per tier; the
// tier goes by the furthest long course open.
constexpr int kTunedCars = 4;
int tuned_car_tier(u32 open_courses); // 0–4
std::vector<std::vector<u8>> tuned_car_stock(const PresetCars& presets, const CarDatabase& db, u32 open_courses);

// The parts' prices by part id, in thousands of CP: archive entry 3134.
class PartPrices {
public:
    static constexpr u32 kEntry = 3134;
    static std::optional<PartPrices> load(const Vfs& vfs, std::string* error);
    explicit PartPrices(std::vector<i32> prices) : prices_(std::move(prices)) {}
    i32 of(int part) const
    {
        return part >= 0 && static_cast<std::size_t>(part) < prices_.size() ? prices_[static_cast<std::size_t>(part)] : 0;
    }

private:
    std::vector<i32> prices_;
};

// 0x32E310: a car's price in thousands of CP (frontend.md §12.2). The mode is the game's number.
enum class PriceMode {
    Database = 0,
    SaleDays = 1, // the NEW CAR DEALER's, by the day
    Used = 2,     // less for wear; parts at 0.7 of their price
    UsedLess = 3, // the same with a steeper table; parts at 0.65
    Tuned = 4,    // the car with its parts, a quarter more
    TradeIn = 5,  // half, less for wear; parts at 0.1
    Sale = 6,     // the same; parts at 0.125
    Paid = 7,     // what was paid for it
};
u32 car_price(const CarDatabase& db, const PartPrices& parts, const std::vector<u8>& record, PriceMode mode, bool with_parts,
              int day = 1);

// 0x23A0D0: the car goes into the garage. The record keeps the price it holds, or gets the database's.
bool buy_record(SaveState& save, const CarDatabase& db, std::vector<u8> record, bool make_current);
// The same for a car that was won: no purchase is counted.
bool add_record(SaveState& save, const CarDatabase& db, std::vector<u8> record);
// 0x239EB0: the garage car at list position `position` leaves with all its parts. A state-2 car may go back on sale.
void leave_garage(SaveState& save, const CarDatabase& db, int position);
// Its parts go back to the inventory first (TRADE CAR ONLY, SELL CAR ONLY).
void strip_parts(SaveState& save, int position);

} // namespace txrd2r
