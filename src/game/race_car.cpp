#include "game/race_car.hpp"

#include <algorithm>
#include <utility>

#include "base/ee_math.hpp"
#include "physics/car.hpp"

namespace txrd2r {

namespace {

using physics::Real;

constexpr float kPi = 3.14159274f, kKmh = 3.5999999f;
constexpr int kTableStep = 8, kPastGoal = 40; // segments
constexpr int kLots = 19;                    // course numbers from here on
const Real kZero = 0.0f;
const Real kRaising = 0.05f;                 // of the headlamps, a frame
constexpr int kBlink = 20;                   // frames the hazards are lit, and then dark: 90 times a minute
constexpr int kStorm = 4;                    // the weather from which on they are lit by day

physics::Vec3 flat(physics::Vec3 v)
{
    v.y = 0.0f;
    return v;
}

Real length_of(physics::Vec3 v) { return physics::normalize(v); }

bool before(CoursePlace a, CoursePlace b) { return std::pair(a.area, a.segment) < std::pair(b.area, b.segment); }

} // namespace

Real within_half_turn(Real degrees)
{
    const Real half = 180.0f, whole = 360.0f;
    for (int i = 0; !(degrees <= half) || degrees < -half; ++i) {
        if (i > 100) return kZero;
        degrees = degrees <= half ? degrees + whole : degrees - whole;
    }
    return degrees;
}

Real angle_between(const physics::Vec3& a, const physics::Vec3& b)
{
    const Real lengths = length_of(a) * length_of(b);
    const Real angle = lengths == kZero ? kZero : ee::acos(physics::dot(a, b) / lengths);
    return (Real(180.0f) * angle) / Real(kPi);
}

void RaceCar::light_up(bool night, int weather)
{
    lamps = night || weather >= kStorm;
    raised = lamps ? Real(1.0f) : kZero;
}

void RaceCar::obey(const DrivingControls& controls, bool night, int weather)
{
    if (controls.has(DrivingControls::kLight)) lamps = !lamps;
    if (controls.has(DrivingControls::kPassing) && !passing) {
        passing_ = 32 - passing_;
        passing = true;
    }

    // table 0x3D3EF0
    constexpr u8 kBySideLamps = kSideLit | kTailLit, kAll = kHeadLit | kBySideLamps;
    lit = lamps || (!night && weather >= kStorm) ? kAll : !night && weather != 0 ? kBySideLamps : 0;
    const u8 steady = lit;
    if (passing) lit ^= kHighLit;
    raised = lit & (kHeadLit | kHighLit) ? std::min(raised + kRaising, Real(1.0f)) : std::max(raised - kRaising, kZero);
    if (raised == Real(1.0f)) {
        // the flash counts from when the lamps are up
        if (passing) {
            --passing_;
            lit = passing_ / 8 % 2 == 1 ? steady ^ kHighLit : steady;
            if (passing_ <= 0) passing = false;
        }
    } else {
        lit &= static_cast<u8>(~(kHeadLit | kHighLit));
    }
    // Ours: the original lights the winkers of a car with WINKER TUNE as long as its headlamps shine (race_place.md §4).
    if (controls.has(DrivingControls::kHazards)) {
        hazards = !hazards;
        blink_ = 0;
    }
    if (hazards) {
        if (blink_ < kBlink) lit |= kWinkersLit;
        blink_ = (blink_ + 1) % (2 * kBlink);
    }
    if (car->gear == -1) lit |= kReverseLit;
    if (controls.has(DrivingControls::kBrake)) lit |= kBrakeLit;
}

void RaceCar::feel_touches()
{
    touched_car = touched_wall = false;
    for (const physics::Touch& t : on->hull.touches) {
        (t.of == physics::Touch::Of::Car ? touched_car : touched_wall) = true;
        if (t.of != physics::Touch::Of::Car) wall_blow = t.blow;
    }
    landed = car->wheels_down != 0 && in_air_ >= 10;
    if (landed) air_frames = in_air_;
    in_air_ = car->wheels_down == 0 ? in_air_ + 1 : 0;
}

RaceLine::RaceLine(const CourseLine& line, const StartOrder& order, CoursePlace start, CoursePlace goal)
    : line_(&line), down_(runs_down_line(order, start, goal)), one_way_(course_number(order.course) < kLots), start_gate_(start),
      goal_gate_(goal), start_(line.place_of(line.number_of(start)))
{
    // 0x1B4A10
    goal = line.place_of(line.number_of(goal));
    length_ = between(start_, goal);
    const CoursePlace end = line.moved(goal, step() * kPastGoal);
    Real sum;
    for (CoursePlace at = start_, next = start_; down_ ? before(end, at) : before(at, end); next = line.moved(next, step() * kTableStep)) {
        sum += between(at, next);
        table_.push_back(sum);
        at = next;
    }
    if (table_.empty()) table_.push_back(kZero);
}

Real RaceLine::between(CoursePlace a, CoursePlace b) const
{
    if (before(b, a)) std::swap(a, b);
    a = line_->place_of(line_->number_of(a));
    Real sum;
    physics::Vec3 here = line_->point(a, Across::Centre);
    while (before(a, b)) {
        const CoursePlace last = a;
        a = line_->moved(a, 1);
        if (!before(last, a)) break; // the end of the line; the game would go on for ever
        const physics::Vec3 next = line_->point(a, Across::Centre), way = here - next;
        sum += physics::root(physics::dot(way, way));
        here = next;
    }
    return sum;
}

Real RaceLine::share(CoursePlace p, const physics::Vec3& at) const
{
    const auto beside = [&](CoursePlace q) {
        const physics::Vec3 a = line_->point(q, Across::EdgeA), road = line_->point(q, Across::EdgeB) - a;
        const Real d = physics::dot(road, at - a);
        return a + road * (d / physics::dot(road, road));
    };
    p = line_->place_of(line_->number_of(p));
    const physics::Vec3 here = beside(p), way = beside(line_->moved(p, 1)) - here;
    const Real d = physics::dot(way, at - here);
    return d / physics::dot(way, way);
}

Real RaceLine::gone(CoursePlace p, Real share) const
{
    CoursePlace low = start_, high = p;
    if (before(high, low)) std::swap(low, high);
    const int apart = line_->number_of(high) - line_->number_of(low), k = apart >> 3;
    // The table ends 40 segments past the goal. The game has zeros after it: a car out there is back at the start.
    Real sum = static_cast<std::size_t>(k) < table_.size() ? table_[static_cast<std::size_t>(k)] : kZero;
    sum += between(line_->place_of(line_->number_of(low) + kTableStep * k), high);
    if (down_) share = -share;
    const physics::Vec3 way = line_->point(line_->moved(p, 0), Across::Centre) - line_->point(line_->moved(p, 1), Across::Centre);
    sum = sum + physics::root(physics::dot(way, way)) * share;
    const bool too_early = down_ ? !before(p, start_) : before(p, start_);
    return too_early ? kZero : sum;
}

void RaceLine::put(RaceCar& car) const
{
    car.place = {};
    car.place.reach = (Real(180.0f) * car.car->spec.steer_top) / Real(kPi);
}

void RaceLine::follow(RaceCar& race_car) const
{
    const physics::Car& car = *race_car.car;
    const physics::Hull& hull = race_car.on->hull;
    CarPlace& p = race_car.place;
    p.last_kmh = p.kmh;
    p.kmh = Real(kKmh) * car.speed;
    p.last_turning = p.turning;
    for (std::size_t i = 0; i < 4; ++i)
        p.corner[i] = physics::transform({i < 2 ? hull.high.x : hull.low.x, kZero, i % 2 == 0 ? hull.high.z : hull.low.z}, car.frame);
    p.front = physics::transform({hull.high.x, kZero, kZero}, car.frame);
    p.rear = physics::transform({hull.low.x, kZero, kZero}, car.frame);
    p.moved = car.body.origin - p.origin;
    p.origin = car.body.origin;
    p.drift = car.drift;
    p.drift_angle = (Real(180.0f) * car.drift) / Real(kPi);
    p.turning = (Real(3.0f) * -car.body.spin.y) / Real(kPi);

    physics::Mat4 turned = physics::identity();
    physics::set_turn(turned, car.body.turn);
    const physics::Vec3 ahead = turned.row(0);
    const Real heading = ee::atan2(ahead.z, ahead.x), way = heading + p.drift;
    p.pointing_angle = (Real(180.0f) * heading) / Real(kPi);
    p.going_angle = within_half_turn((Real(180.0f) * way) / Real(kPi));
    p.going = {ee::cos(way), ahead.y, ee::sin(way)};
    p.pointing = {ee::cos(heading), ahead.y, ee::sin(heading)};

    const RoadTracker& under = race_car.on->footing.tracker[4];
    const CoursePlace at = under.line;
    const physics::Vec3 edge = flat(line_->point(at, Across::EdgeA)), centre = line_->point(at, Across::Centre);
    const physics::Vec3 road = flat(flat(line_->point(at, Across::EdgeB)) - edge);
    p.width = length_of(road);
    physics::Vec3 one = road;
    physics::normalize(one);
    p.from_edge = length_of(one * (physics::dot(road, flat(p.origin - edge)) / p.width));
    p.across = p.from_edge / p.width;
    const auto& areas = line_->areas();
    CoursePlace next{at.area, at.segment + 1};
    if (at.area >= 0 && at.area < static_cast<int>(areas.size())
        && next.segment >= static_cast<int>(areas[static_cast<std::size_t>(at.area)].segments.size()))
        next = {at.area + 1 < static_cast<int>(areas.size()) ? at.area + 1 : 0, 0};
    const physics::Vec3 on = flat(line_->point(next, Across::Centre) - centre);
    p.along = physics::dot(on, flat(p.origin - centre)) / length_of(on);

    p.road = flat(line_->point(line_->place_of(step() + line_->number_of(at)), Across::Centre) - centre);
    physics::normalize(p.road);
    p.centre_from_edge = length_of(flat(centre - edge));
    p.centre = p.centre_from_edge / p.width;

    p.last_number = p.number;
    p.number = line_->number_of(at);
    p.last_share = p.share;
    p.share = share(at, under.place);
    p.last_gone = p.gone;
    p.gone = gone(at, p.share);
    p.off_road = angle_between(car.body.velocity, p.road);

    const Real kmh = (Real(60.0f) * (Real(60.0f) * length_of(car.body.velocity))) / Real(1000.0f);
    const bool back = Real(4.0f) < kmh && Real(race_car.wrong_way ? 90.0f : 125.0f) < ee::abs(p.off_road);
    if (!one_way_) {
        race_car.wrong_way = false;
    } else {
        if (back != race_car.wrong_way) ++race_car.turning_back_;
        if (race_car.turning_back_ >= 30) {
            race_car.turning_back_ = 0;
            race_car.wrong_way = !race_car.wrong_way;
        }
    }
}

} // namespace txrd2r
