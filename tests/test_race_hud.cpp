// The meters, the countdown and the pause menu of a race (docs/specs/race_hud.md).
#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/iso9660.hpp"
#include "formats/car_db.hpp"
#include "game/car_record.hpp"
#include "formats/text.hpp"
#include "game/pause_menu.hpp"
#include "game/race_hud.hpp"
#include "game/system_config.hpp"
#include "vfs/vfs.hpp"

#include <string>
#include <vector>

using namespace txrd2r;

TXRD2R_TEST(hud_needle_turns_in_steps)
{
    Needle n{-181, 40, 5, 0, 180, -181};
    n.follow(180);
    CHECK(n.angle == -176);
    for (int i = 0; i < 100; ++i) n.follow(180);
    CHECK(n.angle == 40);
    n.follow(400); // past the end of the dial it stays at the end
    CHECK(n.angle == 40);
    for (int i = 0; i < 100; ++i) n.follow(90);
    CHECK(n.angle == -70.5f);
}

TXRD2R_TEST(hud_measures_move_their_point)
{
    constexpr int p = kPointPlace;
    CHECK((measure_places(0) == std::array{0, 0, 0, p, 0}));
    CHECK((measure_places(1234) == std::array{4, 3, 2, p, 1}));
    CHECK((measure_places(62689) == std::array{8, 6, p, 2, 6}));
    CHECK((measure_places(218729) == std::array{7, p, 8, 1, 2}));
}

TXRD2R_DISC_TEST(hud_countdown_on_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    const Vfs vfs(*archive);
    const auto db = CarDatabase::load(vfs, &error);
    REQUIRE(db);
    const auto record = new_car_record(*db, 0);
    RaceHud::Setup setup;
    setup.car = db->car(0);
    setup.record = &record;
    auto hud = RaceHud::load(vfs, setup, &error);
    REQUIRE(hud);
    hud->start_countdown();
    std::vector<int> seconds;
    int go = 0;
    for (int f = 1; f <= 400; ++f) {
        CHECK(hud->race_started() == (f > Countdown::kFrames));
        const auto beep = hud->frame({}, false);
        if (beep == Countdown::Beep::Second) seconds.push_back(f);
        if (beep == Countdown::Beep::Go) go = f;
    }
    // One a second, and GO as the race starts.
    CHECK(go == Countdown::kFrames + 1);
    CHECK((seconds == std::vector<int>{33, 93, 153}));

    // The end: light for the 61 frames of its animation and six more, dark before the 90 are over.
    CHECK(hud->darkness() == 0);
    hud->end(RaceHud::End::Decided);
    int still_light = 0;
    for (int f = 0; f < 90; ++f) {
        hud->frame({}, false);
        if (hud->darkness() == 0) ++still_light;
    }
    CHECK(still_light == 68);
    CHECK(hud->darkness() == 1);

    // A new one comes out of the dark.
    hud = RaceHud::load(vfs, setup, &error);
    REQUIRE(hud);
    hud->start_countdown();
    hud->frame({}, false);
    CHECK(hud->darkness() == 1);
    for (int f = 0; f < 20; ++f) hud->frame({}, false);
    CHECK(hud->darkness() == 0);
}

