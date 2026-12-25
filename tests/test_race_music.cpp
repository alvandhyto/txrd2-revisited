// Which music a race plays (docs/specs/race_sound.md §7). The disc tests read TXRD2R_DISC.
#include "disc/build_archive.hpp"
#include "disc/disc_id.hpp"
#include "disc/exe_image.hpp"
#include "disc/iso9660.hpp"
#include "formats/music.hpp"
#include "game/career.hpp"
#include "game/race_music.hpp"
#include "test.hpp"

#include <set>
#include <utility>

using namespace txrd2r;

TXRD2R_TEST(race_music_of_the_result)
{
    CHECK(RaceMusic::result(1, 1) == RaceMusic::kWon);
    CHECK(RaceMusic::result(1, 2) == RaceMusic::kLost);
    CHECK(RaceMusic::result(3, 2) == RaceMusic::kLost); // given up
    for (const int reason : {4, 5, 6, 8}) CHECK(RaceMusic::result(reason, 1) == RaceMusic::kNone);
}

TXRD2R_TEST(race_music_first_place)
{
    Purse purse;
    purse.goals = {60000, 65000, 70000, 75000, 80000};
    RaceReport r;
    r.kind = 2;
    r.time = 59000;
    CHECK(RaceMusic::in_first_place(purse, r));
    r.time = 61000;
    CHECK(!RaceMusic::in_first_place(purse, r));
    r.time = 59000;
    r.winner = 2;
    CHECK(!RaceMusic::in_first_place(purse, r));
    r = {};
    r.kind = 3; // against a rival there are no times to beat
    r.time = 59000;
    CHECK(!RaceMusic::in_first_place(Purse{}, r));
    r.kind = 8;
    r.score = 900;
    purse.goals = {800, 700, 600, 500, 400};
    purse.limit = 60000;
    CHECK(RaceMusic::in_first_place(purse, r));
}

TXRD2R_TEST(place_sounds_volume)
{
    CHECK(place_volume(15, 5) == 6);
    CHECK(place_volume(15, 0) == 5);
    CHECK(place_volume(10, 5) == 4);
    CHECK(place_volume(0, 5) == 0);
}

TXRD2R_DISC_TEST(race_music_on_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto disc = identify_disc(*iso, &error);
    REQUIRE(disc);
    const auto exe = ExeImage::load(*iso, *disc, &error);
    REQUIRE(exe);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    const auto file = archive->read(kMusicIndexEntry, &error);
    REQUIRE(file);
    const auto index = MusicIndex::decode(*file, &error);
    REQUIRE(index);
    const auto named = [&](int track, const char* start) { return track >= 0 && index->tracks.at(static_cast<std::size_t>(track)).name.starts_with(start); };
    CHECK(named(RaceMusic::kWon, "RESULT_WIN"));
    CHECK(named(RaceMusic::kLost, "RESULT_LOSE"));

    u32 seed = 1;
    std::set<int> all;
    for (int row = 0; row < 21; ++row)
        for (int weather = 0; weather < 6; ++weather)
            for (const bool night : {false, true})
                for (int again = 0; again < 20; ++again) {
                    const auto m = RaceMusic::choose(*exe, row, weather, night, seed, &error);
                    REQUIRE(m);
                    CHECK(named(m->race, "BATTLE_"));
                    CHECK(m->driving == RaceMusic::kNone || named(m->driving, "ENV_"));
                    CHECK(m->paused == RaceMusic::kNone || named(m->paused, "ENV_"));
                    all.insert(m->race);
                }
    CHECK(all.size() == 10); // each of the ten somewhere
    for (const auto& [kind, track] : {std::pair{3, 16}, {9, 17}, {10, 21}, {11, 21}, {12, 21}, {13, 20}, {14, 19}, {15, 18}}) {
        const auto m = RaceMusic::choose(*exe, 4, 1, true, seed, &error, kind); // whatever the weather
        REQUIRE(m);
        CHECK(m->race == track);
    }
    CHECK(!RaceMusic::choose(*exe, 21, 0, false, seed, &error));
    CHECK(!RaceMusic::choose(*exe, 0, 6, false, seed, &error));
}
