// Which music the front end's pages have (docs/formats/music.md §3).
#include "formats/race_table.hpp"
#include "game/menu_music.hpp"
#include "save/save_state.hpp"
#include "test.hpp"

#include <utility>
#include <vector>

using namespace txrd2r;

namespace {

constexpr int kFromNowhere = -1;

} // namespace

TXRD2R_TEST(menu_music_between_pages)
{
    MenuMusic m;
    CHECK(m.on_the_way(1, 15, kFromNowhere) == MenuMusic::kTitle);
    CHECK(m.on_the_way(15, 12, kFromNowhere) == MenuMusic::kHomeDay);
    CHECK(!m.on_the_way(15, 22, kFromNowhere)); // GAME OPTION goes on with what plays
    CHECK(!m.on_the_way(12, 12, kFromNowhere));
    CHECK(m.on_the_way(12, 11, kFromNowhere) == MenuMusic::kEntryDay);
    CHECK(m.on_the_way(2, 52, kFromNowhere) == MenuMusic::kNone);
    CHECK(m.on_the_way(12, 43, kFromNowhere) == MenuMusic::kSponsorSelect);
    CHECK(m.on_the_way(4, 43, 9) == MenuMusic::kParkingDay); // back from a course to the parking area's sponsor
    CHECK(m.on_the_way(4, 43, 12) == MenuMusic::kSponsorSelect);
    CHECK(m.on_the_way(-1, 36, kFromNowhere) == MenuMusic::kNone);
    m.night = true;
    CHECK(m.on_the_way(11, 13, kFromNowhere) == MenuMusic::kHomeNight);
    CHECK(m.on_the_way(13, 11, kFromNowhere) == MenuMusic::kEntryNight);
    CHECK(m.on_the_way(9, 43, kFromNowhere) == MenuMusic::kParkingNight);
    m.slasher = true;
    CHECK(m.on_the_way(11, 13, kFromNowhere) == MenuMusic::kHomeSlasher);
}

TXRD2R_TEST(menu_music_of_states)
{
    MenuMusic m;
    CHECK(m.in_state(2, 11, -1, 0) == MenuMusic::kEntryDay);
    CHECK(m.in_state(2, 11, -1, 10) == MenuMusic::kPaddockDay);
    CHECK(m.in_state(2, 11, -1, 12) == MenuMusic::kPrizeGet);
    CHECK(m.in_state(9, 13, -1, 19) == MenuMusic::kPrizeGet);
    CHECK(m.in_state(9, 13, -1, 18) == MenuMusic::kWon);
    CHECK(!m.in_state(9, 13, -1, 23));
    CHECK(m.in_state(9, 13, -1, 0) == MenuMusic::kParkingDay);
    CHECK(m.in_state(4, 12, -1, 0) == MenuMusic::kHomeDay);
    CHECK(m.in_state(4, 12, -1, 2) == MenuMusic::kEntryDay);
    CHECK(!m.in_state(4, 12, -1, 3));
    CHECK(m.in_state(42, 10, 10, 0) == MenuMusic::kHomeDay);
    CHECK(m.in_state(42, 10, 10, 2) == MenuMusic::kEntryDay);
    CHECK(m.in_state(23, 44, -1, 0) == MenuMusic::kHomeDay);
    CHECK(m.in_state(23, 29, -1, 0) == MenuMusic::kEntryDay);
    CHECK(!m.in_state(15, 12, -1, 0));
}

TXRD2R_TEST(menu_music_while_a_slasher_waits)
{
    RaceTables tables;
    tables.drivers.resize(3);
    tables.drivers[1].kind = 10;
    tables.drivers[1].course = 2; // of the second stage
    constexpr u32 kSecondDriver = 0x49CC + 6;
    const auto music = [&](bool met, int beaten, u32 courses) {
        SaveState save;
        std::vector<u8> bytes = save.bytes();
        bytes[kSecondDriver + 2] = static_cast<u8>(beaten);
        bytes[kSecondDriver + 4] = met;
        for (u32 i = 0; i < 4; ++i) bytes[SaveState::kUnlockedCourses + i] = static_cast<u8>(courses >> (8 * i));
        save.assign(std::move(bytes));
        return MenuMusic::of(save, &tables).slasher;
    };
    CHECK(music(true, 0, 0x7)); // the second stage
    CHECK(music(true, 0, 0x1));
    CHECK(!music(false, 0, 0x7));
    CHECK(!music(true, 1, 0x7));
    CHECK(!music(true, 0, 0x7FF)); // of a stage that is over
}
