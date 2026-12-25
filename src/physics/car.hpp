// A car on the road, as the game's own step moves it (docs/specs/physics.md §4 to §6). Offsets are those of its object.
#pragma once

#include <cstdint>
#include <functional>

#include "physics/car_spec.hpp"
#include "physics/hull.hpp"
#include "physics/rigid_body.hpp"

namespace txrd2r::physics {

struct Ground {                 // under one wheel
    Real gap;                   // from the place asked about down to it, m
    Vec3 normal{0.0f, 1.0f, 0.0f};
    std::uint8_t surface = 0;
    std::uint32_t hint = 0;     // handed back at the next question about the same wheel
};
using GroundProbe = std::function<Ground(const Vec3& place, std::uint32_t hint)>;

struct Surface {                // what a kind of ground does to a tyre
    Real height, bump, grip = 1.0f, wear = 1.0f, drag; // +0x00, +0x08, +0x0C, +0x10, +0x14
};

enum class Drive { kFront, kRear, kCentreClutch, kFixed, kByLoad, kByLoadToo }; // +0x950

struct Wheel {                  // +0x1B0, each 0x170
    Real travel;                // +0x00: how far the spring is pressed, m
    Real closing;               // +0x04, m/s
    Real push;                  // +0x08: along the ground's normal, N
    Real last_travel;           // +0x0C
    bool grounded = false;      // +0x11
    std::uint32_t hint = 0;     // +0x14
    Real side;                  // +0x18
    Real angle;                 // +0x1C: how far round it is
    Real camber, toe;           // +0x20, +0x24
    Quat camber_turn;           // +0x30
    Vec3 mount, hub;            // +0x40, +0x50
    Real gap;                   // +0x60
    Vec3 normal;                // +0x70
    Vec3 across, heading;       // +0x80, +0x90: the wheel's own directions on the ground
    Vec3 contact;               // +0xA0
    std::uint8_t surface = 0;   // +0xB0
    Real surface_grip, surface_wear, surface_drag; // +0xB4, +0xB8, +0xC0
    Real brake;                 // +0xC4
    int releases = 0;           // +0xC8: by the anti-lock, this step
    Real brake_work, brake_part; // +0xD0, +0xD4
    Real brake_heat;            // +0xD8, degrees
    Real grip;                  // +0xE8
    Real spin, inner_momentum;  // +0xF4, rad/s; +0xF8
    Real slip_angle, slip_side, slip; // +0x100, +0x104, +0x108
    Real load;                  // +0x114, N
    Real mean_force, mean_side; // +0x118, +0x11C, over the step
    Real wear;                  // +0x120: 0 new, 1 worn
    Real brake_torque;          // +0x128
    Real side_force, force;     // +0x12C, +0x130
    Real hold;                  // +0x138: the most the tyre can hold
    Real speed_along, last_speed_along, speed_across; // +0x13C, +0x140, +0x144
    Real shown_force;           // +0x148
    Vec3 velocity;              // +0x150
    Real torque;                // +0x160: brakes and road against the axle
    Real slip_speed;            // +0x164
};

struct Axle {                   // +0x770, each 0x80
    Vec3 mount, contact, velocity; // +0x00, +0x10, +0x50
    Real grip;                  // +0x60
    Real share;                 // +0x64: of the torque
    Real width;                 // +0x68
    Real inertia;               // +0x6C
    Real slip_limit;            // +0x70
    bool locked = false;        // +0x74
};

struct Controls {
    Real steer, throttle, reverse, brake, side_brake; // +0x128 … +0x138; steer −1 to 1, the others 0 to 1
    bool shift_up = false, shift_down = false, clutch_held = false; // +0x8FC, +0x8FD, +0x8FE
};

class Car {
public:
    PhysicsSpec spec;
    RigidBody body;
    Controls in;                    // to be given before every step: traction control takes from the throttle in it
    GroundProbe probe;
    std::array<std::array<const Surface*, 32>, 2> surfaces{}; // front and rear tyres; +0xA7C, +0xAFC

