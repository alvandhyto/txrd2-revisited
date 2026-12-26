// Which music the front end's pages have (docs/formats/music.md §3).
#pragma once

#include <optional>

namespace txrd2r {

class SaveState;
struct RaceTables;

struct MenuMusic {
    static constexpr int kNone = -1, kTitle = 0, kHomeDay = 1, kHomeNight = 2, kHomeSlasher = 3, kPaddockDay = 4, kSponsorSelect = 5,
                         kWon = 43, kStaffRoll = 49, kPrizeGet = 56;
    // The songs (sequence.md)
    static constexpr int kEntryDay = 71, kEntryNight = 72, kParkingDay = 73, kParkingNight = 74;
    static constexpr int kPrizeGetTimes = 2; // that one stops

    bool night = false;
    bool slasher = false; // somebody of the drivers of kinds 9 to 11 may be met and was never beaten

    static MenuMusic of(const SaveState& save, const RaceTables* tables);

    // The track when `next` takes over from `page` (0x20D9C0); nothing leaves it as it is. `place`: the page that the front end keeps as
    // the one a visit started from (0x31DFC0).
    std::optional<int> on_the_way(int page, int next, int place) const;
    // And when `page`, entered from `from`, goes into one of its states, also its first (0x20D430).
    std::optional<int> in_state(int page, int from, int place, int state) const;

private:
    int home() const { return slasher ? kHomeSlasher : night ? kHomeNight : kHomeDay; }
    int entry() const { return night ? kEntryNight : kEntryDay; }
    int parking() const { return night ? kParkingNight : kParkingDay; }
};

} // namespace txrd2r
