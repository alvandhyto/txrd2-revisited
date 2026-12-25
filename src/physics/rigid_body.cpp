#include "physics/rigid_body.hpp"

namespace txrd2r::physics {

RigidBody::RigidBody()
{
    set_gravity(gravity);
    set_inertia(inertia);
    set_position({});
    set_turn({});
}

void RigidBody::set_mass(Real kg)
{
    mass = kg;
    inverse_mass = fixed ? Real(0.0f) : Real(1.0f) / kg;
    weight = gravity * mass;
}

void RigidBody::set_gravity(const Vec3& acceleration)
{
    gravity = acceleration;
    weight = gravity * mass;
}

void RigidBody::set_inertia(const Vec3& about_axes)
{
    const Real one = 1.0f;
    inertia = about_axes;
    inverse_inertia = {one / inertia.x, one / inertia.y, one / inertia.z};
    refresh_axes();
}

void RigidBody::set_centre(const Vec3& in_model)
{
    centre = in_model;
    centre_frame.set_row(3, origin + rotate(centre, centre_frame));
    position = centre_frame.row(3);
}

void RigidBody::set_position(const Vec3& of_centre)
{
    centre_frame.set_row(3, of_centre);
    refresh_places();
}

void RigidBody::set_origin(const Vec3& of_model)
{
    origin = of_model;
    origin_frame.set_row(3, origin);
    position = of_model + rotate(centre, centre_frame);
    centre_frame.set_row(3, position);
}

void RigidBody::set_turn(const Quat& q)
{
    turn = q;
    normalize(turn);
    refresh_axes();
    refresh_places();
}

void RigidBody::set_velocity(const Vec3& v)
{
    momentum = v * mass;
    speed_from_momentum();
}

void RigidBody::set_spin(const Vec3& v)
{
    angular_momentum = rotate(scaled(inertia, rotate_back(v, centre_frame)), centre_frame);
    spin_from_momentum();
}

Vec3 RigidBody::velocity_at(const Vec3& world_point) const
{
    return velocity + cross(spin, world_point - position);
}

void RigidBody::twist(const Vec3& force_at, const Vec3& world_point)
{
    torque += cross(world_point - position, force_at);
}

void RigidBody::push(const Vec3& force_at, const Vec3& world_point)
{
    twist(force_at, world_point);
    force += force_at;
}

void RigidBody::step(Real seconds)
{
    if (fixed)
        return;
    const Real zero = 0.0f, one = 1.0f;
    angular_momentum += torque * seconds;
    if (spin_drag > zero)
        angular_momentum *= one - spin_drag * seconds;
    torque = {};
    spin_from_momentum();
    const Real rate = length(spin);
    if (rate > zero)
        set_turn(turn_about(spin * (one / rate), rate * seconds) * turn);
    force += weight;
    momentum += force * seconds;
    if (drag > zero)
        momentum *= one - drag * seconds;
    force = {};
    speed_from_momentum();
    centre_frame.set_row(3, centre_frame.row(3) + velocity * seconds);
    refresh_places();
}

void RigidBody::take_in_forces(Real seconds)
{
    if (fixed)
        return;
    angular_momentum += torque * seconds;
    torque = {};
    spin_from_momentum();
    momentum += force * seconds;
    force = {};
    speed_from_momentum();
}

void RigidBody::refresh_axes()
{
    physics::set_turn(centre_frame, turn);
    Mat4 axes = identity(), back = identity(), resistance = identity();
    for (int i = 0; i < 3; ++i) {
        const Vec3 row = centre_frame.row(i);
        origin_frame.set_row(i, row);
        axes.set_row(i, row);
        const auto c = static_cast<std::size_t>(i);
        back.m[0][c] = row.x;
        back.m[1][c] = row.y;
        back.m[2][c] = row.z;
    }
    resistance.m[0][0] = inverse_inertia.x;
    resistance.m[1][1] = inverse_inertia.y;
    resistance.m[2][2] = inverse_inertia.z;
    world_inverse_inertia = back * (resistance * axes);
}

void RigidBody::refresh_places()
{
    position = centre_frame.row(3);
    origin = position - rotate(centre, centre_frame);
    origin_frame.set_row(3, origin);
}

void RigidBody::speed_from_momentum()
{
    velocity = momentum * inverse_mass;
    speed = length(velocity);
    heading = velocity * (Real(1.0f) / speed);
    if (speed <= top_speed)
        return;
    velocity = heading * top_speed;
    momentum = velocity * mass;
    speed = top_speed;
}

void RigidBody::spin_from_momentum()
{
    spin = rotate(angular_momentum, world_inverse_inertia);
    const Real squared = dot(spin, spin);
    if (squared <= top_spin * top_spin)
        return;
    const Real share = top_spin / root(squared);
    angular_momentum *= share;
    spin *= share;
}

} // namespace txrd2r::physics
