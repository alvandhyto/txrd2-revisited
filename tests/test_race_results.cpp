// The results and the menu after a race (docs/specs/race_results.md).
#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/iso9660.hpp"
#include "game/race_results.hpp"
#include "vfs/vfs.hpp"

#include <string>

using namespace txrd2r;

namespace {

RaceSession race_with(int rank, int kind, const RaceReport& report)
{
    RaceSession s;
    s.kind = kind;
    s.purse.rank = rank;
    s.purse.kind = kind;
    s.purse.goals = {1000, 2000, 3000, 4000, 5000};
    s.purse.limit = 9000;
    s.report = report;
    s.report->kind = kind;
    return s;
}

int placed(int rank, int kind, int time, int winner = 1, int reason = 1, int score = 0)
{
    RaceReport r;
    r.time = time;
    r.score = score;
    r.winner = winner;
    r.reason = reason;
    const RaceSession s = race_with(rank, kind, r);
    RaceReport of_kind = *s.report;
    return RaceResults::place_of(s.purse, of_kind);
}

} // namespace

TXRD2R_TEST(results_place_by_the_race)
{
    CHECK(placed(0, 2, 1000) == 0);
    CHECK(placed(0, 2, 1001) == 1);
    CHECK(placed(1, 2, 5001) == RaceResults::kUnplaced);
    CHECK(placed(0, 2, 500, 2) == RaceResults::kUnplaced); // lost
    CHECK(placed(0, 3, 99999) == 0);                       // against a rival a win is the first place
    CHECK(placed(2, 2, 99999) == 0);                       // and in MASTER
    CHECK(placed(0, 2, 500, 2, 3) == RaceResults::kRetired);
    CHECK(placed(0, 1, 8000, 1, 1, 1000) == 0); // by points, within the time
    CHECK(placed(0, 1, 9001, 1, 1, 1000) == RaceResults::kUnplaced);
}

TXRD2R_DISC_TEST(results_menu_on_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    const Vfs vfs(*archive);
    constexpr i32 kOutcome = 14, kPlace = 26, kExperience = 31, kPicture = 0;
    const auto picture = [](const ScreenView& v, i32 id) { return static_cast<int>(v.property(v.item_by_id(id), kPicture)); };
    const auto shown = [](const ScreenView& v, i32 id) { return v.visible(v.item_by_id(id)); };

    RaceReport second;
    second.time = 1500;
    auto results = RaceResults::load(vfs, race_with(0, 2, second), 2, 195, 2000, &error);
    REQUIRE(results);
    CHECK(results->place() == 1 && picture(results->sheet(), kPlace) == 1 && shown(results->sheet(), kPlace));
    CHECK(picture(results->title(), kOutcome) == 0); // RANKING

    // It comes out of the dark, and only then answers.
    CHECK(results->darkness() == 1);
    results->frame(MenuCode::Confirm);
    CHECK(!results->menu_open());
    for (int f = 0; f < 30; ++f) CHECK(!results->frame(MenuCode::None));
    CHECK(results->darkness() == 0);
    results->frame(MenuCode::Back); // nothing to go back to
    CHECK(!results->menu_open());
    results->frame(MenuCode::Confirm);
    CHECK(results->menu_open());
    for (int f = 0; f < 60; ++f) results->frame(MenuCode::None);
    results->frame(MenuCode::Back);
    for (int f = 0; f < 60; ++f) results->frame(MenuCode::None);
    CHECK(!results->menu_open());
    results->frame(MenuCode::Confirm);
    for (int f = 0; f < 60; ++f) results->frame(MenuCode::None);
    CHECK(results->choice() == RaceResults::Choice::Continue);
    results->frame(MenuCode::Left); // round the end, past the replay
    CHECK(results->choice() == RaceResults::Choice::Retry);
    int frames = 1;
    CHECK(!results->frame(MenuCode::Confirm));
    while (frames < 100 && !results->frame(MenuCode::None)) ++frames;
    CHECK(frames > 15 && frames < 30 && results->darkness() == 1);

    // MASTER has no places; a trial has no C-EXP.
    RaceReport lost;
    lost.winner = 2;
    results = RaceResults::load(vfs, race_with(2, 3, lost), 2, 1, 0, &error);
    REQUIRE(results);
    CHECK(!shown(results->sheet(), kPlace) && picture(results->title(), kOutcome) == 3 && shown(results->sheet(), kExperience));
    lost.reason = 3;
    results = RaceResults::load(vfs, race_with(3, 7, lost), 8, 1, 0, &error);
    REQUIRE(results);
    CHECK(!shown(results->sheet(), kPlace) && picture(results->title(), kOutcome) == 2 && !shown(results->sheet(), kExperience));
}

TXRD2R_DISC_TEST(results_of_practice_on_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    const Vfs vfs(*archive);
    using Choice = RaceResults::Choice;
    RaceSession s = practice_run(2, 0, 1, RaceSession::kClockKind, {});
    s.report.emplace().time = 65432;
    auto results = RaceResults::load(vfs, s, 2, 195, 2000, &error);
    REQUIRE(results);
    CHECK(!results->title().visible(results->title().item_by_id(14))); // no word on how it ended
    for (int f = 0; f < 30; ++f) results->frame(MenuCode::None);
    results->frame(MenuCode::Confirm);
    for (int f = 0; f < 60; ++f) results->frame(MenuCode::None);
    CHECK(results->menu_open() && results->choice() == Choice::Retry);
    results->frame(MenuCode::Right); // past the replay
    CHECK(results->choice() == Choice::Exit);
    results->frame(MenuCode::Right);
    CHECK(results->choice() == Choice::Retry);
    results->frame(MenuCode::Left);
    CHECK(results->choice() == Choice::Exit);
    int frames = 0;
    results->frame(MenuCode::Confirm);
    while (frames < 100 && !results->frame(MenuCode::None)) ++frames;
    CHECK(frames < 30 && results->darkness() == 1);
}

TXRD2R_DISC_TEST(results_against_a_rival_on_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    const Vfs vfs(*archive);
    using Choice = RaceResults::Choice;
    const auto outcome = [](const ScreenView& v) { return static_cast<int>(v.property(v.item_by_id(14), 0)); };
    for (int kind = 0; kind <= 8; ++kind)
        for (const int reason : {1, 2, 3}) {
            RaceReport r;
            r.time = 65432;
            r.reason = reason;
            r.winner = reason == 1 ? 1 : 2;
            RaceSession s = race_with(0, kind, r);
            s.driver = s.rival = 3;
            auto results = RaceResults::load(vfs, s, 0, 1, 0, &error);
            REQUIRE(results);
            CHECK(outcome(results->title()) == (reason == 1 ? 4 : 3));
            for (int f = 0; f < 30; ++f) results->frame(MenuCode::None);
            results->frame(MenuCode::Confirm);
            for (int f = 0; f < 60; ++f) results->frame(MenuCode::None);
            CHECK(results->menu_open() && results->choice() == Choice::Continue);
            results->frame(MenuCode::Right);
            CHECK(results->choice() == Choice::Retry);
            results->frame(MenuCode::Right); // past the replay and its saving
            CHECK(results->choice() == Choice::Continue);
        }
}
