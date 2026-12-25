#include "game/rival_driver.hpp"

#include <algorithm>
#include <array>
#include <optional>

#include "base/ee_math.hpp"
#include "physics/car.hpp"

namespace txrd2r {

namespace {

using physics::Real;

const Real kZero = 0.0f, kHalf = 0.5f, kOne = 1.0f, kTenth = 0.100000001f;
constexpr float kKmh = 3.5999999f, kDegrees = 57.2957802f;
constexpr int kStraight = 3;

Real within(Real v, Real low, Real high) { return v < low ? low : high < v ? high : v; }
void hold_pedals(DrivingControls& c)
{
    c.throttle = within(c.throttle, kZero, kOne);
    c.brake = within(c.brake, kZero, kOne);
}
void hold_all(DrivingControls& c)
{
    hold_pedals(c);
    c.steer = within(c.steer, Real(-1.0f), kOne);
    c.side_brake = within(c.side_brake, kZero, kOne);
}
void press(DrivingControls& c, DrivingControls::Bit b) { c.buttons = static_cast<u16>(c.buttons | b); }

// Past the pack of a byte a value, as every frame of driving. The steering then goes to the wheels as it is.
DrivingControls sent(const DrivingControls& c)
{
    DrivingControls out = DrivingControls::unpack(c.pack());
    out.direct = true;
    return out;
}

int half(int number) { return number / 2; }
Real number_as_real(int v) { return static_cast<float>(v); }

// Whether the ways p to q and a to b cross, looking from above.
bool cross(const physics::Vec3& p, const physics::Vec3& q, const physics::Vec3& a, const physics::Vec3& b)
{
    const Real low_x = p.x <= q.x ? p.x : q.x, low_z = p.z <= q.z ? p.z : q.z;
    const Real high_x = p.x < q.x ? q.x : p.x, high_z = p.z < q.z ? q.z : p.z;
    if ((a.x < low_x && b.x < low_x) || (a.z < low_z && b.z < low_z) || (high_x < a.x && high_x < b.x)
        || (high_z < a.z && high_z < b.z))
        return false;
    const auto from_way = [&](const physics::Vec3& v) { return (p.z - q.z) * (p.x - v.x) + (p.x - q.x) * (v.z - p.z); };
    const auto from_other = [&](const physics::Vec3& v) { return (a.z - b.z) * (a.x - v.x) + (a.x - b.x) * (v.z - a.z); };
    return from_way(a) * from_way(b) <= kZero && from_other(p) * from_other(q) <= kZero;
}

// The angle to a point as the car will need it a fifth of the way there. (0x1C6F70)
Real angle_to(const CarPlace& me, const physics::Vec3& point)
{
    const Real dx = point.x - me.origin.x, dz = point.z - me.origin.z;
    const Real far = ee::sqrt(dz * dz + dx * dx);
    if (far == kZero) return kZero;
    const Real speed = Real(10.0f) < me.kmh ? me.kmh : Real(10.0f);
    const Real time = (far / (speed / Real(kKmh))) * Real(0.200000003f), frames = 60.0f;
    const Real turn = frames * ((kHalf * time) * (me.turning - me.last_turning)) + frames * me.turning;
    const Real way = ee::atan2(dz / far, dx / far);
    return within_half_turn(Real(kDegrees) * way - within_half_turn(me.going_angle + time * turn));
}

// Whether `who` is in the light of the car `from`. (0x1C73A0)
bool in_front_of(const CarPlace& who, const CarPlace& from)
{
    physics::Vec3 way = who.origin - from.front, ahead = from.pointing;
    way.y = ahead.y = kZero;
    const physics::Vec3 flat = ahead;
    physics::normalize(ahead);
    const Real far = physics::dot(ahead, way);
    if (!(far < Real(50.0f)) || far <= kZero) return false;
    const Real angle = angle_between(flat, way);
    const Real widest = ee::atan2(Real(2.5f) * (kOne + (Real(2.0f) * far) / Real(50.0f)), far);
    return angle < Real(kDegrees) * widest;
}

// Whether `me` would touch the other car on its way towards `aim`. (0x1C6900)
bool in_the_way(const physics::Vec3& aim, const CarPlace& me, const CarPlace& other)
{
    static constexpr std::array<std::size_t, 4> order{0, 1, 3, 2}; // once round the car (0x3B3A70)
    const physics::Vec3 way = (aim - me.origin) * Real(100.0f);
    const physics::Vec3 end_1 = way + me.corner[1], end_0 = way + me.corner[0];
    for (std::size_t i = 0; i < 4; ++i) {
        const physics::Vec3 &a = other.corner[order[i]], &b = other.corner[order[(i + 1) % 4]];
        if (cross(me.corner[1], end_1, a, b) || cross(me.corner[0], end_0, a, b) || cross(me.origin, aim, a, b)) return true;
    }
    return false;
}

// Where the lines through p and q and through a and b meet; nothing when they never do.
std::optional<physics::Vec3> meeting(const physics::Vec3& p, const physics::Vec3& q, const physics::Vec3& a, const physics::Vec3& b)
{
    const auto rise = [](const physics::Vec3& s, const physics::Vec3& t) { return (s.z - t.z) / (s.x - t.x); };
    const auto drop = [](const physics::Vec3& s, const physics::Vec3& t) { return (t.x * s.z - s.x * t.z) / (s.x - t.x); };
    if (p.x == q.x) {
        if (a.x == b.x || p.z == q.z) return std::nullopt;
        return physics::Vec3{p.x, kZero, p.x * rise(a, b) - drop(a, b)};
    }
    if (a.x == b.x) {
        if (a.z == b.z) return std::nullopt;
        return physics::Vec3{a.x, kZero, a.x * rise(p, q) - drop(p, q)};
    }
    const Real first = rise(p, q), apart = first - rise(a, b);
    if (kZero == apart) return std::nullopt;
    const Real x = (drop(p, q) - drop(a, b)) / apart;
    return physics::Vec3{x, kZero, first * x - drop(p, q)};
}

} // namespace

RivalDriver::RivalDriver(const RaceLine& line, const RivalCourse* course, const RivalRace& race, u32 traits, int rival)
    : line_(&line), course_(course), race_(race), traits_(traits), lane_(rival == 69 ? kOn : kOff)
{
}

Real RivalDriver::throttle_for_nothing(const RaceCar& me) const
{
    const Real braking = me.car->spec.engine.braking;
    return braking / (kOne + braking);
}

int RivalDriver::find_section(int s, int number) const
{
    const int count = static_cast<int>(course_->sections.size());
    for (int i = 0; i < count; ++i) {
        const RivalSection& at = course_->sections[static_cast<std::size_t>(s)];
        if (number >= at.first && number <= at.last) break;
        s += number < at.first ? -1 : 1;
        if (s < 0) return 0;
        if (s >= count) return count - 1;
    }
    return s;
}

// The rival's own line, at every other segment and at least two metres from an edge.
physics::Vec3 RivalDriver::line_point(int number) const
{
    const int point = std::clamp(half(number), 0, static_cast<int>(course_->points.size()) - 1);
    const Real across = within(number_as_real(course_->points[static_cast<std::size_t>(point)].across) / Real(1000.0f), kZero, kOne);
    const CourseLine& line = line_->line();
    const CoursePlace at = line.place_of(2 * point);
    const physics::Vec3 a = line.point(at, Across::EdgeA), road = line.point(at, Across::EdgeB) - a;
    physics::Vec3 one = road;
    const Real margin = within(Real(2.0f) / physics::normalize(one), kZero, kHalf);
    return road * within(across, margin, kOne - margin) + a;
}

RivalDriver::Sight RivalDriver::look_at(const RaceCar& me, const RaceCar& other) const
{
    Sight s;
    const Real gone = me.place.gone, theirs = other.place.gone, all = line_->length();
    s.place = &other.place;
    s.gap = gone - theirs;
    if (gone == kZero) { // not past the start yet
        s.where = Where::Behind;
        s.gap = -5.0f;
    } else if (gone < all && !(theirs == kZero) && theirs < all) {
        s.flashes = other.passing && in_front_of(me.place, other.place);
        s.in_front = in_front_of(other.place, me.place);
        s.where = s.gap < kZero ? Where::Behind : race_.night && !other.lamps ? Where::None : Where::Ahead;
    }
    const Real near = 20.0f, close = 7.5f;
    if (s.where == Where::Behind) {
        s.where = Where::None;
        if (-s.gap < near)
            s.where = -s.gap < close ? Where::CloseBehind : !(me.place.kmh - other.place.kmh <= kZero) ? Where::Behind : Where::None;
    } else if (s.where == Where::Ahead) {
        s.where = Where::None;
        if (s.gap < near)
            s.where = s.gap < close ? Where::CloseAhead : !(other.place.kmh - me.place.kmh <= kZero) ? Where::Ahead : Where::None;
    }
    return s;
}

RivalDriver::Real RivalDriver::speed_factor(const RaceCar& me, Real hold) const
{
    const physics::Car& car = *me.car;
    const auto grip = [&](std::size_t w) { return car.axle[w / 2].grip * car.wheel[w].surface_grip; };
    const Real mean = (((grip(1) + grip(0)) + grip(2)) + grip(3)) * Real(0.25f);
    const Real held = ee::sqrt(mean * car.grip_factor) / hold;
    Real arms;
    for (const physics::Wheel& w : car.wheel) {
        const Real dz = car.body.position.z - w.contact.z, dx = car.body.position.x - w.contact.x;
        arms += ee::sqrt(dz * dz + dx * dx);
    }
    const Real steady = car.total_mass * (arms / car.body.inertia.y);
    return held * (Real(0.600000024f) + Real(0.400000006f) * (steady / Real(course_->steady)));
}

bool RivalDriver::wants_to_drift(const Sight& sight) const
{
    if (race_.cars == 2) {
        if (sight.where == Where::CloseBehind || sight.where == Where::CloseAhead) return false;
        if (sight.gap < Real(-10.0f)) return false;
        if (!has(kDriftsClose) && sight.gap < Real(5.0f)) return false;
    }
    const RivalSection& next = course_->beside(section_, line_->step());
    const bool straight = kind() == kStraight;
    if (straight && next.kind_seen(line_->down()) == kStraight) return false;
    return ee::abs(Real(straight ? next.radius : section().radius)) <= Real(50.0f);
}

RivalDriver::Now RivalDriver::judge(const RaceCar& me, const Sight& sight) const
{
    Now now;
    const CarPlace& place = me.place;
    const bool down = line_->down();
    now.share = line_->share(line_->line().place_of(place.number), place.origin);
    now.half_share = place.number % 2 != 0 ? kHalf + kHalf * now.share : kHalf * now.share;
    if (down) {
        now.half_share = kOne - now.half_share;
        now.share = kOne - now.share;
    }
    const RivalSection& here = section();
    if (kind() == kStraight)
        now.brakes_early = down ? here.first + 2 < place.number : place.number < here.last - 2;
    else
        now.brakes_early = here.middle < 0 || (down ? place.number < here.middle + 4 : here.middle - 4 < place.number);
    if (!(place.kmh <= Real(10.0f))) now.front_slip = kHalf * (me.car->wheel[0].slip_side + me.car->wheel[1].slip_side);
    now.drifts = !has(kNeverDrifts) && wants_to_drift(sight);

    const int point = std::clamp(half(place.number), 0, static_cast<int>(course_->points.size()) - 1);
    now.speed = speed_factor(me, number_as_real(course_->points[static_cast<std::size_t>(point)].hold) / Real(1000.0f));
    Real pace = race_.pace;
    if (sight.gap < Real(-15.0f) && !(kOne < pace)) pace = kOne;
    if (!(pace <= Real(0.00999999978f))) {
        now.speed *= pace;
        if (!(pace < kOne)) now.pace = pace;
    }
    now.pace *= Real(1.17647052f);
    now.speed *= sight.gap <= kOne ? Real(0.850000024f) : Real(0.800000012f);
    return now;
}

physics::Vec3 RivalDriver::aim_on_line(const RaceCar& me, const Now& now) const
{
    const int number = me.place.number, step = line_->step();
    if (number + 2 * step >= line_->line().segments() || number + 2 * step < 0) return {};
    const Real pair = 5.0f; // metres to a point
    const Real speed = me.place.kmh < Real(30.0f) ? Real(30.0f) : me.place.kmh;
    const Real far = Real(0.600000024f) * (speed / Real(kKmh)) + pair * now.half_share;
    const int points = static_cast<int>((far / pair).v);
    const Real rest = (far - pair * number_as_real(points)) / pair;
    const physics::Vec3 here = line_point(number + step * 2 * points), next = line_point(number + step * 2 * (points + 1));
    return here * (kOne - rest) + next * rest;
}

physics::Vec3 RivalDriver::aim_ahead(const RaceCar& me, const Now& now) const
{
    if (lane_ == kOn) return aim_on_line(me, now);
    const CourseLine& line = line_->line();
    const auto centre = [&](int segments) { return line.point(line.place_of(me.place.number + segments * line_->step()), Across::Centre); };
    if (section().kind != kStraight) return centre(3);
    const auto between = [&](int segments) { return centre(segments) * (kOne - now.half_share) + centre(segments + 1) * now.half_share; };
    return (between(3) - between(1)) + me.place.origin; // along the road from where it is
}

// Which side of the other car to go for.
int RivalDriver::pass(physics::Vec3& aim, const CarPlace& me, const Sight& sight)
{
    const CarPlace& other = *sight.place;
    const CoursePlace at = line_->line().place_of(other.number);
    const physics::Vec3 a = line_->line().point(at, Across::EdgeA), b = line_->line().point(at, Across::EdgeB);
    const physics::Vec3 road = b - a;
    const Real width = ee::sqrt(road.z * road.z + road.x * road.x), way_x = road.x / width, way_z = road.z / width;
    Real room_a = 10000.0f, room_b = 10000.0f;
    for (const physics::Vec3& corner : other.corner) {
        const auto far = [&](const physics::Vec3& edge) {
            const physics::Vec3 d = corner - edge;
            return ee::abs(way_z * d.z + way_x * d.x);
        };
        const Real from_b = far(b), from_a = far(a);
        if (!(room_b <= from_b)) room_b = from_b;
        if (!(room_a <= from_a)) room_a = from_a;
    }
    if (!(sight.gap <= Real(-3.0f)) || !in_the_way(aim, me, other)) clear_ = 30;
    else --clear_;
    if (clear_ >= 0) {
        on_b_ = on_a_ = 0;
        return 0;
    }

    bool at_a = side_ == 2;
    if (side_ < 2) { // it hasn't a side yet: the inside of the bend the other car is in, or where there is more room
        const int bend = course_->sections[static_cast<std::size_t>(other_section_)].kind;
        at_a = bend == kStraight ? !(room_a <= room_b) : bend == 1;
    }
    if (ee::abs(sight.gap) < Real(6.5f)) at_a = me.across <= other.across;
    const physics::Vec3 past_a{a.x + way_x * (kHalf * room_a), other.origin.y, a.z + way_z * (kHalf * room_a)};
    const physics::Vec3 past_b{b.x - way_x * (kHalf * room_b), other.origin.y, b.z - way_z * (kHalf * room_b)};
    const Real room = at_a ? room_a : room_b;
    const physics::Vec3& past = at_a ? past_a : past_b;
    const int side = at_a ? 2 : 3;
    if ((flags_ & kPassing) && !(room <= kHalf)) {
        aim = past;
        return side;
    }
    // The game looks only at the way along edge b, whichever side it is on.
    const bool free = !in_the_way(past_b, me, other);
    const auto go = [&](bool a_side) {
        aim = a_side ? past_a : past_b;
        (a_side ? on_a_ : on_b_) += 1;
        (a_side ? on_b_ : on_a_) = 0;
        return a_side ? 2 : 3;
    };
    if (!(room <= kOne) && free) return go(at_a);
    if ((at_a ? on_a_ : on_b_) < 30 && !(room <= kHalf)) return go(at_a);
    if (!at_a) {
        if (!(room_a <= kOne) && free) return go(true);
    } else if (!(room_b <= kOne) && free) {
        return go(false);
    }
    on_b_ = on_a_ = 0;
    aim = room_a <= room_b ? past_b : past_a;
    return side;
}

// The number of the first line across the road, of every so many from `first` to `last`, up to which the way from `from`
// to `to` meets an edge; −1 for none.
int RivalDriver::wall_ahead(const physics::Vec3& from, const physics::Vec3& to, int first, int last, physics::Vec3& meets) const
{
    if (last < first) std::swap(first, last);
    const CourseLine& line = line_->line();
    const auto edges = [&](int number) {
        const CoursePlace at = line.place_of(number);
        return std::array{line.point(at, Across::EdgeB), line.point(at, Across::EdgeA)};
    };
    // The newest of the two places on an edge goes where the older one was, so their order changes from line to line.
    std::array<std::array<physics::Vec3, 2>, 2> road{edges(first), {}};
    const int stride = std::max(1, (last - (first + 1)) / 2);
    std::size_t newest = 0;
    for (int number = first + 1; number <= last; number += stride) {
        newest ^= 1;
        road[newest] = edges(number);
        for (std::size_t e = 0; e < 2; ++e) {
            if (!cross(from, to, road[0][e], road[1][e])) continue;
            if (const auto at = meeting(from, to, road[0][e], road[1][e])) {
                meets = *at;
                return number;
            }
        }
    }
    return -1;
}

Real RivalDriver::dodge_walls(const RaceCar& me) const
{
    const CarPlace& p = me.place;
    const int step = line_->step(), first = p.number - 3 * step;
    const Real a_second = (Real(1000.0f) * p.kmh) / Real(3600.0f);
    const int last = p.number - 2 * step + step * (static_cast<int>((a_second / Real(2.5f)).v) + 4);
    physics::Vec3 way = p.going;
    physics::normalize(way);
    way = way * a_second;
    const auto far = [&](const physics::Vec3& corner) -> std::optional<Real> {
        physics::Vec3 at;
        if (wall_ahead(corner, way + corner, first, last, at) == -1) return std::nullopt;
        const Real dz = at.z - p.origin.z, dx = at.x - p.origin.x;
        return ee::sqrt(dz * dz + dx * dx);
    };
    const auto b_side = far(p.corner[0]), a_side = far(p.corner[1]);
    if (a_side && !(b_side && !(*a_side < *b_side))) return 0.00999999978f;
    return b_side ? Real(-0.00999999978f) : kZero;
}

Real RivalDriver::mean_speed(int number) const
{
    const int last = static_cast<int>(course_->points.size()) - 1;
    Real sum;
    for (int i = -4; i <= 4; i += 2) sum += number_as_real(course_->points[static_cast<std::size_t>(std::clamp(half(number + i), 0, last))].speed);
    return sum / Real(5.0f);
}

// Sets throttle and brake and returns the speed it aims at.
Real RivalDriver::pedals(DrivingControls& c, const RaceCar& me, const Now& now)
{
    const CarPlace& p = me.place;
    const physics::PhysicsSpec& spec = me.car->spec;
    const int step = line_->step();
    c.throttle = c.brake = kZero;
    const Real slowest = 10.0f;
    Real aimed = mean_speed(p.number + 2 * step) * now.half_share + mean_speed(p.number) * (kOne - now.half_share);
    if (aimed <= slowest) aimed = mean_speed(p.number + 4 * step);
    if (aimed <= slowest) aimed = slowest;
    aimed *= now.speed;
    Real most = aimed;
    const RivalSection& here = section();

    if (now.brakes_early && ee::abs(c.steer) < kTenth) { // is it time to brake for the next section?
        const int end = (line_->down() ? here.first : here.last) - 2 * step;
        const RivalSection& next = course_->beside(section_, step);
        Real corner = Real(0.899999976f) * (now.speed * mean_speed(end));
        const Real far = Real(2.5f) + ee::abs(Real(2.5f) * ((kOne - now.share) + number_as_real(p.number - end)));
        if (now.drifts) {
            corner += Real(10.0f);
        } else if (next.kind_seen(line_->down()) != kStraight) {
            const Real sharp = (ee::abs(Real(next.radius)) - Real(30.0f)) / Real(30.0f);
            corner *= within(Real(0.699999988f) + Real(0.300000012f) * sharp, kZero, kOne);
            most = corner;
        }
        if (!(far <= kZero)) {
            const Real grip = spec.axle[1].load * spec.brake_torque[1] + spec.axle[0].load * spec.brake_torque[0];
            const Real frames = far / ((p.kmh / Real(kKmh)) / Real(60.0f)), slowing = p.last_kmh - p.kmh;
            const Real slows = ee::abs(Real(1.5f) * grip) / me.car->total_mass;
            const Real needed = (Real(60.0f) * (((p.kmh - corner) / Real(kKmh)) / slows)) / kHalf;
            const bool brake = frames < needed && !(p.kmh <= Real(2.0f) + corner) && !(p.kmh <= most);
            if (!(far <= Real(20.0f))) {
                if (brake) {
                    if (last_.brake == kZero) c.brake = kHalf;
                    else if (slowing * frames < p.kmh - corner) c.brake = Real(0.166666701f) + last_.brake;
                    return corner;
                }
                most = 1000.0f;
            } else if (brake) {
                if (!(Real(2.5f) * number_as_real(here.last - here.first) <= Real(5.0f)) && last_.brake == kZero) c.brake = 0.200000003f;
                return corner;
            } else if (!(p.kmh <= corner)) {
                c.throttle = throttle_for_nothing(me);
                return corner;
            } else {
                most = 1000.0f;
            }
        }
    }
    const Real kmh = Real(kKmh) * me.car->speed;
    if (kOne + most < kmh) {
        c.throttle = last_.throttle - kTenth;
        c.brake = static_cast<float>(static_cast<double>(last_.brake.v) + 0.1);
    } else {
        c.throttle = Real(0.949999988f) * most < kmh ? throttle_for_nothing(me) : kTenth + last_.throttle;
        c.brake = last_.brake - kTenth;
    }
    hold_pedals(c);
    return aimed;
}

void RivalDriver::drift(DrivingControls& c, const RaceCar& me, const Now& now)
{
    constexpr u32 kEither = kDriftA | kDriftB;
    if (flags_ & kDriftDone) {
        flags_ &= ~kEither;
        return;
    }
    const physics::Car& car = *me.car;
    const Real slide = ee::abs(Real(kDegrees) * car.drift), kmh = Real(kKmh) * car.speed;
    if (slide < kOne && (flags_ & kEither)) flags_ |= kDriftDone;
    if (Real(1.10000002f) * now.aimed < kmh || (Real(0.899999976f) * now.aimed < kmh && (flags_ & kEither))) {
        const Real right = car.wheel[1].load + car.wheel[3].load, left = car.wheel[0].load + car.wheel[2].load;
        const auto throw_it = [&](Real outer, Real inner, Flag flag, Real way) {
            c.steer = c.steer * Real(3.0f);
            c.throttle = kZero;
            c.brake = kOne;
            if (!(Real(2.0f) * inner < outer) && !(Real(1.5f) * inner < outer && (flags_ & flag)) && slide <= Real(10.0f)) return;
            c.steer = way;
            c.side_brake = kOne;
            flags_ |= flag;
        };
        if (!(flags_ & kDriftB) && last_.steer < kZero && kind() == 1) throw_it(left, right, kDriftA, Real(-1.0f));
        if (!(flags_ & kDriftA) && !(last_.steer <= kZero) && kind() == 2) throw_it(right, left, kDriftB, kOne);
    } else if (flags_ & kEither) {
        flags_ |= kDriftDone;
    }
    c.side_brake = within(c.side_brake, last_.side_brake - kTenth, kOne + last_.side_brake);
}

// Turns a car that pushes over its front wheels in with the hand brake.
void RivalDriver::pull_side_brake(DrivingControls& c, const RaceCar& me) const
{
    if (me.layout != 0 && !(me.layout == 4 && !(me.car->axle[0].share <= Real(0.600000024f)))) return;
    if (!(c.throttle <= throttle_for_nothing(me))) return;
    const Real turn = 0.200000003f;
    if ((!(c.steer <= kZero) && !(me.place.turning <= turn)) || (c.steer < kZero && me.place.turning < -turn)) c.side_brake = kOne;
}

void RivalDriver::weave(DrivingControls& c, const CarPlace& place)
{
    if (flags_ & kWeavingToB) {
        if (!(place.across <= Real(0.400000006f))) {
            c.steer += kTenth;
        } else {
            c.steer -= kTenth;
            flags_ &= ~kWeavingToB;
        }
    } else if (place.across < Real(0.600000024f)) {
        c.steer -= kTenth;
    } else {
        c.steer += kTenth;
        flags_ |= kWeavingToB;
    }
}

// What the rival makes of the other car, and the help it gets.
void RivalDriver::behave(DrivingControls& c, RaceCar& me, const Sight& sight, Real pace, bool straight)
{
    const Real best = Real(1.29999995f) / (kOne / pace);
    Real torque = kOne, grip = pace;
    if (sight.flashes) flashed_ = 60;
    if (!(sight.gap <= Real(2.0f))) {
        stumble_ = flashes_ = 0;
        flags_ &= ~kFellBack;
    }
    if (sight.gap < Real(-2.0f) && !(flags_ & kFellBack)) {
        const int tenths = static_cast<int>((Real(10.0f) * (Real(kKmh) * me.car->speed)).v); // stands in for a throw of dice
        stumble_ = (tenths % 10 / 2 + 1) * 60;
        flags_ |= kFellBack;
    }
    if (sight.gap < Real(-70.0f)) flags_ |= kFarBack;
    if (!(sight.gap <= Real(-50.0f))) flags_ &= ~kFarBack;
    if ((flags_ & kFarBack) && !race_.even) {
        torque *= Real(1.29999995f);
        grip *= Real(1.29999995f);
    }
    if (flags_ & kPassing) torque *= Real(1.10000002f);
    if ((flags_ & kFellBack) && has(kPushes)) {
        const Real more = race_.even ? 1.04999995f : 1.20000005f;
        torque *= more;
        grip *= more;
    }
    if (stumble_ > 0 && has(kStumbles)) c.throttle *= Real(0.800000012f);
    if (has(kHidesInTheDark) && race_.night && (sight.gap < Real(-10.0f) ? me.lamps : !(sight.gap <= Real(2.0f)) && !me.lamps))
        press(c, DrivingControls::kLight);
    if (has(kWeaves) && !(sight.gap <= Real(10.0f)) && straight) weave(c, me.place);
    if (has(kBlocks) && (sight.where == Where::CloseBehind || sight.where == Where::CloseAhead)) {
        const Real close = kHalf + sight.gap, share = close <= kOne ? close : kOne;
        if (straight) c.steer += within((Real(2.0f) * (me.place.across - sight.place->across)) * share, -kHalf, kHalf);
    }
    if (sight.in_front && sight.gap < Real(-10.0f) && ((has(kFlashesThrice) && flashes_ < 3) || has(kFlashes)))
        press(c, DrivingControls::kPassing);
    if (flashed_ > 0) {
        if (has(kSpeedsUpWhenFlashed)) c.throttle *= Real(1.5f);
        if (has(kFleesWhenFlashed)) {
            c.throttle = kOne;
            torque *= Real(1.20000005f);
        }
        if (has(kLiftsWhenFlashed)) c.throttle *= Real(0.899999976f);
        if (has(kSlowsWhenFlashed)) c.throttle *= kHalf;
        if (has(kWeavesWhenFlashed) && straight) weave(c, me.place);
    }
    me.car->torque_factor = within(torque, kOne, Real(1.29999995f));
    const Real least = 0.800000012f;
    me.car->grip_factor = grip < least ? least : best < grip ? best : grip;
}

// Backs away from what has stopped it. True while it does.
bool RivalDriver::get_free(DrivingControls& c, const RaceCar& me)
{
    const CarPlace& p = me.place;
    if (!(flags_ & kStuck)) {
        const bool touched = me.touched_car || me.touched_wall;
        if (touched) flags_ |= kHasTouched;
        if (!touched || !(p.kmh < Real(10.0f))) {
            if (stuck_ > 0) --stuck_;
            return false;
        }
        stuck_ += 10;
        if (stuck_ < 51) return false;
        flags_ |= me.touched_car ? kStuckOnCar : p.across < kHalf ? kStuckAtA : kStuckAtB;
        freeing_ = 0;
    }
    bool over_the_middle = false;
    Real steer, off = 360.0f;
    if (flags_ & kStuckAtA) {
        over_the_middle = !(p.across < kHalf);
        steer = -1.0f;
    } else if (flags_ & kStuckAtB) {
        over_the_middle = p.across <= kHalf;
        steer = 1.0f;
    }
    if (line_->down()) steer = -steer;
    if (!(flags_ & kStuckOnCar)) off = ee::abs(angle_between(p.road, p.pointing));
    if (!(off < Real(20.0f)) && freeing_ < 61 && !over_the_middle) {
        press(c, DrivingControls::kBack);
        c.steer = steer;
        ++freeing_;
        return true;
    }
    if (Real(kKmh) * me.car->speed < Real(5.0f)) {
        flags_ &= ~kStuck;
        stuck_ = 0;
    }
    c.brake = c.side_brake = kOne;
    freeing_ = 180;
    return true;
}

void RivalDriver::mind_the_course(DrivingControls& c, const RaceCar& me) const
{
    const CourseLine& line = line_->line();
    const int number = me.place.number, step = line_->step();
    if (race_.direction == 0 && race_.course == 14 && line.number_of({2, 170}) < number) c.brake = kZero;
    if (race_.direction == 0 && race_.course == 17 && line.number_of({0, 520}) < number) c.brake = kZero;
    if (race_.course != 11) return;
    for (const CoursePlace p : {CoursePlace{3, 128}, CoursePlace{2, 190}}) {
        const int at = line.number_of(p), before = at - 15 * step, after = at + 5 * step;
        if (number <= std::min(before, after) || number >= std::max(before, after)) continue;
        if (!(me.place.kmh <= Real(150.0f))) c.throttle = throttle_for_nothing(me);
        return;
    }
}

void RivalDriver::race(DrivingControls& c, RaceCar& me, const RaceCar* other)
{
    const CarPlace& p = me.place;
    const CourseLine& line = line_->line();
    const int step = line_->step(), last_section = section_;
    section_ = find_section(section_, p.number);
    if (section_ != last_section) flags_ &= ~(kHasTouched | kDriftDone);
    Sight sight;
    if (other) {
        other_section_ = find_section(other_section_, other->place.number);
        sight = look_at(me, *other);
    }
    Now now = judge(me, sight);
    if (lane_ != kOn) now.drifts = false;
    else if (sight.gap < kZero && !(sight.gap <= Real(-30.0f))) now.speed *= Real(0.850000024f);
    if (race_.course == 11 && section_ == 94 && race_.direction == 0) now.speed *= Real(0.899999976f);

    if (lane_ != kOn) { // it takes to its line once that is under it
        if (last_section != section_ && last_section != 0) lane_ = kReturning;
        if (me.touched_car || me.touched_wall) {
            lane_ = kOn;
        } else {
            const int first = line_->down() ? p.number - 2 : p.number;
            const physics::Vec3 at = line_point(first + 2) * now.half_share + line_point(first) * (kOne - now.half_share);
            const Real dz = at.z - p.origin.z, dx = at.x - p.origin.x;
            if (dz * dz + dx * dx < Real(0.25f)) lane_ = kOn;
        }
    }

    physics::Vec3 aim = aim_ahead(me, now);
    const bool nowhere = lane_ == kOn && (p.number + 2 * step >= line.segments() || p.number + 2 * step < 0);
    Real angle = nowhere ? kZero : angle_to(p, aim);
    if (!(flags_ & kHasTouched) && aimed_) { // the point it aims at moves no faster than the car, or nearly
        const Real most = Real(1.20000005f) * (((Real(kKmh) * me.car->speed) / Real(kKmh)) / Real(60.0f));
        physics::Vec3 way = aim - aim_;
        if (!(physics::normalize(way) <= most)) {
            aim = aim_ + way * most;
            angle = angle_to(p, aim);
        }
    }
    aim_ = aim;
    aimed_ = true;

    if (race_.cars == 2) {
        if ((!(sight.gap <= Real(5.0f)) || sight.gap < Real(-10.0f)) && pass_hold_ <= 0) flags_ &= ~kPassing;
        const bool close_behind = (sight.where == Where::Behind || sight.where == Where::CloseBehind)
                                  && !(sight.gap <= Real(-10.0f)) && sight.gap < Real(-1.0f);
        if (!close_behind) flags_ &= kPassing; // and forgets the rest
        if (!close_behind && flags_ == 0) {
            on_b_ = on_a_ = clear_ = side_ = 0;
        } else {
            side_ = pass(aim, p, sight);
            flags_ |= kPassing;
            if (pass_hold_ == 0) pass_hold_ = 30;
            angle = angle_to(p, aim);
        }
    }
    if (!(race_.kind == 4 && !now.drifts) && (!(sight.gap <= Real(5.0f)) || race_.cars == 1 || now.drifts)) {
        const Real dodge = dodge_walls(me);
        dodge_ = dodge == kZero ? kZero : dodge_ * dodge < kZero ? dodge : dodge_ + dodge;
        now.dodge = dodge_;
        if (!(dodge_ == kZero)) now.speed *= Real(0.899999976f);
    }

    // It steers less when the front wheels slide already.
    if (now.front_slip == kZero || lane_ != kOn) gain_ = 0.400000006f;
    else gain_ = ee::abs(now.front_slip) <= Real(0.300000012f) ? gain_ + kTenth : gain_ - kTenth;
    gain_ = within(gain_, kTenth, Real(2.0f));
    c.steer = gain_ * (angle / p.reach);
    now.aimed = pedals(c, me, now);
    c.throttle = within(c.throttle, kZero, kOne);
    if (lane_ == kOff && !now.brakes_early) {
        c.throttle = kOne;
        c.brake = c.side_brake = kZero;
    }
    if (lane_ == kOn) c.steer += now.dodge;
    if (now.drifts) drift(c, me, now);
    else pull_side_brake(c, me);
    if (lane_ == kOn) behave(c, me, sight, now.pace, kind() == kStraight && c.brake == kZero);
    if (!(now.dodge <= Real(0.200000003f))) {
        c.side_brake = kOne;
        c.throttle = kZero;
    }
    if (!(flags_ & kHasTouched)) { // within an eighth of a turn of the road it doesn't steer out of a bend
        const physics::Vec3 road = line.point(line.place_of(p.number + step), Across::Centre) - line.point(line.place_of(p.number), Across::Centre);
        const auto flat = [](const physics::Vec3& v) { return ee::sqrt(v.z * v.z + v.x * v.x); };
        const Real along = (road.z * p.going.z + road.x * p.going.x) / (flat(road) * flat(p.going));
        if (!(along <= ee::cos(0.785398185f)) && (kind() == 1 || kind() == 2)) {
            const Real back = 0.0500000007f;
            c.steer = kind() == 2 ? within(c.steer, -back, kOne) : within(c.steer, Real(-1.0f), back);
            if (!now.drifts) c.brake = kZero;
        }
    }
    mind_the_course(c, me);
    if (!me.car->wheel[2].grounded && !me.car->wheel[3].grounded) c.steer = kZero;
}

void RivalDriver::keep_off_edges(DrivingControls& c, const CarPlace& p) const
{
    const Real across = within(p.across, kZero, kOne), off_middle = across - kHalf;
    const Real from_edge = p.width * (kHalf < across ? kOne - across : across), outward = c.steer * off_middle;
    if (!(line_->down() ? outward < kZero : !(outward <= kZero)) || !(from_edge < Real(3.0f))) return;
    c.steer = from_edge < Real(2.0f) ? kZero : c.steer * (from_edge - Real(2.0f));
}

DrivingControls RivalDriver::drive(RaceCar& me, const RaceCar* other)
{
    DrivingControls c;
    const CarPlace& p = me.place;
    if (get_free(c, me)) {
    } else if (course_) {
        race(c, me, other);
    } else { // 0x1C3680
        const CourseLine& line = line_->line();
        const physics::Vec3 aim = line.point(line.place_of(p.number + 4 * line_->step()), Across::Centre);
        c.steer = Real(0.400000006f) * (angle_to(p, aim) / p.reach);
        c.throttle = Real(kKmh) * me.car->speed <= Real(50.0f) ? kOne : throttle_for_nothing(me);
    }
    if (c.has(DrivingControls::kPassing)) { // once a second at most
        if (flash_wait_ > 0) {
            c.buttons = static_cast<u16>(c.buttons & ~DrivingControls::kPassing);
        } else {
            flash_wait_ = 60;
            ++flashes_;
        }
    }
    if (!(flags_ & kHasTouched) && !c.has(DrivingControls::kBack)) keep_off_edges(c, p);
    if (!(me.car->in.brake <= kHalf)) press(c, DrivingControls::kBrake);
    hold_all(c);
    last_ = c;
    for (int* timer : {&pass_hold_, &stumble_, &flashed_, &flash_wait_})
        if (*timer > 0) --*timer;
    return sent(c);
}

DrivingControls RivalDriver::before_start(const RaceCar& me)
{
    DrivingControls c;
    const Real rpm = me.car->rpm_mean, revs = rpm / me.car->spec.engine.limit_rpm;
    if (has(kLaunchBurst)) { // up to nine tenths, then off until they have fallen far enough
        static constexpr std::array<float, 6> kFall{0.699999988f, 0.699999988f, 0.699999988f, 0.600000024f, 0.600000024f, 0.5f};
        if (flags_ & kRevving) {
            if (revs < Real(kFall[static_cast<u32>(rpm.v) % kFall.size()])) flags_ &= ~kRevving;
        } else {
            c.throttle = kOne;
            if (!(revs <= Real(0.899999976f))) flags_ |= kRevving;
        }
    } else if (has(kLaunchHold)) {
        const double r = static_cast<double>(revs.v);
        c.throttle = last_.throttle;
        if (r > 0.9009999761581421) c.throttle -= Real(0.0500000007f);
        else if (r > 0.900499976158142) c.throttle -= Real(0.00499999989f);
        else if (r >= 0.8899999761581421) {}
        else if (r >= 0.8799999761581421) c.throttle += Real(0.00499999989f);
        else c.throttle = 0.699999988f;
    } else if (waited_++ > 150) {
        c.throttle = kOne;
    }
    hold_all(c);
    last_.throttle = c.throttle;
    return DrivingControls::unpack(c.pack()); // the steering as a pad's, but there is none
}

DrivingControls RivalDriver::after_goal(const RaceCar& me) const
{
    DrivingControls c;
    const CourseLine& line = line_->line();
    const physics::Vec3 aim = line.point(line.place_of(race_.course == 8 ? 0 : me.place.number + 5 * line_->step()), Across::Centre);
    const Real fast = within((me.place.kmh - Real(10.0f)) / Real(50.0f), kZero, kOne);
    c.brake = c.side_brake = kOne;
    c.steer = (Real(0.400000006f) * fast) * (angle_to(me.place, aim) / me.place.reach);
    if (!(me.car->in.brake <= kHalf)) press(c, DrivingControls::kBrake);
    hold_all(c);
    return sent(c);
}

} // namespace txrd2r
