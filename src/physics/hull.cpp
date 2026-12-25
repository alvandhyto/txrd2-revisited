#include "physics/hull.hpp"

#include "base/ee_math.hpp"

namespace txrd2r::physics {

namespace {

constexpr float kZero = 0.0f, kOne = 1.0f, kHalf = 0.5f;

// One over how much a push of one along `way` at `point` changes the speed there.
Real weight_at(const RigidBody& body, const Vec3& point, const Vec3& way)
{
    const Vec3 arm = point - body.position;
    return Real(kOne) / (body.inverse_mass + dot(cross(rotate(cross(arm, way), body.world_inverse_inertia), arm), way));
}

// The push that stops the body going against `way` at `point`; 0 when it isn't. (0x16EF50)
Real stopping_push(const RigidBody& body, const Vec3& point, const Vec3& way, Real& weight)
{
    const Real closing = -dot(body.velocity_at(point), way);
    if (closing < Real(kZero)) return kZero;
    weight = weight_at(body, point, way);
    return closing * weight;
}

// What rubs along the surface, against the speed there. (0x16EB00)
Vec3 rub(const RigidBody& body, const Vec3& point, const Vec3& normal, Real push, Real friction, Real& weight)
{
    const Vec3 speed = body.velocity_at(point);
    if (Real(kZero) == dot(speed, speed)) return {};
    Vec3 along = cross(normal, cross(normal, speed)); // against the speed
    if (dot(along, along) <= Real(0.00999999978f)) return {};
    normalize(along);
    Real most = push * friction;
    const Real closing = -dot(body.velocity_at(point), along);
    Real stop = kZero;
    if (!(closing < Real(kZero))) {
        weight = weight_at(body, point, along);
        stop = closing * weight;
    }
    if (!(most <= stop)) most = stop;
    return along * most;
}

// A body that hardly moves gets the push that keeps it from sinking in over a frame. (0x16EA10)
Real resting_push(const RigidBody& body, const Vec3& point, const Vec3& normal, const Vec3& pull, Real weight)
{
    const Real frame = 0.0166666675f;
    const Real speed = dot(body.velocity_at(point), normal), against = dot(pull, normal);
    const Real slow = root(Real(2.0f) * against * (frame * (against * frame)));
    return speed < Real(kZero) || !(speed <= slow) ? Real(kZero) : slow * weight;
}

} // namespace

Box::Box(const Vec3& low, const Vec3& high) : centre((low + high) * kHalf), half((high - low) * kHalf)
{
    inverse_half = {Real(kOne) / half.x, Real(kOne) / half.y, Real(kOne) / half.z};
    for (std::size_t i = 0; i < corner.size(); ++i)
        corner[i] = {i & 1 ? low.x : high.x, i & 2 ? low.y : high.y, i & 4 ? low.z : high.z};
}

Box Box::placed(const Mat4& at) const
{
    Box b;
    b.half = half;
    b.inverse_half = inverse_half;
    b.centre = transform(centre, at);
    for (std::size_t i = 0; i < corner.size(); ++i)
        b.corner[i] = transform(corner[i], at);
    const std::array<Real, 3> reach{half.x, half.y, half.z};
    for (std::size_t i = 0; i < 3; ++i) {
        Side& high = b.side[i];
        high.normal = at.row(static_cast<int>(i));
        high.at = dot(high.normal, b.corner[0]);
        b.side[i + 3] = {high.normal * Real(-1.0f), Real(2.0f) * reach[i] - high.at};
    }
    return b;
}

void Box::move(const Vec3& by)
{
    for (Vec3& c : corner)
        c += by;
    for (Side& s : side)
        s.at += dot(s.normal, by);
    centre += by;
}

void Hull::place(const RigidBody& body)
{
    before = now = Box(low, high).placed(body.origin_frame);
    touches.clear();
    placed = true;
}

void Hull::advance(const RigidBody& body, Real lift)
{
    before = now;
    now = Box({low.x, low.y + lift, low.z}, high).placed(body.origin_frame);
    touches.clear();
}

void Hull::answer(RigidBody& body, const std::vector<Contact>& contacts)
{
    std::vector<Contact> each;
    const Contact* deepest = nullptr;
    Real depth = 0.00999999978f;
    for (const Contact& c : contacts) { // 0x1583C0
        if (depth < c.depth) {
            depth = c.depth;
            deepest = &c;
        }
        bool known = false;
        for (Contact& e : each)
            if (e.id == c.id) {
                e.point = (e.point + c.point) * kHalf;
                known = true;
                break;
            }
        if (!known) each.push_back(c);
    }
    if (deepest) {
        const Vec3 out = deepest->normal * depth;
        body.set_position(body.position + out);
        now.move(out);
        shifted += out;
    }

    const Real loss = ee::pow(0.850000024f, body.speed);
    for (Contact& c : each) {
        if (!c.post) c.point.y = body.position.y;
        Real weight;
        const Real blow = stopping_push(body, c.point, c.normal, weight);
        if (blow <= Real(kZero)) continue;
        const Real push = blow * (Real(kOne) + Real(kHalf) * (Real(0.100000001f) + Real(kZero))); // the wall adds no bounce
        Vec3 stop = c.normal * push;
        const Vec3 turning = stop * ((c.post ? Real(kZero) : Real(kOne)) * loss);
        const Real rough = friction + (c.post || own_friction ? Real(kZero) : Real(kHalf));
        if (!(rough <= Real(kZero))) {
            const Vec3 r = rub(body, c.point, c.normal, push, rough, weight);
            stop = c.post ? stop - r : stop + r; // it turns nothing
        }
        body.force += stop;
        body.twist(turning, c.point);
        body.take_in_forces(kOne);
        if (deepest) {
            const Real rest = resting_push(body, c.point, c.normal, c.normal * Real(-9.80000019f), weight);
            if (!(Real(kZero) == rest)) {
                body.push(c.normal * rest, c.point);
                body.take_in_forces(kOne);
            }
        }
        keep({c.post ? Touch::Of::Post : Touch::Of::Wall, c.point, c.normal, blow});
    }
}

void Hull::keep(const Touch& touch)
{
    if (touch_room && (*touch_room)-- <= 0) return;
    touches.insert(touches.begin(), touch);
}

void Hull::take_pushes(RigidBody& body)
{
    placed = false;
    if (touches.empty() || pushes == 0) return;
    body.force += push;
    body.torque += turning * (Real(kOne) / Real(static_cast<float>(pushes))) * Real(0.200000003f);
    body.take_in_forces(kOne);
    push = turning = {};
    pushes = 0;
}

} // namespace txrd2r::physics