    // Settings.
    Drive drive = Drive::kRear;
    bool automatic = false;         // +0x8D9
    bool easy_steering = false;     // +0x124
    bool traction_control = false, anti_lock = false; // +0x959, +0x95A
    bool held = false;              // +0x958: on the start line
    bool grip_help = false;         // +0x957
    int wear_mode = 0;              // +0x9B0
    Real torque_factor = 1.0f, grip_factor = 1.0f, air = 1.0f; // +0x974, +0x970, +0x96C
    Real side_pull_scale, along_pull_scale; // +0xBA8, +0xBAC
    Real traction_slip;             // +0x964
    std::array<Real, 8> shift_spin; // +0xA38, rad/s of the driven wheels: a gear goes up at its own, down below the last's
    Real wetness;                   // +0xA34
    bool worn_out = false;          // +0xA31
    Real clutch_base, clutch_extra; // +0x928, +0x930

    // State.
    std::array<Vec3, 3> axes;       // +0x10: forward, up, side
    Real speed;                     // +0x40
    Real total_mass;                // +0x44, kg, wheels included
    Vec3 spin;                      // +0x50
    Real side_pull, along_pull;     // +0x60, +0x64, N
    Real lean;                      // +0x68
    Real drift;                     // +0x6C: the car's own slip angle, damped at low speed
    Vec3 up, forward, side;         // +0x70, +0x80, +0x90: on the ground
    Mat4 road = identity();         // +0xA0: those three
    Mat4 frame = identity();        // +0xE0
    Real steer, steer_low, steer_high, steer_mean, last_steer; // +0x140 … +0x150
    int wheels_down = 0;            // +0x164
    Vec3 local_force, local_velocity; // +0x180, +0x190
    std::array<Wheel, 4> wheel;
    std::array<Axle, 2> axle;
    std::array<int, 4> order{0, 1, 2, 3}; // +0x890: wheels by load
    Real shaft, shaft_ref, last_shaft_ref; // +0x8A0, +0x8A4, +0x8A8, rad/s
    Real engine_momentum, engine_speed; // +0x8B0, +0x8B4, rad/s
    Real rpm, rpm_mean, revs;       // +0x8BC, +0x8C0, +0x8C4 (in units)
    Real drive_torque, engine_torque; // +0x8CC, +0x8D0
    Real cut_time;                  // +0x8D4
    bool cutting = false;           // +0x8D8
    int gear = 0, last_gear = 0;    // +0x8DC, +0x8E0; −1 is reverse
    Real gear_time;                 // +0x8E4
    Real clutch = 1.0f, shift_time, shift_wait; // +0x8E8, +0x8EC, +0x8F0
    bool started = false, started_high = false; // +0x8F4, +0x8F5
    bool shifted = false, shifted_too = false; // +0x8F9, +0x8FA
    Real stepless;                  // +0x900
    Real ratio, efficiency, clutch_hold, clutch_drag, clutch_sum; // +0x910, +0x914, +0x918, +0x920, +0x924
    Real direction = 1.0f;          // +0x934
    Real dt, per_second, small_dt;  // +0x938, +0x93C, +0x944
    std::uint32_t small_steps = 0;  // +0x948
    int traction_count = 0;         // +0x960
    bool traction_active = false, anti_lock_active = false; // +0x968, +0x969
    Real speed_squared;             // +0x978
    bool flag_97c = false, flag_97d = false; // +0x97C, +0x97D [?]
    Vec3 total_force, total_torque; // +0x990, +0x9A0
    Real gauge;                     // +0x9B4
    bool gauge_paid = false;        // +0x9B8
    Real gauge_gain;                // +0x9BC
    bool gauge_on = false;          // +0x9C0
    Real pedal, last_pedal;         // +0x9C4, +0x9C8
    int gauge_step = 0;             // +0x9CC
    bool gauge_lost = false;        // +0xCA8
    std::array<Vec3, 5> force;      // +0x9E0: at each wheel, then at the centre
    Vec3 facing;                    // +0x9D0
    bool standing = false;          // +0xB80
    std::vector<Touch> touches;     // of the last frame; whoever has the walls puts them here
    Real boost = 0.0f;              // +0xB90
    bool blown_off = false;         // +0xB94
    Real boost_torque = 1.0f;       // +0xB98
    bool boost_full = false;        // +0xB9C
    std::uint32_t body_hint = 0;    // +0xBB0
    Real yaw, turn_wanted;          // +0xC30, +0xC34
    bool airborne = false;          // +0xC44
    int steps = 0;                  // +0xC5C
    Real brake_fade, brake_fade_now; // +0xCA0, +0xCA4, 0 to 100
    std::array<Real, 7> per_shift;  // one over the shift times, renewed when a shift starts
    Real clearance;                 // least spring travel of the four, for the collision shape

