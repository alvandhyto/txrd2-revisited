// The team of the second stage (docs/specs/team.md).
#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/iso9660.hpp"
#include "formats/car_db.hpp"
#include "formats/text.hpp"
#include "game/connection_net.hpp"
#include "game/connection_text.hpp"
#include "game/sponsor_team.hpp"
#include "save/save_state.hpp"
#include "vfs/vfs.hpp"

#include <array>
#include <string>
#include <utility>
#include <vector>

using namespace txrd2r;

namespace {

constexpr u32 kTeam = 0x566C;

// A game with some values changed, 4 bytes each.
SaveState with(const SaveState& from, const std::vector<std::pair<u32, u32>>& words)
{
    std::vector<u8> bytes = from.bytes();
    for (const auto& [at, value] : words)
        for (u32 i = 0; i < 4; ++i) bytes[at + i] = static_cast<u8>(value >> 8 * i);
    SaveState s;
    s.assign(bytes);
    return s;
}
int state(const SaveState& s) { return s.bytes()[kTeam + 1]; }
bool has_letter(const SaveState& s, int id, bool challenge)
{
    for (int box = 0; box < Mailbox::kBoxes; ++box)
        for (const auto& l : Mailbox::letters(s, box))
            if (l.id == id && l.challenge() == challenge) return true;
    return false;
}

} // namespace

TXRD2R_DISC_TEST(sponsor_team_comes_and_asks)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    const Vfs vfs(*archive);
    const auto db = CarDatabase::load(vfs, &error);
    const auto team = SponsorTeam::load(vfs, &error);
    REQUIRE(db && team);

    SaveState s;
    s.start_conquest("TEST");
    u32 seed = 5;
    team->morning(s, seed);
    CHECK(state(s) == SponsorTeam::Unknown); // not in the first stage

    // who it is goes by the share of battles won, shorts +0x24 and +0x26
    const auto who = [&](u32 won, u32 lost) {
        SaveState t = with(s, {{SaveState::kUnlockedCourses, 0x7}, {0x24, won | lost << 16}});
        team->morning(t, seed);
        CHECK(state(t) == SponsorTeam::Chosen);
        return static_cast<int>(t.bytes()[kTeam]);
    };
    CHECK(who(5, 0) == 0 && who(9, 1) == 1 && who(8, 2) == 1 && who(7, 3) == 2 && who(0, 0) == 2 && who(0, 4) == 2);

    // it begins after a day with a battle won: a letter, a car of the stage's five
    s = with(s, {{SaveState::kUnlockedCourses, 0x7}, {0x24, 9 | 1 << 16}});
    team->morning(s, seed);
    team->morning(s, seed);
    CHECK(state(s) == SponsorTeam::Chosen);
    s = with(s, {{0x60, 1}});
    team->morning(s, seed);
    CHECK(state(s) == SponsorTeam::Idle && has_letter(s, 116, false));
    CHECK(s.challenger() >= 467 && s.challenger() < 472);
    const auto car = [&] { return s.team_car()[8] | s.team_car()[9] << 8; };
    CHECK(db->car(car()) != nullptr);
    s = with(s, {{0x60, 0}});
    for (int id = 0; id < 600; id += 5) s.set_part_on_sale(id); // some of the parts

    // a week later its letter comes, of three parts, and then every week
    int weekly = 0;
    for (int day = 0; day < 28; ++day) {
        team->morning(s, seed);
        CHECK(state(s) == SponsorTeam::Idle);
    }
    for (const auto& l : Mailbox::letters(s, Mailbox::kNormal)) {
        weekly += l.id == 125;
        CHECK(l.sections.size() == 3 && l.sections[0].part < 10 && l.sections[1].part >= 80 && l.sections[1].part < 83 && l.sections[2].part >= 10 && l.sections[2].part < 20);
    }
    CHECK(weekly == 3); // the first after two weeks

    // five hundred fans make it ask, once, in one of three ways
    std::array<int, 3> ways{};
    for (int i = 0; i < 60; ++i) {
        SaveState t = with(s, {{0xD6C, 600}});
        team->morning(t, seed);
        CHECK(state(t) == SponsorTeam::Asks);
        SponsorTeam::meet(t);
        const int way = t.bytes()[kTeam + 4];
        CHECK(way < 3 && t.meeting(SaveState::kMetAtParts).has_value() == (way == 0) && t.meeting(SaveState::kMetAtDealer).has_value() == (way == 1));
        CHECK(has_letter(t, 119, true) == (way == 2));
        CHECK(t.part_on_sale(SponsorTeam::part(t)));
        ++ways[static_cast<std::size_t>(way)];
        if (way != 2) continue;
        // taken, it waits at night on its course; after six days it has gone
        SaveState u = t;
        SponsorTeam::accept(u);
        CHECK(state(u) == SponsorTeam::Waits && u.has_event(SaveState::kEventChallenge));
        const auto e = u.first_event(SaveState::kEventChallenge);
        CHECK(e && e->first == u.bytes()[kTeam + 2] && e->second == 1 && e->third == u.challenger());
        u.drop_challenges(u.challenger());
        CHECK(!u.has_event(SaveState::kEventChallenge));
        for (int day = 0; day < 6; ++day) team->morning(t, seed);
        CHECK(state(t) == SponsorTeam::Idle && has_letter(t, 119, false));
    }
    CHECK(ways[0] > 5 && ways[1] > 5 && ways[2] > 5);

    // a Slasher beaten: its last race
    s = with(s, {{0xCD4, 1}});
    team->morning(s, seed);
    CHECK(state(s) == SponsorTeam::LastAsks && has_letter(s, 119, true));
    SponsorTeam::accept(s);
    CHECK(state(s) == SponsorTeam::LastWaits);
    team->morning(s, seed);
    CHECK(state(s) == SponsorTeam::LastWaits);
}

TXRD2R_DISC_TEST(sponsor_team_words)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    const Vfs vfs(*archive);
    const auto team = SponsorTeam::load(vfs, &error);
    const auto bank = TextBank::load(vfs, &error);
    REQUIRE(team && bank);
    SaveState s;
    s.start_conquest("TEST");
    for (u32 who = 0; who < 3; ++who) {
        s = with(s, {{kTeam, who | 4u << 16}});
        const std::string asks = text_to_ascii(team->words(*bank, s, SponsorTeam::kChallenge));
        const std::string course = text_to_ascii(bank->string(713 + ConnectionText::course_order(4)));
        CHECK(asks.find(course) != std::string::npos);
        CHECK(!team->words(*bank, s, SponsorTeam::kLost).empty());
        for (int line = 0; line < SponsorTeam::kLines; ++line) {
            const std::string text = text_to_ascii(team->words(*bank, s, static_cast<SponsorTeam::Line>(line)));
            CHECK(!text.empty() && text.find("{ff") == std::string::npos);
        }
    }
}