TXRD2R_DISC_TEST(pause_menu_on_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    const Vfs vfs(*archive);
    const auto bank = TextBank::load(vfs, &error, kRaceTextEntry);
    REQUIRE(bank);
    CHECK(text_to_ascii(bank->string(1691)) == "RETIRE");
    CHECK(text_to_ascii(bank->string(876)) == "CONTINUE");

    auto menu = PauseMenu::load(vfs, false, false, &error);
    REQUIRE(menu);
    using Event = PauseMenu::Event;
    SystemConfig config;
    config.bgm_volume = 1;
    const auto open = [&] {
        menu->open(config);
        for (int f = 0; f < 40; ++f) CHECK(menu->frame(MenuCode::None) == Event::None);
        CHECK(menu->paused() && menu->row() == PauseMenu::Continue);
    };
    const auto covered = [&](i32 square) {
        const std::size_t item = menu->screen().item_by_id(square);
        return menu->screen().visible(item) && menu->screen().property(item, 15) > 0;
    };
    CHECK(!menu->paused() && !menu->shown());
    open();
    CHECK(!covered(28) && covered(29)); // BGM at 1 of 15
    CHECK(!covered(57));                // SE at 15

    // Settings change at once; volumes stop at their ends.
    menu->frame(MenuCode::Down);
    menu->frame(MenuCode::Right);
    CHECK(config.bgm_volume == 2 && covered(30));
    for (int i = 0; i < 4; ++i) menu->frame(MenuCode::Left);
    CHECK(config.bgm_volume == 0 && covered(28));
    CHECK(menu->frame(MenuCode::Confirm) == Event::None);
    menu->frame(MenuCode::Down);
    menu->frame(MenuCode::Down);
    menu->frame(MenuCode::Left);
    CHECK(menu->row() == PauseMenu::Vibration && config.game_switches[0] == 0);

    // Back undoes them, and the menu closes over the running race.
    CHECK(menu->frame(MenuCode::Back) == Event::Resumed);
    CHECK(config.bgm_volume == 1 && config.game_switches[0] == 1);
    CHECK(!menu->paused() && menu->shown());
    for (int f = 0; f < 12; ++f) menu->frame(MenuCode::None);
    CHECK(!menu->shown());

    // Start keeps them.
    open();
    menu->frame(MenuCode::Down);
    menu->frame(MenuCode::Right);
    CHECK(menu->frame(MenuCode::Start) == Event::Resumed);
    CHECK(config.bgm_volume == 2);
    for (int f = 0; f < 12; ++f) menu->frame(MenuCode::None);

    open();
    menu->frame(MenuCode::Up); // round to the last row
    CHECK(menu->frame(MenuCode::Confirm) == Event::Retired);
    CHECK(!menu->shown()); // without closing
}

TXRD2R_DISC_TEST(pause_menu_with_retry_on_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    const Vfs vfs(*archive);
    auto menu = PauseMenu::load(vfs, true, false, &error);
    REQUIRE(menu);
    using Event = PauseMenu::Event;
    SystemConfig config;
    config.bgm_volume = 1;
    menu->open(config);
    for (int f = 0; f < 40; ++f) menu->frame(MenuCode::None);
    CHECK(menu->rows() == 6 && menu->row() == PauseMenu::Continue);
    menu->frame(MenuCode::Up);
    CHECK(menu->row() == PauseMenu::Retire);
    for (int i = 0; i < 3; ++i) menu->frame(MenuCode::Down);
    CHECK(menu->row() == PauseMenu::BgmVolume);
    menu->frame(MenuCode::Right);
    const std::size_t third = menu->screen().item_by_id(35);
    CHECK(config.bgm_volume == 2 && menu->screen().visible(third));
    menu->frame(MenuCode::Up);
    CHECK(menu->row() == PauseMenu::Retry);
    CHECK(menu->frame(MenuCode::Confirm) == Event::Again && !menu->shown());

    // With the port's PHOTO MODE before RETIRE: the menu stays open behind it.
    menu = PauseMenu::load(vfs, true, true, &error);
    REQUIRE(menu);
    menu->open(config);
    for (int f = 0; f < 40; ++f) menu->frame(MenuCode::None);
    CHECK(menu->rows() == 7);
    menu->frame(MenuCode::Up);
    CHECK(menu->row() == PauseMenu::Retire);
    menu->frame(MenuCode::Up);
    CHECK(menu->row() == PauseMenu::Photo);
    CHECK(menu->frame(MenuCode::Confirm) == Event::Photo && menu->paused());
    menu->frame(MenuCode::Up);
    CHECK(menu->row() == PauseMenu::Vibration);
    menu->frame(MenuCode::Down);
    menu->frame(MenuCode::Down);
    CHECK(menu->frame(MenuCode::Confirm) == Event::Retired && !menu->shown());
}

