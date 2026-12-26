// The 357 rivals as RIVAL INFO lists them (docs/specs/rival_info.md §2, §3).
#pragma once

#include "base/bytes.hpp"

#include <vector>

namespace txrd2r {

class CarDatabase;
class SaveState;
class TextBank;
struct RaceTables;

class RivalList {
public:
    // What the list can be sorted by: one of the long courses, 0-10, or
    enum Order : int { kBeaten = 11, kUnbeaten = 12, kCarName = 13, kTeam = 14, kCompanion = 15, kNumber = 16 };
    static constexpr int kOrders = 17;

    // `cars`: the car each of them drives.
    RivalList(const RaceTables& tables, const CarDatabase& db, const TextBank& bank, std::vector<int> cars);

    static u32 orders(const SaveState& save); // those that can be chosen, a bit each
    void sort(const SaveState& save, int order); // from how it is now
    int count() const { return static_cast<int>(list_.size()); }
    int driver(int i) const { return list_[static_cast<std::size_t>(i)]; }

private:
    bool goes_after(const SaveState& save, int order, int a, int b) const; // `a` after `b`
    bool car_goes_after(int a, int b) const;

    const RaceTables& tables_;
    std::vector<int> cars_, makers_;
    std::vector<std::vector<u16>> names_; // of the cars
    std::vector<int> list_;
};

} // namespace txrd2r
