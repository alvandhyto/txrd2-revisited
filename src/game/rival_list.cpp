#include "game/rival_list.hpp"

#include "formats/car_db.hpp"
#include "formats/race_table.hpp"
#include "formats/text.hpp"
#include "game/car_figures.hpp"
#include "game/parking.hpp"
#include "save/save_state.hpp"

#include <algorithm>
#include <numeric>
#include <utility>

namespace txrd2r {

namespace {
constexpr int kLongCourses = 11, kCompanionKnown = 3;
}

RivalList::RivalList(const RaceTables& tables, const CarDatabase& db, const TextBank& bank, std::vector<int> cars) : tables_(tables), cars_(std::move(cars))
{
    list_.resize(std::min({cars_.size(), tables.drivers.size(), static_cast<std::size_t>(RaceTables::kDrivers)}));
    std::iota(list_.begin(), list_.end(), 0);
    for (const int id : cars_) {
        const CarSpec* car = db.car(id);
        makers_.push_back(car && car->maker < std::size(kMakerRank) ? kMakerRank[car->maker] : 0);
        names_.push_back(car ? bank.string(kCarNameFirstString + static_cast<u32>(id)) : std::vector<u16>{});
    }
}

u32 RivalList::orders(const SaveState& save) // 0x2DB534
{
    u32 all = ((1u << kOrders) - 1) & ~(1u << kUnbeaten);
    for (int d = 0; d < RaceTables::kDrivers; ++d)
        if (ParkingBoard::past(save, d).won > 0) all |= 1u << kUnbeaten;
    for (int c = 0; c < kLongCourses; ++c)
        if ((save.unlocked_courses() >> c & 1u) == 0) all &= ~(1u << c);
    return all;
}

bool RivalList::car_goes_after(int a, int b) const // 0x32D5E0
{
    const auto i = static_cast<std::size_t>(a), j = static_cast<std::size_t>(b);
    if (makers_[i] != makers_[j]) return makers_[j] < makers_[i];
    return names_[i] != names_[j] ? names_[j] < names_[i] : b < a;
}

bool RivalList::goes_after(const SaveState& save, int order, int a, int b) const
{
    // Those the list is about come first; each part goes by number.
    const auto parts = [&](bool a_first, bool b_first) { return a_first == b_first ? b < a : b_first; };
    const auto row = [&](int d) -> const DriverEntry& { return tables_.drivers[static_cast<std::size_t>(d)]; };
    switch (order) {
    case kBeaten: return parts(ParkingBoard::past(save, a).won > 0, ParkingBoard::past(save, b).won > 0);
    case kUnbeaten: return parts(ParkingBoard::past(save, a).won <= 0, ParkingBoard::past(save, b).won <= 0);
    case kCarName: return car_goes_after(a, b);
    case kTeam: return parts(row(a).team != -1, row(b).team != -1);
    case kCompanion: return parts(ParkingBoard::past(save, a).known >= kCompanionKnown, ParkingBoard::past(save, b).known >= kCompanionKnown);
    case kNumber: return b < a;
    default: // 0x32D7C0: of two from other courses each goes after the other, so where they end is the sort's doing
        if (row(a).course != order) return true;
        return row(b).course == order && b < a;
    }
}

void RivalList::sort(const SaveState& save, int order) // 0x32CF40, Shell's
{
    const int n = count();
    int gap = 1;
    while (gap <= n) gap = 3 * gap + 1;
    for (gap /= 3; gap > 0; gap /= 3)
        for (int i = gap; i < n; ++i) {
            const int held = driver(i);
            int j = i - gap;
            for (; j >= 0 && goes_after(save, order, driver(j), held); j -= gap)
                list_[static_cast<std::size_t>(j + gap)] = driver(j);
            list_[static_cast<std::size_t>(j + gap)] = held;
        }
}

} // namespace txrd2r