    // Puts a car that has just been made together from its figures (0x167C40): at rest at the world's origin, in neutral.
    void set_up(const PhysicsSpec& figures, bool shifts_itself);
    void set_traction_control(bool on, Real strength); // 0x169770; 0 lets the wheels slip freely, 1 a tenth

    // What a pad does before a step. The other pedals go straight into `in`.
    void turn_to(Real target, Real seconds);       // 0x167550: brings the steering nearer to it
    void turn_straight_to(Real target);            // 0x167250: the steering is `target` at once, at any speed
    void press_reverse(bool down, Real seconds);   // 0x167430

    void step(Real seconds);        // 0x16D910

    // How fast a tyre slides over the ground, m/s. (0x170660 and inside 0x1703E0)
    Real slide_speed(std::size_t wheel_index) const;

    // The parts of it, in the order they run.
    void begin(Real seconds);       // 0x16DC50
    void read_body();               // 0x16D580
    void probe_ground();            // 0x16D160
    void suspend();                 // 0x16CFE0
    void control_traction();        // 0x16CE20
    void run_gearbox(bool manual);  // 0x1686A0
    void steer_wheels();            // 0x16CC10
    void point_wheels();            // 0x16C730
    void lean_on_drive();           // 0x16C590
    void take_loads();              // 0x16C510
    void grip_tyres();              // 0x16C2C0
    void share_torque();            // 0x16BFE0
    void run_engine();              // 0x16BDD0
    void run_boost();               // 0x16BA80
    void hold_still();              // 0x16B6C0
    void set_slip_limits();         // 0x169740
    void control_brakes();          // 0x1667B0
    void press_brakes();            // 0x1666A0
    void slide_tyres();             // 0x166060
    void gather_tyre_forces();      // inside 0x16D910
    void resist_rolling();          // 0x16B950
    void turn_drive_line();         // 0x16ABA0
    void push_air();                // 0x16B460
    void move_body();               // 0x16B220
    void heat_brakes();             // 0x16A080
    void fill_gauge();              // 0x169E00
    void wear_tyres();              // 0x169B20
    void turn_wheels();             // 0x169A00
    void set_upright();             // 0x169800
    void end();                     // 0x16D8F0

    Real torque_at(Real revs_now) const; // 0x168530
    const Surface* surface_under(int wheel_index) const;

private:
    Real bump_under(int wheel_index, const Vec3& place) const;             // 0x166F80
    void suspend_wheel(int wheel_index);                                   // 0x168120
    Real press_spring(int wheel_index, Real closing_now, Real& speed_now); // 0x168290
    void turn_free_axle(int axle_index);                                   // 0x16A9C0
    void turn_driven_axle(int axle_index, Real pull);                      // 0x16A2E0
    void slide_ratio();
    void change_gear(bool manual);
    void take_ratio(Real gear_ratio, Real gear_efficiency);
    void find_shift_speeds();                                              // 0x169380
};

} // namespace txrd2r::physics
