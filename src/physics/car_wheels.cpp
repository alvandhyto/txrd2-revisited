// Where the wheels are, the ground below them, the springs, and which way the wheels point (docs/specs/physics.md §5.1).
#include "base/ee_math.hpp"
#include "physics/car.hpp"

#include <utility>

namespace txrd2r::physics {

namespace {

constexpr Real kHalfTurnUp = 1.57079637f;

Mat4 frame_of(const Vec3& x, const Vec3& y, const Vec3& z)
{
    Mat4 m = identity();
    m.set_row(0, x);
    m.set_row(1, y);
    m.set_row(2, z);
    return m;
}

Vec3 middle(const Vec3& a, const Vec3& b) { return (a + b) * 0.5f; }

} // namespace

const Surface* Car::surface_under(int i) const
{
    const auto w = static_cast<std::size_t>(i);
    return surfaces[w / 2][wheel[w].surface % 32];
}

void Car::read_body()
{
    for (int i = 0; i < 3; ++i)
        axes[static_cast<std::size_t>(i)] = body.origin_frame.row(i);
    speed = body.speed;
    spin = body.spin;
    frame = body.origin_frame;
    for (std::size_t i = 0; i < 4; ++i) {
        Wheel& w = wheel[i];
        const WheelPlace& p = spec.wheel[i];
        w.side = p.side;
        w.mount = transform({p.at.x, p.at.y, p.side}, frame);
        w.hub = transform({p.at.x, p.at.y + w.travel, p.side}, frame);
    }
    for (std::size_t i = 0; i < 2; ++i) {
        const Wheel &a = wheel[2 * i], &b = wheel[2 * i + 1];
        axle[i].width = a.side - b.side;
        axle[i].mount = middle(a.mount, b.mount);
    }
}

Real Car::slide_speed(std::size_t wheel_index) const
{
    const Wheel& w = wheel[wheel_index];
    const Vec3 v = body.velocity_at(w.mount);
    const Vec3 slide{dot(v, w.heading) - w.spin * spec.axle[wheel_index / 2].radius, 0.0f, dot(v, w.across)};
    return length(slide);
}

void Car::probe_ground()
{
    up = {};
    for (int i = 0; i < 4; ++i) {
        Wheel& w = wheel[static_cast<std::size_t>(i)];
        const Ground g = probe(w.hub, w.hint);
        w.gap = g.gap;
        w.normal = g.normal;
        w.surface = g.surface;
        w.hint = g.hint;
        if (const Surface* s = surface_under(i))
            w.gap += s->height;
        w.contact = w.mount;
        w.contact.y -= w.gap;
        up += w.normal;
    }
    axle[0].contact = middle(wheel[0].contact, wheel[1].contact);
    axle[1].contact = middle(wheel[2].contact, wheel[3].contact);

    normalize(up);
    forward = cross(up, axes[2]);
    normalize(forward);
    side = cross(forward, up);
    normalize(side);
    road = frame_of(forward, up, side);

    // The car's own slip angle, brought in over the first 10 m²/s².
    const Vec3 v = body.velocity;
    const Real most = 10.0f;
    Real energy = dot(v, v);
    if (!(energy <= most))
        energy = most;
    const Real along = ee::abs(dot(v, forward)), aside = dot(v, side);
    const Real angle = ee::abs(aside) < Real(0.300000012f) * along ? aside / along : ee::atan2(aside, along);
    drift = (-energy / most) * angle;

    yaw = dot(spin, up);
    for (Axle& a : axle)
        a.velocity = body.velocity_at(a.mount);
    local_velocity = rotate_back(v, road);
    lean = dot(cross(up, axes[1]), forward);
}

Real Car::bump_under(int i, const Vec3& place) const
{
    const Surface* s = surface_under(i);
    if (!s || s->bump <= Real(0.0f))
        return 0.0f;
    const Real a = place.x / Real(0.341296911f), b = place.z / Real(0.584795296f), turn = 6.28318548f;
    const Real u = a - ee::floor(a), v = b - ee::floor(b);
    return -(((Real(1.0f) + ee::sin(turn * v + turn * u)) / Real(2.0f)) * s->bump);
}

void Car::suspend()
{
    wheels_down = 0;
    for (std::size_t i = 0; i < 4; ++i) {
        order[i] = static_cast<int>(i);
        wheel[i].last_travel = wheel[i].travel;
    }
    // The least loaded wheel first.
    for (std::size_t from = 0; from < 3; ++from)
        for (std::size_t k = 3; k > from; --k) {
            const auto load = [this](int w) { return wheel[static_cast<std::size_t>(w)].load; };
            if (!(load(order[k - 1]) <= load(order[k])))
                std::swap(order[k - 1], order[k]);
        }
    for (const int i : order)
        suspend_wheel(i);
    for (std::size_t i = 0; i < 4; ++i)
        force[i] += up * wheel[i].push;
}

void Car::suspend_wheel(int i)
{
    Wheel& w = wheel[static_cast<std::size_t>(i)];
    const AxleSpec& s = spec.axle[static_cast<std::size_t>(i / 2)];
    const Real gap = -w.gap - bump_under(i, w.mount);
    const Vec3 v = body.velocity_at(w.mount);
    Real closing = dot({-v.x, -v.y, -v.z}, road.row(1));
    Real push = press_spring(i, gap, closing);
    push = s.load + push;
    w.closing = -closing;
    const Real zero = 0.0f;
    w.grounded = true;
    if (w.travel < s.travel_min) {
        w.travel = s.travel_min;
        push = zero;
    }
    if (push <= zero) {
        w.grounded = false;
        push = zero;
    } else {
        ++wheels_down;
    }
    w.push = push;
}

// Presses one spring by `gap` and works out, in the small steps, what comes back. Returns the force on the body.
Real Car::press_spring(int i, Real gap, Real& closing)
{
    Wheel& w = wheel[static_cast<std::size_t>(i)];
    const AxleSpec& s = spec.axle[static_cast<std::size_t>(i / 2)];
    const Wheel& other = wheel[static_cast<std::size_t>(i ^ 1)];
    const Real zero = 0.0f;
    const Real travel = w.travel, roll = Real(0.5f) * (other.last_travel - w.last_travel);
    const Real stretch = Real(9.80000019f) * s.corner_mass / s.spring + travel;
    const Real rise = (stretch * s.spring - s.anti_roll * roll) * dt / s.damper_out; // as far as it opens by itself
    Real x = travel + gap, damping;
    if (gap <= zero) {
        if (zero < rise && gap < -rise) {
            w.travel = travel - rise;
            return -s.load;
        }
        damping = s.damper_out * gap;
    } else {
        damping = s.damper_in * gap;
    }
    const Real mass = s.corner_mass, before = closing;
    Real now = closing, momentum = closing * mass - damping;
    for (std::uint32_t n = 0; n < small_steps; ++n) {
        const Real soft = Real(0.800000012f) * s.travel_max;
        Real pull = zero - s.spring * x;
        if (!(x < soft)) // the last fifth is a bump stop, twenty times as hard
            pull = pull - Real(20.0f) * (s.spring * (x - soft));
        pull = pull - (now <= zero ? s.damper_out : s.damper_in) * now;
        momentum = momentum + pull * small_dt;
        now = momentum * s.one_over_mass;
        x = x + now * small_dt;
        closing = now;
    }
    w.travel = x;
    return mass * -(closing - before) / dt;
}

void Car::turn_to(Real target, Real seconds)
{
    easy_steering = true;
    const Real zero = 0.0f, one = 1.0f;
    // Coming back is quicker: when the wheels stand to the other side of where the car slides.
    const Real held_against = steer - drift;
    Real by = target - in.steer;
    if (by <= zero) {
        const Real most = -((held_against < zero ? spec.steer_return : spec.steer_rate) * seconds);
        if (by < most)
            by = most;
    } else {
        const Real most = (held_against <= zero ? spec.steer_rate : spec.steer_return) * seconds;
        if (!(by <= most))
            by = most;
    }
    const Real now = in.steer + by;
    in.steer = now < -one ? -one : one < now ? one : now;
}

void Car::turn_straight_to(Real target)
{
    easy_steering = false;
    const Real one = 1.0f;
    const Real held = target < -one ? -one : one < target ? one : target;
    in.steer = ee::sin(held * spec.steer_top) / ee::sin(spec.steer_top);
}

void Car::press_reverse(bool down, Real seconds)
{
    const Real one = 1.0f;
    const Real now = down ? in.reverse + spec.pedal_rate * seconds : Real(0.0f);
    in.reverse = now <= one ? now : one;
}

void Car::steer_wheels()
{
    last_steer = steer;
    const Real top = spec.steer_top, zero = 0.0f;
    Real reach = top;
    Real over = ee::abs(speed) - Real(1.29999995f);
    if (over < zero)
        over = zero;
    if (easy_steering)
        reach = spec.steer_speed * (top / (spec.steer_speed + over));
    if (reach < zero)
        reach = zero;
    else if (top < reach)
        reach = top;
    // The middle of the reach follows the car's slide and turn, so that the wheels can be held against it.
    const Real turning = dot(body.origin_frame.row(1), body.spin);
    const Real wanted = drift * Real(0.600000024f) - turning * Real(0.400000006f);
    Real low = -reach, high = reach;
    if (wanted < low) {
        low = wanted;
        if (wanted < -kHalfTurnUp)
            low = -kHalfTurnUp;
    } else if (!(wanted <= high)) {
        high = wanted;
        if (!(wanted <= kHalfTurnUp))
            high = kHalfTurnUp;
    }
    steer = in.steer < zero ? high * -in.steer : low * in.steer;
    steer_low = low;
    steer_high = high;
    Real shown = steer;
    if (steer < -top)
        shown = -top;
    else if (top < steer)
        shown = top;
    steer_mean = (steer_mean + shown) * Real(0.5f);
    turn_wanted = steer * local_velocity.x / spec.wheelbase;
}

void Car::point_wheels()
{
    const auto point = [this](Wheel& w, Real angle) {
        const Real s = ee::sin(angle), c = ee::cos(angle);
        w.heading = forward * c + side * -s;
        w.across = forward * s + side * c;
    };
    // Arms that swing up turn the wheel a little, and so does a tyre pushed sideways.
    const auto toe_of = [this](std::size_t i, Real toe, Real by_arm, Real by_force) {
        Wheel& a = wheel[i];
        Wheel& b = wheel[i + 1];
        const Real left = by_arm * -ee::atan2(a.travel, a.side), right = by_arm * ee::atan2(b.travel, -b.side);
        a.toe = toe + (left + by_force * a.mean_side);
        b.toe = -toe + (right + by_force * b.mean_side);
    };
    toe_of(0, spec.axle[0].toe, 0.100000001f, 3.56189662e-06f);
    point(wheel[0], steer + wheel[0].toe);
    point(wheel[1], steer + wheel[1].toe);
    toe_of(2, spec.axle[1].toe, -0.100000001f, -1.78094831e-06f);
    point(wheel[2], wheel[2].toe);
    point(wheel[3], wheel[3].toe);
    for (std::size_t i = 0; i < 4; ++i) {
        Wheel& w = wheel[i];
        const AxleSpec& s = spec.axle[i / 2];
        w.last_speed_along = w.speed_along;
        w.velocity = body.velocity_at(w.contact);
        w.speed_along = dot(w.velocity, w.heading);
        w.speed_across = dot(w.velocity, w.across);
        if (i % 2 == 0)
            w.camber = s.camber - s.camber_gain * ee::atan2(w.travel, w.side);
        else
            w.camber = -s.camber + s.camber_gain * ee::atan2(w.travel, -w.side);
        w.camber_turn = turn_about({1.0f, 0.0f, 0.0f}, w.camber);
    }
}

void Car::turn_wheels()
{
    // A wheel turning faster than the eye follows is drawn turning slower.
    const Real most = 0.519999981f, over = 0.0320000015f, half = 3.14159274f, full = 6.28318548f;
    for (Wheel& w : wheel) {
        Real by = -w.spin * dt;
        if (!(by <= most))
            by = most + over * -by;
        else if (by < -most)
            by = over * -by - most;
        const Real sum = w.angle + by;
        const auto turns = static_cast<float>(static_cast<std::int32_t>((Real(0.159154937f) * sum).v));
        w.angle = sum - full * Real(turns);
        if (!(w.angle <= half))
            w.angle = w.angle - full;
        else if (w.angle < -half)
            w.angle = w.angle + full;
    }
}

void Car::set_upright()
{
    if (!(speed < Real(2.0f)) || !(dot(axes[1], up) < Real(-0.800000012f)))
        return;
    const Ground g = probe(body.position, body_hint);
    Mat4 m = identity();
    m.set_row(1, g.normal);
    Vec3 z = cross(g.normal, facing);
    normalize(z);
    m.set_row(2, z);
    Vec3 x = cross(z, z); // the original's slip: it means up × side, and gets a forward axis of nothing
    normalize(x);
    m.set_row(0, x);
    Vec3 place = body.position;
    place.y -= g.gap;
    body.set_centre(spec.centre);
    body.set_position(place);
    body.set_turn(turn_of(m));
    airborne = false;
}

} // namespace txrd2r::physics
