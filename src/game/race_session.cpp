#include "game/race_session.hpp"

#include "base/log.hpp"
#include "formats/car_db.hpp"
#include "game/car_record.hpp"
#include "game/new_day.hpp"
#include "game/parking.hpp"
#include "game/race_calendar.hpp"
#include "save/system_data.hpp"

#include <algorithm>
#include <utility>

namespace txrd2r {

namespace {

constexpr int kFirstRival = 437; // of the ready-made cars, for the races against one
constexpr int kLastGate = 9;     // of a long course
constexpr u32 kComesAfter = 0x10; // of DriverEntry::ways: races once the one before is beaten
constexpr int kFirstBoss = 9, kLastBoss = 12; // kinds of drivers: the one of a course
constexpr int kBossMovies = 25, kBeatenMovies = 14, kStageMovies = 21; // by the course and by the stage
constexpr int kHubPage = 12;

RaceSession on(int course, int direction, const RaceSetting& day)
{
    RaceSession s;
    s.run.course = course;
    s.run.direction = direction;
    s.run.weather = race_weather(day.save_weather, course);
    s.run.night = day.night;
    s.run.shift_assist = day.shift_assist;
    return s;
}

} // namespace

RaceSession organised_race(const RaceEntry& race, int index, bool won_before, const RaceSetting& day)
{
    RaceSession s = on(race.course, race_direction(race), day);
    s.start_gate = race.start_gate;
    s.goal_gate = race.goal_gate;
    s.kind = race.kind;
    s.purse = race_purse(race, index, won_before, day.sponsors);
    s.time_limit = s.purse.limit;
    if (race.kind == 1) s.score_wanted = s.purse.goals[0];
    if ((race.kind == 3 || race.kind == 4) && race.rival >= 0) s.rival = kFirstRival + race.rival;
    return s;
}

RaceSession trial_race(const TrialEntry& trial, int kind, int index, int course, const RaceSetting& day)
{
    // The weather is the one of the course the menu stands on.
    RaceSession s = on(RaceSession::kGymkhanaLot, 1, day);
    s.run.weather = race_weather(day.save_weather, course);
    s.goal_gate = 1;
    s.kind = kind;
    s.purse = trial_purse(trial, kind, index, course, day.sponsors);
    s.time_limit = s.purse.limit;
    if (kind == RaceSession::kDriftKind) s.score_wanted = s.purse.goals[0];
    return s;
}

RaceSession practice_run(int course, int start, int goal, int kind, const RaceSetting& day)
{
    RaceSession s = on(course, start < goal ? 1 : 0, day);
    s.start_gate = start;
    s.goal_gate = goal;
    s.kind = s.purse.kind = kind;
    s.practice = true;
    return s;
}

namespace {

RaceSession against(const RaceTables& tables, const SaveState& save, int driver, const RaceSetting& day)
{
    const DriverEntry& d = tables.drivers[static_cast<std::size_t>(driver)];
    const bool regular = Career::driver_class(driver) == 0;
    const ParkingBoard::Past past = regular ? ParkingBoard::past(save, driver) : ParkingBoard::Past{};
    RaceSession s = on(day.course, race_direction(d), day);
    s.driver = driver;
    s.rival_kind = d.kind;
    s.kind = d.race_kind;
    s.start_gate = d.start_gate;
    s.goal_gate = d.goal_gate;
    s.easier = regular && past.won <= 0 && past.lost_unbeaten;
    const int limit = s.easier ? d.easy_limit : d.limit, score = s.easier ? d.easy_score : d.score;
    switch (s.kind) { // 0x328BB0
    case 1: s.score_wanted = score; [[fallthrough]];
    case 2:
    case 5: s.time_limit = time_of_frames(limit); break;
    case 6: s.section_table = d.limit; break;
    case RaceSession::kGymkhanaKind:
        s.time_limit = time_of_frames(limit);
        s.purse.index = d.score - 1;
        break;
    default: break;
    }
    s.purse.kind = s.kind;
    // The one a course is known for is introduced at the first meeting; other kinds have a scene on the course (PLACEHOLDER).
    if (regular && d.kind >= kFirstBoss && d.kind <= kLastBoss && past.won == 0 && past.lost == 0) s.movie = kBossMovies + day.course;
    return s;
}

} // namespace

RaceSession rival_race(const RaceTables& tables, const SaveState& save, int driver, const RaceSetting& day)
{
    if (const int of = Career::driver_class(driver); of == 2 || of == 3) { // 0x2719F0, 0x271340
        constexpr int kPartRivalKind = 4;
        RaceSession s = against(tables, save, driver, day);
        s.run.direction = 0;
        s.start_gate = kLastGate; // the whole course, down
        s.goal_gate = 0;
        s.kind = kPartRivalKind;
        if (of == 2) s.rival_record = save.team_car();
        if (of == 3) {
            ParkingBoard::Unknown who = ParkingBoard::unknown(save);
            s.kind = who.race_kind;
            s.rival_record = std::move(who.record);
        }
        s.purse.kind = s.kind;
        s.rival = driver;
        return s;
    }
    std::vector<int> order{driver};
    bool friends = false;
    if (ParkingBoard::past(save, driver).won <= 0) {
        const auto row = [&](int n) -> const DriverEntry& { return tables.drivers[static_cast<std::size_t>(n)]; };
        if (const int team = row(driver).team; team >= 0) {
            for (int n = driver - 1; n >= 0 && row(n).team == team; --n) order.insert(order.begin(), n);
        } else if (row(driver + 1).ways & kComesAfter) {
            order.push_back(driver + 1);
            friends = true;
        }
    }
    RaceSession first = against(tables, save, order.front(), day);
    first.early_end = friends;
    for (std::size_t i = 1; i < order.size(); ++i) first.after.push_back(against(tables, save, order[i], day));
    const auto with_car = [](RaceSession& s) {
        // PLACEHOLDER: of kinds 1 and 2 the driver's recorded run goes along as a ghost
        if (s.kind != 1 && s.kind != 2) s.rival = s.driver;
    };
    with_car(first);
    std::ranges::for_each(first.after, with_car);
    return first;
}

RaceSession sponsor_test(const RaceTables& tables, const SaveState& save, int driver, std::vector<u8> car, const RaceSetting& day)
{
    const DriverEntry& d = tables.drivers[static_cast<std::size_t>(driver)];
    RaceSetting there = day;
    there.course = d.course;
    RaceSession s = against(tables, save, driver, there);
    s.own_record = std::move(car);
    if (s.kind == RaceSession::kGymkhanaKind) { // in the weather of the course they are asked for on
        s.run.course = RaceSession::kGymkhanaLot;
        s.run.direction = 1;
        s.start_gate = 0;
        s.goal_gate = 1;
    }
    if (s.kind == 0 || s.kind == 3 || s.kind == 4) s.rival = driver;
    return s;
}

std::optional<RaceSession> next_race(const RaceSession& race)
{
    if (race.after.empty() || !race.report || race.report->winner != 1) return std::nullopt;
    RaceSession next = race.after.front();
    next.after.assign(race.after.begin() + 1, race.after.end());
    next.earlier = race.earlier;
    next.earlier.push_back(*race.report);
    next.life = rested(race.report->life);
    return next;
}

ModeId begin_race(GameContext& ctx, const RaceSession& race)
{
    if (race.movie < 0) return ModeId::CarRun;
    ctx.movie_request = {static_cast<u8>(race.movie)};
    ctx.movie_next = ModeId::CarRun;
    return ModeId::Movie;
}

bool tell_of_boss(GameContext& ctx, RaceSession& race)
{
    const auto it = std::ranges::find(race.news, u8{CareerNews::Beaten}, &CareerNews::type);
    if (it == race.news.end() || !it->first || !ctx.system_data) return false;
    std::string error;
    const auto cars = CarDatabase::load(ctx.vfs, &error);
    const auto parts = PartPrices::load(ctx.vfs, &error);
    const auto tables = RaceTables::load(ctx.vfs, &error);
    if (!cars || !parts || !tables) {
        TXRD2R_LOG_ERROR("race: %s", error.c_str());
        return false;
    }
    SaveState& save = ctx.system_data->state();
    u32 seed = static_cast<u32>(ctx.frame);
    const DriverEntry& boss = tables->drivers[static_cast<std::size_t>(*it->first)];
    switch (boss.kind) {
    case 9: {
        ctx.movie_request = {static_cast<u8>(kBeatenMovies + boss.course)};
        const int stage = Career(save, *cars, *parts, *tables, seed).stage();
        if (stage == Career::stage_of(boss.course)) ctx.movie_request.push_back(static_cast<u8>(kStageMovies + stage));
        break;
    }
    case 10: ctx.movie_request = {36, 39}; break; // 0x3C75B0
    case 11: ctx.movie_request = {38, 39}; break;
    case 12: ctx.movie_request = {37}; break;
    default: return false;
    }
    if (!step_clock(save, ctx.vfs, *cars, seed, &error)) TXRD2R_LOG_ERROR("day and night: %s", error.c_str());
    ctx.race.reset();
    ctx.home_menu_return_page = kHubPage;
    ctx.movie_next = ModeId::HomeMenu;
    modes().request(ModeId::Movie);
    return true;
}

void settle_race(GameContext& ctx, RaceSession& race)
{
    if (!race.report || !ctx.system_data) return;
    std::string error;
    const auto cars = CarDatabase::load(ctx.vfs, &error);
    const auto parts = PartPrices::load(ctx.vfs, &error);
    const auto tables = RaceTables::load(ctx.vfs, &error);
    if (!cars || !parts || !tables) {
        TXRD2R_LOG_ERROR("race: %s (it isn't paid)", error.c_str());
        return;
    }
    u32 seed = static_cast<u32>(ctx.frame);
    Career career(ctx.system_data->state(), *cars, *parts, *tables, seed);
    race.earlier.push_back(*race.report);
    for (const RaceReport& report : std::exchange(race.earlier, {}))
        for (const CareerNews& n : career.finish(report, race.purse).news) race.news.push_back(n);
    race.report.reset();
}

} // namespace txrd2r
