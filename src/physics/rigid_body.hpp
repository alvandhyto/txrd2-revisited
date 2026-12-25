// The solid the car's step pushes about (docs/specs/physics.md §3). It keeps its momentum and works its speed out of
// that, and it turns about its centre of mass while its place is that of the model's own origin.
#pragma once

#include "physics/vector.hpp"

namespace txrd2r::physics {

struct RigidBody {
    bool fixed = false;
    Real mass = 1.0f, inverse_mass = 1.0f;
    Vec3 position;               // of the centre of mass
    Vec3 velocity;
    Real top_speed = ee::kMax;
    Vec3 force;                  // since the last step
    Quat turn;
    Vec3 spin;                   // radians a second, along the world's axes
    Real top_spin = ee::kMax;
    Vec3 torque;                 // since the last step
    Vec3 heading;                // velocity at length one
    Real speed, drag;            // drag and spin_drag: the share of the momentum lost in a second
    Vec3 momentum;
    Vec3 centre;                 // centre of mass, in the model's axes
    Vec3 origin;                 // the model's own origin in the world
    Mat4 centre_frame = identity(), origin_frame = identity(); // the body's axes placed at `position` and at `origin`
    Vec3 inertia{0.4f, 0.4f, 0.4f}, inverse_inertia;
    Real spin_drag;
    Vec3 angular_momentum;
    Mat4 world_inverse_inertia = identity();
    Vec3 gravity{0.0f, -9.8f, 0.0f}, weight;

    RigidBody();

    void set_mass(Real kg);
    void set_inertia(const Vec3& about_axes);
    void set_gravity(const Vec3& acceleration);
    void set_centre(const Vec3& in_model);
    void set_position(const Vec3& of_centre);
    void set_origin(const Vec3& of_model);
    void set_turn(const Quat& q);
    void set_velocity(const Vec3& v);
    void set_spin(const Vec3& v);

    Vec3 velocity_at(const Vec3& world_point) const;
    void push(const Vec3& force_at, const Vec3& world_point); // moves and turns it
    void twist(const Vec3& force_at, const Vec3& world_point); // turns it only

    void step(Real seconds);          // take in the forces and move
    void take_in_forces(Real seconds); // the same without weight, drag or moving

private:
    void refresh_axes();
    void refresh_places();
    void speed_from_momentum();
    void spin_from_momentum();
};

} // namespace txrd2r::physics
