#include "game/record_challenge.hpp"

#include "game/race_calendar.hpp"
#include "game/race_records.hpp"
#include "game/race_session.hpp"

#include <algorithm>
#include <array>

namespace txrd2r {

namespace {

constexpr int kLastGate = 9; // of a long course
constexpr int kRecordPage = 30;

} // namespace

void RecordChoice::start(int of, bool assist)
{
    *this = {};
    attack = of;
    shift_assist = assist;
}

int RecordChoice::kind() const
{
    if (attack == Gymkhana) return for_points ? RaceSession::kDriftKind : RaceSession::kGymkhanaKind;
    return attack == Points ? RaceSession::kBendsKind : RaceSession::kClockKind;
}

int RecordChoice::race_course() const { return attack == Gymkhana ? RecordBook::kPark : course; }

int RecordChoice::race_weather() const
{
    constexpr std::array<int, kSkies> kPark{0, 3, 1, 2, 4, 5}; // 0x2CE0B8
    if (attack == Gymkhana) return kPark[static_cast<std::size_t>(std::clamp(weather, 0, kSkies - 1))];
    return txrd2r::race_weather(weather, course);
}

RaceSession record_run(const RecordChoice& choice, const RecordTables& tables, const RecordBook& book, int time_limit)
{
    RaceSession s;
    s.record = choice;
    s.kind = s.purse.kind = choice.kind();
    s.back_page = kRecordPage;
    s.time_limit = time_limit;
    s.own_record = choice.car;
    s.run.course = choice.race_course();
    s.run.weather = choice.race_weather();
    s.run.night = choice.night;
    s.run.shift_assist = choice.shift_assist;
    if (choice.attack == RecordChoice::Gymkhana) {
        s.run.direction = 1;
        s.goal_gate = 1;
        s.purse.index = choice.way;
    } else {
        const int last = choice.course < RecordChoice::kLongCourses ? kLastGate : 1;
        s.run.direction = choice.way;
        s.start_gate = choice.way != 0 ? 0 : last;
        s.goal_gate = last - s.start_gate;
    }
    s.record_goals = tables.course(s.run.course, choice.way);
    if (s.kind == RaceSession::kBendsKind) s.score_wanted = book.best_bend(); // the bend to better
    return s;
}

} // namespace txrd2r
