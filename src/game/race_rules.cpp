#include "game/race_rules.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <utility>

#include "base/ee_math.hpp"
#include "physics/car.hpp"

namespace txrd2r {

namespace {

using physics::Real;

constexpr float kDegrees = 57.2957802f, kFrame = 0.0166666675f; // 180 / π, 1 / 60
constexpr int kLongest = (99 * 60 + 59) * 1000 + 999;
constexpr int kFarOff = 200'000'000;
constexpr int kMostPenalties = 999;
constexpr int kGoodBend = 1000;
constexpr float kFastHit = 230.0f; // km/h
const Real kZero = 0.0f, kOne = 1.0f;

// What every bend asks for, by the race's table (0x3C86C0).
const std::array<std::vector<int>, 6> kBendTables{{{400, 400, 400, 400, 400, 400},
                                                   {300, 300, 300, 400, 400, 500, 500, 600},
                                                   {300, 300, 400, 500, 500, 500, 600, 600},
                                                   {500, 600, 600, 600, 600, 500, 500},
                                                   {500, 500, 500, 200, 400, 400, 500, 500},
                                                   {500, 200, 300, 400, 400, 400, 400, 400}}};

struct Step {
    float below, value;
};

bool before(CoursePlace a, CoursePlace b) { return std::pair(a.area, a.segment) < std::pair(b.area, b.segment); }

int whole(Real v) { return static_cast<int>(std::clamp(v.v, -2147483648.0f, 2147483520.0f)); }
Real real(int v) { return static_cast<float>(v); }

template <typename Vector> int sum(const Vector& v) { return std::accumulate(v.begin(), v.end(), 0); }

// `count` values had the mean `mean`; one more comes.
void take_into_mean(Real& mean, int& count, Real value)
{
    mean = (value * kOne + mean * real(count)) / real(count + 1);
    ++count;
}

// The gap over 50 m, as a share of 150 m.
Real trailing(Real gap)
{
    const Real share = (gap - Real(50.0f)) / Real(150.0f);
    return share < kZero ? kZero : share <= kOne ? share : kOne;
}

RaceResult result(int reason, int winner) { return {reason, winner}; }

} // namespace

int bend_points_asked(int table)
{
    return table >= 0 && table < static_cast<int>(kBendTables.size()) ? sum(kBendTables[static_cast<std::size_t>(table)]) : 0;
}

int time_of_frames(int frames)
{
    const int rest = frames % 3600;
    return frames / 3600 * 60000 + rest / 60 * 1000 + rest % 60 * 1000 / 60;
}

int drift_points(const physics::Car& car)
{
    Real points = ee::abs(Real(kDegrees) * car.drift);
    if (points < Real(10.0f)) points = kZero;
    const Real speed = car.body.speed, slow = 8.33333302f; // 30 km/h
    if (speed < slow)
        points = kZero;
    else
        points = points * (speed * (kOne + (Real(0.1f) * (speed - slow)) / Real(2.77777767f)));
    if (car.steer * car.drift < kZero) points = points * Real(1.5f); // steering against it
    int slipping = 0;
    for (std::size_t i = 0; i < 2; ++i) slipping += Real(0.3f) < car.wheel[i].slip ? 1 : 0;
    if (slipping > 0) points = points * (kOne + Real(0.2f) * real(slipping));
    const bool shifting = kZero < car.shift_time && car.last_gear != 0;
    const Real gas = car.cutting || shifting ? kZero : car.gear == -1 ? car.in.reverse : car.in.throttle;
    if (Real(0.5f) < gas && Real(0.5f) * car.spec.engine.limit < car.rpm) points = points * Real(1.2f);
    return whole((points * (kOne + Real(0.3f) * car.axle[0].share)) * Real(0.02f));
}

RaceReferee::RaceReferee(RaceRules rules, const RaceLine& line, std::vector<const RaceCar*> cars)
    : rules_(std::move(rules)), line_(&line), cars_(std::move(cars)), tallies_(cars_.size())
{
    choose_rules();
    if (between_ & kSpirit) { // 0x1B4A10
        const Real more = cars_[0]->car->spec.engine.torque - cars_[1]->car->spec.engine.torque, apart = ee::abs(more);
        const auto pick = [&](float strong, float weak) { weight_ = kZero < more ? strong : weak; };
        if (Real(30.0f) < apart)
            pick(2.0f, 1.0f);
        else if (Real(20.0f) < apart)
            pick(1.8f, 1.2f);
        else if (Real(10.0f) < apart)
            pick(1.7f, 1.3f);
        else if (Real(5.0f) < apart)
            pick(1.6f, 1.4f);
        else
            weight_ = 1.5f;
        tallies_[0].life = rules_.life;
    }
    if (between_ & kGap) {
        ahead_ = rules_.kind == 4 ? 100.0f : 200.0f;
        behind_ = rules_.kind == 4 ? -150.0f : -100.0f;
    }
    for (std::size_t i = 0; i < tallies_.size(); ++i) {
        RaceTally& t = tallies_[i];
        const u32 own = own_[i];
        if (own & (kTimeLimit | kShowLimit)) t.time_limit = rules_.time_limit;
        if (own & (kScoreWanted | kShowScore)) t.score_wanted = rules_.score_wanted;
        if (own & kBestSection) t.best_section = rules_.score_wanted;
        if (own & kDamage) {
            if (rules_.kind == 5) t.wall_loss = 1.5f;
            if (rules_.kind == 0 && cars_[i]->sure_footed) t.wall_loss = 0.5f;
        }
        if (own & kBends) set_up_bends(t);
        if (own & kBendsWanted) {
            t.table = rules_.section_table;
            const std::vector<int>& table = kBendTables[static_cast<std::size_t>(t.table)];
            t.score_wanted += sum(table);
            t.section_wanted = table[0];
        }
        if (own & kPosts) t.place = t.last_place = cars_[i]->car->body.origin;
    }
}

void RaceReferee::choose_rules()
{
    const int kind = rules_.kind, terms = rules_.terms;
    const bool shown = terms == 1, none = terms == 0 || terms == 4;
    u32 &a = own_[0], &b = own_[1];
    switch (rules_.sort) {
    case RaceRules::Conquest:
        a = kTime | kFigures;
        if (terms == 1 || terms == 2) a |= kWallCount | kWallMark;
        switch (kind) {
        case 0:
            between_ |= kSpirit;
            a |= kGoal | kDamage;
            b |= kGoal | kDamage;
            break;
        case 1: a |= kGoal | kBends | (shown ? kTimeLimit | kShowScore : none ? 0U : kTimeLimit | kScoreWanted); break;
        case 2: a |= kGoal | (shown ? kShowLimit : none ? 0U : u32{kTimeLimit}); break;
        case 3:
        case 4:
            between_ |= kGap;
            a |= kGoal;
            b |= kGoal;
            break;
        case 5: a |= kGoal | kDamage | (shown ? kShowLimit : kTimeLimit); break;
        case 6: a |= kGoal | kBends | kBendsWanted; break;
        case 7: a |= kPosts | (shown ? kShowLimit : kTimeLimit); break;
        case 8: a |= kPosts | kDrift | kTimeLimit | (shown ? kShowScore : kScoreWanted); break;
        default: break;
        }
        if (rules_.early_end) between_ |= kEarly;
        break;
    case RaceRules::Alone:
    case RaceRules::Alone2:
    case RaceRules::Alone3:
        a = kTime;
        switch (kind) {
        case 1: a |= kGoal | kBends | kGateScores | kBestSection | kWallCount | kGateTimes; break;
        case 2: a |= kGoal | kWallTime | kWallCount | kGateTimes; break;
        case 7: a |= kPosts | kWallTime | kWallCount; break;
        case 8: a |= kPosts | kDrift | kWallCount | kTimeLimit; break;
        default: break;
        }
        break;
    case RaceRules::TwoPlayers:
        a = b = kTime;
        switch (kind) {
        case 0:
            between_ |= kSpirit;
            a |= kGoal | kDamage;
            b |= kGoal | kDamage;
            break;
        case 1:
            between_ |= kScores;
            a |= kBends;
            b |= kBends;
            break;
        case 2:
            a |= kGoal;
            b |= kGoal;
            break;
        // The original has only those three for two players. The others are the port's own (dev/ONLINE.md "Battle modes"): what
        // the Conquest asks of its driver, asked of both.
        case 3:
        case 4:
            between_ |= kGap;
            a |= kGoal;
            b |= kGoal;
            break;
        case 5:
            a |= kGoal | kDamage;
            b |= kGoal | kDamage;
            break;
        case 6:
            a |= kGoal | kBends | kBendsWanted;
            b |= kGoal | kBends | kBendsWanted;
            break;
        default: break;
        }
        break;
    default: break;
    }
    if (tallies_.size() < 2) between_ &= kEarly;
}

void RaceReferee::set_up_bends(RaceTally& t) const
{
    CoursePlace low = line_->start_gate(), high = line_->goal_gate();
    if (line_->down()) std::swap(low, high);
    const int count = static_cast<int>(rules_.corners.size());
    t.section = -1;
    for (int k = 0; k < count; ++k) { // the first in the race comes last
        const int i = line_->down() ? k : count - 1 - k;
        const CourseCorner& c = rules_.corners[static_cast<std::size_t>(i)];
        if (before(c.start, low) || !before(c.start, high) || before(c.end, low) || !before(c.end, high)) continue;
        ++t.sections_left;
        t.section = i;
    }
    t.table_section = t.section;
}

bool RaceReferee::reached(const RaceCar& car, CoursePlace gate) const
{
    const CoursePlace at = car.on->footing.tracker[4].line;
    return line_->down() ? !before(gate, at) : !before(at, gate);
}

bool RaceReferee::between_bend(const RaceCar& car, const CourseCorner& bend) const
{
    const auto real_place = [&](CoursePlace p) { return line_->line().place_of(line_->line().number_of(p)); };
    CoursePlace from = real_place(bend.start), to = real_place(bend.end);
    if (before(to, from)) std::swap(from, to);
    const CoursePlace at = car.on->footing.tracker[4].line;
    return !before(at, from) && !before(to, at);
}

int RaceReferee::time_at(int time, const RaceCar& car, CoursePlace gate) const
{
    const CarPlace& p = car.place;
    const Real moved = (p.share + ee::abs(real(p.number - p.last_number))) - p.last_share;
    const Real to_gate = ee::abs(real(line_->line().number_of(gate) - p.last_number)) - p.last_share;
    const Real too_long = Real(kFrame) * (kOne - to_gate / moved);
    return std::clamp(whole(real(time) - Real(1000.0f) * too_long), -kFarOff, kFarOff); // rubbish for a car that stands still
}

int RaceReferee::time_at_posts(const RaceTally& t) const
{
    const auto post = [&](int i) {
        const auto& p = rules_.posts[static_cast<std::size_t>(i)];
        return physics::Vec3{p[0], p[1], p[2]};
    };
    const physics::Vec3 a = post(t.last_gate.from), b = post(t.last_gate.to), p = t.last_place, q = t.place;
    // Where the way from p to q crosses the line through both posts.
    const Real gate_x = -(b.x - a.x), gate_z = b.z - a.z, way_x = -(q.x - p.x), way_z = q.z - p.z;
    const Real gate = -(a.x * b.z - b.x * a.z), way = -(p.x * q.z - q.x * p.z);
    const Real one = gate_x * way_z, other = way_x * gate_z;
    const Real z = -(way_z * gate - gate_z * way) / (one - other) - p.z;
    const Real x = -(way_x * gate - gate_x * way) / (other - one) - p.x;
    const Real along = q.x - p.x;
    const Real share = physics::root(z * z + x * x) / physics::root(way_z * way_z + along * along);
    return whole(real(t.time) - Real(1000.0f) * (Real(kFrame) * (kOne - share)));
}

void RaceReferee::meet_gate(RaceTally& t, const RaceCar& car) const
{
    const int gate = rules_.start_gate + step() * (static_cast<int>(t.times.size()) + 1);
    if (gate < 0 || gate >= static_cast<int>(rules_.goals.size())) return; // the game reads on
    const CoursePlace at = rules_.goals[static_cast<std::size_t>(gate)].place;
    if (reached(car, at)) t.times.push_back(time_at(t.time - sum(t.times), car, at));
}

void RaceReferee::meet_gate_score(RaceTally& t, const RaceCar& car) const
{
    const int gate = rules_.start_gate + step() * (static_cast<int>(t.scores.size()) + 1);
    if (gate < 0 || gate >= static_cast<int>(rules_.goals.size())) return;
    if (reached(car, rules_.goals[static_cast<std::size_t>(gate)].place)) t.scores.push_back(t.score - sum(t.scores));
}

void RaceReferee::drift_bend(RaceTally& t, const RaceCar& car) const
{
    if (t.section < 0 || t.section >= static_cast<int>(rules_.corners.size()) || t.sections_left == 0) return;
    const bool inside = between_bend(car, rules_.corners[static_cast<std::size_t>(t.section)]);
    if (!t.in_section) {
        if (!inside) return;
        t.section_score = 0;
        t.in_section = true;
        t.spoilt = false;
        return;
    }
    t.section_score += drift_points(*car.car);
    if (!inside) return end_bend(t);
    const auto& touches = car.on->hull.touches;
    const bool wall = !touches.empty() && touches.front().of != physics::Touch::Of::Car;
    if (!wall && !(Real(3.5999999f) * car.car->speed < Real(3.0f))) return;
    t.section += step();
    t.section_score = 0;
    t.in_section = false;
    t.spoilt = true;
    --t.sections_left;
    t.streak = 0;
    take_into_mean(t.mean_section, t.sections, kZero);
}

void RaceReferee::end_bend(RaceTally& t) const
{
    t.section += step();
    t.score += t.section_score;
    t.in_section = false;
    --t.sections_left;
    if (t.best_section < t.section_score) {
        ++t.bettered;
        t.best_section = t.section_score;
    }
    take_into_mean(t.mean_section, t.sections, real(t.section_score));
    if (t.section_score < kGoodBend) {
        t.streak = 0;
        return;
    }
    constexpr std::array<int, 5> kMore{0, 0, 1000, 1500, 2000};
    ++t.streak;
    t.score += t.streak < 5 ? kMore[static_cast<std::size_t>(t.streak)] : 3000;
}

void RaceReferee::judge_wall(RaceTally& t, u32 rules) const
{
    const Real blow = t.wall_blow;
    if (rules & kWallMark) {
        constexpr std::array<Step, 8> kMark{{{0.5f, 0.005f}, {1, 0.01f}, {3, 0.018f}, {5, 0.05f}, {10, 0.1f}, {20, 0.15f}, {40, 0.25f}, {50, 0.5f}}};
        const auto s = std::find_if(kMark.begin(), kMark.end(), [&](const Step& k) { return blow < Real(k.below); });
        t.wall_mark = t.wall_mark + (s == kMark.end() ? kOne : Real(s->value)) / Real(2.0f);
    }
    if (t.penalties < kMostPenalties) {
        if (rules & kWallTime) {
            constexpr std::array<float, 7> kBelow{1, 5, 10, 15, 20, 30, 40};
            const auto s = std::find_if(kBelow.begin(), kBelow.end(), [&](float k) { return blow < Real(k); });
            t.penalty_time += 500 * static_cast<int>(s - kBelow.begin() + 1);
        }
        if (rules & (kWallTime | kWallCount)) ++t.penalties;
    }
    t.wall_blow = kZero;
    t.wall_wait = 0;
}

void RaceReferee::count(RaceTally& t, const RaceCar& car, u32 rules)
{
    if (rules & kTime) t.time = time_of_frames(++t.frames);
    if (rules & kGateTimes) meet_gate(t, car);
    if (rules & (kWallTime | kWallCount | kWallMark)) {
        if (car.touched_wall) {
            t.wall_blow = t.wall_blow + car.wall_blow / car.car->spec.mass;
            if (!(car.place.last_kmh < Real(kFastHit))) t.fast_hit = true;
            if (t.wall_wait == 0) t.wall_wait = 60;
        }
        if (t.wall_wait > 0 && --t.wall_wait == 0) judge_wall(t, rules);
    }
    const Real kmh = Real(3.5999999f) * car.car->speed;
    if (rules & kFigures) {
        if (++t.raced % 60 == 0) take_into_mean(t.mean_kmh, t.seconds, kmh);
        if (t.top_kmh < kmh) t.top_kmh = kmh;
        t.km = t.km + (car.car->speed / Real(60.0f)) / Real(1000.0f);
    }
    if (rules & kBends) drift_bend(t, car);
    if ((rules & kDrift) && car.car->gear != -1) t.score += drift_points(*car.car);
    if (rules & kGateScores) meet_gate_score(t, car);
}

std::optional<RaceResult> RaceReferee::as_good_as_won() const
{
    if ((between_ & kSpirit) && tallies_[0].life > 9000 && tallies_[1].life < 3000) return result(RaceResult::Beaten, 1);
    if ((between_ & kGap) && (Real(3.0f) * (ahead_ - behind_)) / Real(4.0f) < gap_) return result(RaceResult::Beaten, 1);
    return std::nullopt;
}

std::optional<RaceResult> RaceReferee::spirits()
{
    const Real first = cars_[0]->place.gone, second = cars_[1]->place.gone;
    gap_ = first - second;
    const std::array<Real, 2> behind{second - first, gap_};
    for (std::size_t i = 0; i < 2; ++i) {
        const Real share = weight_ * trailing(behind[i]); // the first car's weight for both
        if (Real(50.0f) < behind[i]) tallies_[i].life = std::max(0, tallies_[i].life - whole(Real(2.0f) + Real(14.0f) * share));
    }
    if (tallies_[0].life <= 0) return result(RaceResult::Beaten, 2);
    if (tallies_[1].life <= 0) return result(RaceResult::Beaten, 1);
    return std::nullopt;
}

std::optional<RaceResult> RaceReferee::distance()
{
    gap_ = cars_[0]->place.gone - cars_[1]->place.gone;
    if (!(gap_ < ahead_)) return result(RaceResult::Beaten, 1);
    if (gap_ <= behind_) return result(RaceResult::Beaten, 2);
    return std::nullopt;
}

std::optional<RaceResult> RaceReferee::scores()
{
    for (std::size_t i = 0; i < 2; ++i)
        if (!tallies_[i].finished && goal(tallies_[i], *cars_[i], own_[i])) tallies_[i].finished = true;
    if (!tallies_[0].finished || !tallies_[1].finished) return std::nullopt;
    const int a = tallies_[0].score, b = tallies_[1].score;
    return result(RaceResult::Goal, b < a ? 1 : a < b ? 2 : 3);
}

std::optional<RaceResult> RaceReferee::goal(RaceTally& t, const RaceCar& car, u32 rules) const
{
    if (!reached(car, line_->goal_gate())) return std::nullopt;
    if ((rules & (kWallTime | kWallCount | kWallMark)) && t.wall_wait > 0) judge_wall(t, rules);
    return result(RaceResult::Goal, (rules & kScoreWanted) && t.score < t.score_wanted ? 2 : 1);
}

bool RaceReferee::posts(RaceTally& t, const RaceCar& car) const
{
    if (rules_.post_run.empty() || t.next_post >= static_cast<int>(rules_.post_run.size())) return !rules_.post_run.empty();
    const PostGate gate = rules_.post_run[static_cast<std::size_t>(t.next_post)];
    t.last_gate = gate;
    t.shown_gate = t.next_post;
    const auto post = [&](int i) {
        const auto& p = rules_.posts[static_cast<std::size_t>(i)];
        return physics::Vec3{p[0], p[1], p[2]};
    };
    const physics::Vec3 a = post(gate.from), b = post(gate.to), now = car.car->body.origin, was = t.last_place;
    const auto side = [](const physics::Vec3& u, const physics::Vec3& v) { return u.z * v.x - u.x * v.z; };
    // From one side of the gate to the other, that way round, and between the posts.
    const Real one = side(now - was, a - was), other = side(now - was, b - was);
    const bool moved = !(now.x == was.x && now.z == was.z);
    if (moved && !(side(b - a, now - a) < kZero) && side(b - a, was - a) <= kZero
        && ((!(one < kZero) && other <= kZero) || (one <= kZero && !(other < kZero))))
        ++t.next_post;
    t.last_place = t.place;
    t.place = now;
    return t.next_post == static_cast<int>(rules_.post_run.size());
}

std::optional<RaceResult> RaceReferee::own_end(RaceTally& t, const RaceCar& car, u32 rules) const
{
    if ((rules & kTimeLimit) && t.time_limit < t.time) {
        t.time = t.time_limit;
        return result(RaceResult::Beaten, 2);
    }
    if (rules & kGoal)
        if (const auto r = goal(t, car, rules)) return r;
    if ((rules & kBendsWanted) && t.table_section != t.section) {
        if (t.section_score < t.section_wanted) return result(RaceResult::Beaten, 2);
        const std::vector<int>& table = kBendTables[static_cast<std::size_t>(t.table)];
        ++t.table_at;
        t.table_section = t.section;
        t.section_wanted = t.table_at < static_cast<int>(table.size()) ? table[static_cast<std::size_t>(t.table_at)] : 0;
        t.streak = 0;
    }
    if (rules & kDamage) {
        int loss = 0;
        if (const auto& touches = car.on->hull.touches; !touches.empty()) {
            const physics::Touch& touch = touches.front();
            if (touch.of != physics::Touch::Of::Car)
                loss = whole(Real(40.0f) * t.wall_loss);
            else if (t.life > 3000)
                loss = whole(Real(10.0f) * t.touch_loss);
            const Real least = real(loss), by_blow = (least * touch.blow) / Real(1000.0f);
            loss = whole(least < by_blow ? by_blow : least);
        }
        t.life = std::max(0, t.life - loss);
        if (t.life <= 0) return result(RaceResult::Beaten, 2);
    }
    if ((rules & kPosts) && posts(t, car)) return result(RaceResult::Goal, 1);
    return std::nullopt;
}

std::optional<RaceResult> RaceReferee::judge()
{
    for (std::size_t i = 0; i < tallies_.size(); ++i)
        if (!tallies_[i].finished) count(tallies_[i], *cars_[i], own_[i]);

    std::optional<RaceResult> end;
    std::size_t by = tallies_.size(); // whose own end it is
    if (between_ & kEarly) end = as_good_as_won();
    if (!end && (between_ & kSpirit)) end = spirits();
    if (!end && (between_ & kGap)) end = distance();
    if (!end && (between_ & kScores)) end = scores();
    for (std::size_t i = 0; !end && i < tallies_.size(); ++i) {
        if (tallies_[i].finished) continue;
        end = own_end(tallies_[i], *cars_[i], own_[i]);
        by = i;
    }
    if (!end) return std::nullopt;
    if (by == 1) end->winner = end->winner == 1 ? 2 : 1;
    if ((between_ & kEarly) && end->winner == 1) end->reason = RaceResult::Runaway;
    return end;
}

void RaceReferee::settle(const RaceResult& r)
{
    for (std::size_t i = 0; i < tallies_.size(); ++i) {
        RaceTally& t = tallies_[i];
        const u32 own = own_[i];
        if (r.reason == RaceResult::Goal && r.winner == static_cast<int>(i) + 1) {
            if (own & kPosts)
                t.time = time_at_posts(t);
            else if (own & kGateTimes)
                t.time = std::accumulate(t.times.begin(), t.times.end(), 0, [](int all, int x) { return all + std::clamp(x, 0, kLongest); });
            else if (own & kTime)
                t.time = time_at(t.time, *cars_[i], line_->goal_gate());
        } else if (r.reason == RaceResult::Beaten) {
            if ((own & kTimeLimit) && r.winner == 2)
                t.time = t.time_limit;
            else if (own & (kGateTimes | kTime))
                t.time += cars_[0]->place.number % 17; // stands in for the thousandths
        }
        t.time = std::clamp(t.time, 0, kLongest);
        if ((own & kTime) && t.times.empty()) t.times.push_back(t.time);
        if ((own & (kBends | kDrift)) && t.scores.empty()) t.scores.push_back(t.score);
    }
}

} // namespace txrd2r