TXRD2R_DISC_TEST(hud_of_a_spirit_battle_on_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    const Vfs vfs(*archive);
    const auto db = CarDatabase::load(vfs, &error);
    REQUIRE(db);
    const std::vector<u8> record = new_car_record(*db, 0);
    RaceHud::Setup setup;
    setup.car = db->car(0);
    setup.record = &record;
    setup.kind = 0;
    setup.rival = true;
    auto hud = RaceHud::load(vfs, setup, &error);
    REQUIRE(hud);
    const auto value = [&](i32 id, i32 property) { return hud->panel().property(hud->panel().item_by_id(id), property); };
    constexpr i32 kPicture = 0, kX = 2, kScaleX = 12, kOpacity = 15;
    RaceTally tally;
    RaceHud::Values now;
    hud->frame(now, false, &tally);
    CHECK(value(11, kScaleX) == 34 && value(13, kScaleX) == 34 && value(0, kOpacity) == 0 && value(7, kX) == 64);
    // A wall takes 1,000 from the rival, who is 80 m behind.
    now.gap = 80;
    now.rival_life = 11000;
    now.rival_touched_wall = true;
    hud->frame(now, false, &tally);
    CHECK(value(13, kScaleX) < 34 && value(14, kScaleX) == 34 && value(12, kScaleX) == 34);
    CHECK(value(0, kPicture) == 15 && value(0, kOpacity) == 1 && value(7, kX) > 24 && value(7, kX) < 25);
    CHECK(value(1, kPicture) == 4 + 8 && value(2, kPicture) == 4 + 7 && value(3, kPicture) == 16 && value(4, kPicture) == 4 + 4); // 87.48 yards
    now.rival_touched_wall = false;
    for (int f = 0; f < 30; ++f) hud->frame(now, false, &tally);
    CHECK(value(14, kScaleX) == value(13, kScaleX));
}

// Kind 6: the goal of the next bend, the bends left, CLEARED after a bend with its points and nothing after a spoilt one.
TXRD2R_DISC_TEST(hud_of_bends_with_goals_on_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    const Vfs vfs(*archive);
    const auto db = CarDatabase::load(vfs, &error);
    REQUIRE(db);
    const std::vector<u8> record = new_car_record(*db, 0);
    RaceHud::Setup setup;
    setup.car = db->car(0);
    setup.record = &record;
    setup.kind = 6;
    auto hud = RaceHud::load(vfs, setup, &error);
    REQUIRE(hud);
    CHECK(hud->panel().entry() == 19085);
    const auto value = [&](i32 id, i32 property) { return hud->panel().property(hud->panel().item_by_id(id), property); };
    constexpr i32 kPicture = 0, kOpacity = 15;
    RaceTally tally;
    tally.sections_left = 6;
    tally.section_wanted = 400;
    for (int f = 0; f < 10; ++f) {
        hud->frame({}, false, &tally);
        CHECK(!hud->tells_cleared());
    }
    CHECK(value(5, kPicture) == 3 && value(4, kPicture) == 3 && value(3, kPicture) == 3 + 4); // 400
    CHECK(value(3, kOpacity) == 1 && value(2, kOpacity) == 0);
    CHECK(value(7, kPicture) == 14 && value(8, kPicture) == 14 + 6);

    tally.in_section = true;
    tally.section_score = 450;
    hud->frame({}, false, &tally);
    CHECK(!hud->tells_cleared());
    tally.in_section = false; // through it, and the next one asks for 600
    tally.sections = 1;
    tally.sections_left = 5;
    tally.section_wanted = 600;
    hud->frame({}, false, &tally);
    CHECK(hud->tells_cleared() && value(3, kPicture) == 3 + 6 && value(8, kPicture) == 14 + 5);
    for (int f = 0; f < 60; ++f) hud->frame({}, false, &tally);
    CHECK(!hud->tells_cleared());

    tally.in_section = true;
    tally.section_score = 0;
    hud->frame({}, false, &tally);
    tally.in_section = false;
    tally.sections = 2;
    tally.section_score = 599; // one short
    hud->frame({}, false, &tally);
    CHECK(!hud->tells_cleared());
    tally.in_section = true;
    hud->frame({}, false, &tally);
    tally.in_section = false;
    tally.spoilt = true;
    tally.sections = 3;
    tally.section_score = 0;
    hud->frame({}, false, &tally);
    CHECK(!hud->tells_cleared());
}
