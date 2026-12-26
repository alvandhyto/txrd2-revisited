// The USED CAR DEALER's cars, day by day, and what a new Conquest game starts with on sale (docs/specs/frontend.md §13.3).
#pragma once

#include "base/bytes.hpp"
#include "formats/car_db.hpp"

#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class SaveState;
class Vfs;

// The game's event lists (archive entries 3135 and 3136): each event has conditions and rewards, pairs of a kind and two numbers.
struct GameEvent {
    struct Item {
        i32 kind = 0;
        int a = 0, b = 0;
    };
    int need = 0; // which of the conditions must hold, a rule number
    std::vector<Item> conditions, rewards;
};
std::vector<GameEvent> parse_events(const std::vector<u8>& data);

// The used dealer's calendar: entry 3136's events by day of the month, and entry 3127's cars with the days they stay.
class UsedCarCalendar {
public:
    static constexpr u32 kEvents = 3136, kCars = 3127;
    static std::optional<UsedCarCalendar> load(const Vfs& vfs, std::string* error);

    struct Offer {
        int place = 0;
        int car = -1, days = 0; // -1: any car of the stock, with a day's luck
    };
    // The offers on `day` for a player of progress `tier` (1-5).
    std::vector<Offer> offers(int tier, int day) const;

private:
    std::vector<GameEvent> events_;
    std::vector<std::pair<int, int>> cars_;
};

// The best part on sale of every kind the car takes, each of a random maker or type. (0x32DE50)
void fit_all_parts(std::vector<u8>& record, const SaveState& save, const CarSpec& car, u32& seed);

// 0x238A30: the next day at the used dealer. A car stays a few days, then another takes its place. `seed` is the C library's
// rand() state.
void next_used_stock(SaveState& save, const CarDatabase& db, const UsedCarCalendar& calendar, u32& seed);

} // namespace txrd2r
