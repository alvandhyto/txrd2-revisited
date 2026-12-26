#include "game/menu_music.hpp"

#include "formats/race_table.hpp"
#include "game/career.hpp"
#include "save/save_state.hpp"

#include <algorithm>

namespace txrd2r {

namespace {

// The front end's pages by number (frontend.md §2)
enum Page {
    kRaceEntry = 2, kCourseInformation = 4, kParking = 9, kGoPass = 11, kHub = 12, kNightHub = 13, kPage14 = 14, kNumberPlate = 21,
    kPartsLibrary = 23, kPlayerCar = 25, kRecordFirst = 28, kRecordSecond = 29, kPage32 = 32, kRecordLast = 34, kRivalInformation = 36,
    kRomSettings = 37, kSettings = 38, kTestRun = 42, kSponsor = 43, kKeepFirst = 49, kKeepLast = 50, kCarRun = 52
};

bool keeps(int page) { return page == kKeepFirst || page == kKeepLast; }
bool of_records(int page) { return page >= kRecordFirst && page <= kRecordLast; }

} // namespace

MenuMusic MenuMusic::of(const SaveState& save, const RaceTables* tables)
{
    MenuMusic m;
    m.night = save.night();
    if (!tables) return m;
    const int stage = Career::stage_of(save);
    const int count = std::min(RaceTables::kDrivers, static_cast<int>(tables->drivers.size()));
    for (int i = 0; i < count && !m.slasher; ++i) {
        const DriverEntry& d = tables->drivers[static_cast<std::size_t>(i)];
        m.slasher = d.kind >= 9 && d.kind <= 11 && Career::stage_of(d.course) >= stage && Career::may_be_met(save, i) && Career::times_beaten(save, i) == 0;
    }
    return m;
}

std::optional<int> MenuMusic::on_the_way(int page, int next, int place) const
{
    if (next == page || keeps(next) || keeps(page)) return std::nullopt;
    switch (next) {
    case 0:
    case 15: return kTitle;
    case kPage14:
    case 48:
    case 51:
    case kCarRun:
    case 53: return kNone;
    case kRecordFirst:
    case 30:
    case 31:
    case 33:
    case 35: return kHomeDay;
    case kRecordSecond:
    case 47: return kEntryDay;
    case kRecordLast: return kStaffRoll;
    case kGoPass: return entry();
    case kRivalInformation: return page == kPage14 || page < 0 ? kNone : home();
    case kSponsor:
        if (page == kHub || page == kNightHub) return kSponsorSelect;
        return page == kParking || place == kParking ? parking() : kSponsorSelect;
    case 1:
    case kRaceEntry:
    case kCourseInformation:
    case kParking:
    case kNumberPlate:
    case 22:
    case kPartsLibrary:
    case kPlayerCar:
    case 26:
    case kPage32:
    case kRomSettings:
    case kSettings:
    case kTestRun: return std::nullopt;
    default: return next < 0 || next > 54 ? std::nullopt : std::optional(home());
    }
}

std::optional<int> MenuMusic::in_state(int page, int from, int place, int state) const
{
    const auto of_garage = [&](int asked) { return !of_records(asked) ? home() : asked == kRecordSecond ? kEntryDay : kHomeDay; };
    switch (page) {
    case kRaceEntry: return state == 12 ? kPrizeGet : state == 10 || state == 11 ? kPaddockDay : entry();
    case kCourseInformation:
        if (state == 0) return night ? kHomeNight : kHomeDay;
        return state == 1 || state == 2 ? std::optional(entry()) : std::nullopt;
    case kParking:
        switch (state) {
        case 19: return kPrizeGet;
        case 18:
        case 20:
        case 21:
        case 25:
        case 26: return kWon;
        case 23: return std::nullopt;
        default: return parking();
        }
    case kTestRun:
        if ((state >= 2 && state <= 5) || state == 8) return of_records(place) ? kEntryDay : entry();
        return of_garage(place);
    case kPage32: return state >= 5 && state <= 8 ? kEntryDay : kHomeDay;
    case kNumberPlate:
    case kPartsLibrary:
    case kPlayerCar:
    case kRomSettings:
    case kSettings: return of_garage(from);
    default: return std::nullopt;
    }
}

} // namespace txrd2r
