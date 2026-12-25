// The car database, archive entry 2,870 (docs/formats/car_db.md): 264 records of 7,168 bytes, one per car id.
#pragma once

#include "base/bytes.hpp"
#include "formats/car_model.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class Vfs;

inline constexpr u32 kCarDbEntry = 2870;
inline constexpr u32 kCarRecordSize = 7168;
inline constexpr u32 kCarNameFirstString = 22;   // car id n is named by string 22 + n (0x31B120)
inline constexpr u32 kCarModelFirstString = 322; // and its model code by 322 + n (0x31B110)
inline constexpr int kProductionCarCount = 190;  // ids 0-189: production cars [I] (car_db.md §1)

// car_db.md §2a: a wheel's tyre and rim, front (+0xBD4) and rear (+0x1360), 0x5C bytes each.
struct WheelSpec {
    float radius = 0; // +0x2C, metres: the tyre's outer radius
    float width = 0;  // +0x30, metres
    float rim_inch = 0; // +0x50
    float weight = 0; // +0x34, kg (parts.md §6)
    // For the car on the road (specs/physics.md §6)
    float wear_rate = 0, worn_loss = 0; // +0x38, +0x3C: how fast it wears, and the share of its grip that costs
    float grip_dry = 0, grip_wet = 0;   // +0x40, +0x44
    float rating_factor = 0, rated_load = 0;  // +0x48; +0x4C, N: their product is the load the tyre is made for
};

// What only the car on the road needs (specs/physics.md §6). Two values are front, rear.
struct CarHandling {
    std::array<float, 3> inertia{};   // +0x10: how the weight resists turning, by axis, before × 0.8 × weight
    float length = 0;                 // +0x20, metres
    std::array<float, 3> hull_low{}, hull_high{}; // +0x40, +0x50: the box that walls stop, metres
    float centre_height = 0, centre_side = 0; // +0x34, +0x38: of gravity, beside CarSpec::gravity_centre
    float camber_gain[2]{};           // +0x68, +0xA8
    float tyre_grip[2]{};             // +0x6C, +0xAC
    float lock_drive[2]{}, lock_coast[2]{}, lock_always[2]{}; // +0x88, +0x8C, +0x90 and +0xC8, +0xCC, +0xD0
    float travel_max[2]{}, travel_min[2]{}; // +0x98, +0x9C and +0xD8, +0xDC, metres
    float spring[2]{};                // +0xE0, +0xF4, thousands of kg a metre
    float damper_in[2]{}, damper_out[2]{}; // +0xE4, +0xE8 and +0xF8, +0xFC: shares of critical damping
    float anti_roll[2]{};             // +0xF0, +0x104, as the springs
    float brake_torque[2]{};          // +0x10C, +0x11C
    float side_brake_torque = 0;      // +0x138
    float brake_heat_top = 0, brake_heat_fade = 0; // +0x128, +0x12C, degrees
    int drive = 1;                    // +0x164: physics::Drive
    int centre_clutch = 0;            // +0x168: which of six ways a centre clutch works
    float front_share = 0;            // +0x16C: of the torque
    float final_inertia = 0, final_efficiency = 0; // +0x178, +0x17C
    float reverse_ratio = 0;          // +0x180, negative
    std::array<float, 7> gear_efficiency{}, shift_time{}; // +0x1C8, +0x1EC: reverse, then gears 1 up
    float lift[2]{};                  // +0x230, +0x234
    float anti_dive = 0, anti_squat = 0, anti_lift = 0; // +0x248, +0x24C, +0x250
    float idle_rpm = 0;               // +0x258
    float stiffness = 0;              // +0x25C, of the body [I]
    float side_scale = 0, along_scale = 0; // +0x260, +0x264
    float hull_friction = 0;          // +0x244 (+0x240, the same on every car, isn't read against walls)
    float pedal_time = 0;             // +0x22C, s
    float steer_time = 0, return_time = 0; // +0x268, +0x26C: how long a pad's steering takes, in eighths of a second
    float steer_speed = 0, steer_top = 0; // +0x270; +0x274, degrees
};

struct CarSpec {
    std::string short_name; // +0x00, trailing spaces removed
    u32 price = 0;          // +0x2DC, CP
    u8 maker = 0;           // +0x2F5, a string id 0-21
    u16 weight = 0;         // +0x2C8, kg [I]
    std::array<u32, 3> size_mm{}; // +0x2CC: length, height, width in mm, what the race cameras stand by (specs/race_camera.md)
    WheelSpec front, rear;  // +0xBD4, +0x1360
    float wheelbase = 0;    // +0x218, metres (car_db.md §2a)
    float track_front = 0, track_rear = 0; // +0x21C, +0x220
    // +0x224, +0x228: added to each half-track when the car wears its FULL AERO body (0x362450, car_db.md §2a)
    float aero_track_front = 0, aero_track_rear = 0;
    // +0x60 / +0x64 and +0xA0 / +0xA4: the stock camber and toe (degrees) of the front and rear wheels (0x362450)
    float camber_front = 0, toe_front = 0, camber_rear = 0, toe_rear = 0;
    // The brakes per axle, front then rear (+0x114 … and +0x124 …; 0x362950, car_model.md §9e): the disc (0 drum, 1 plain,
    // 2 drilled), the caliper (0 none, 1-5 the big one in palette n - 1, 6 the plain one) and its place (1 ahead of
    // the axle, 2 behind)
    u8 brake_disc[2]{}, brake_caliper[2]{}, brake_place[2]{};
    u16 displacement = 0;   // +0x288, cc
    float power = 0;        // +0x28C, PS
    float power_rpm = 0;    // +0x290
    float torque = 0;       // +0x294, kg·m
    float torque_rpm = 0;   // +0x298
    u8 aspiration = 0;      // +0x2C5: 0 NA, 1 turbo, 2-3 [?] (strings 3,635 NA / 3,642 TURBO)
    u8 drive = 0;           // +0x2F6: 0 FF, 1 FR, 2 MR, 3 RR, 4 4WD (strings 841-845)
    // +0x2F0: a clear bit forbids a dress-up part (parts.md §5, parts.hpp car_takes_part)
    u32 dress_up_parts = 0;
    // What the weight, power and torque with parts come from (parts.md §6)
    struct Engine {
        float rev_limit = 0; // +0x14
        float torque = 0;    // +0x18, N·m at the curve's peak
        std::array<float, 32> curve{}; // +0x1C: the share of it at 400, 800 … 12,800 rpm
        float unit = 0;      // +0x0C: the rpm the other figures are shares of
        float torque_scale = 0, braking = 0, flywheel = 0; // +0xA0, +0xA4, +0xA8
        bool boosted = false, full_boost = false;          // +0xAC, +0xC0
        u8 speed_dial = 1, rev_dial = 0;                   // +0xC8, +0xC9: the meters' (specs/race_hud.md)
        float boost_gain = 0, boost_top = 0, blow_off = 0, boost_share = 0; // +0xB0, +0xB4, +0xB8, +0xBC
    };
    std::array<Engine, 11> engines{}; // +0x310, 204 bytes each: the engine at level 0-10
    float body_weight = 0;    // +0x214, kg without the wheels
    float gravity_centre = 0; // +0x30, metres ahead of the middle of the wheelbase [I]
    int gears = 0;            // +0x170
    float final_ratio = 0;    // +0x174
    std::array<float, 6> gear_ratios{}; // +0x184: gears 1 up
    float lowest_ratio = 0;   // +0x1A0: a continuously variable gearbox's other end; 0 on the other cars
    float height = 0, body_width = 0; // +0x24, +0x28, metres [I: what their product is used for, parts.md §6.2]
    CarHandling handling;
    float drag = 0;           // +0x23C: the drag coefficient [I: the same]
    u8 cylinder_layout = 0;   // +0x2C4: 0-7
    u8 record_state = 0;      // +0x2E0: the state byte of a new record of this car
    bool special = false;     // +0x2E4: a car of the special stock (0x328270)
    bool strong_bolt_on = false; // +0x2E8: a turbo kit gives this car 30 % instead of 25 %
    bool has_stock_wing = false; // +0x2EC [I]: a GT WING is 3 kg lighter on it
    // car_db.md §2b: the dealer's body colours (+0x1AEC: code, then up to 12 entries of four HSV colours; count at
    // +0x1BC4). Entry 0 is the colour the dealer shows first.
    std::vector<std::array<PaintColour, 4>> dealer_colours;
    Paint paint;            // +0x1BC8: the stock wheel's colour record (car_db.md §3; the body's is in dealer_colours)
};

class CarDatabase {
public:
    static std::optional<CarDatabase> decode(ByteSpan data, std::string* error);
    static std::optional<CarDatabase> load(const Vfs& vfs, std::string* error);

    std::size_t size() const { return cars_.size(); }
    const CarSpec* car(int id) const
    {
        return id >= 0 && static_cast<std::size_t>(id) < cars_.size() ? &cars_[static_cast<std::size_t>(id)] : nullptr;
    }

private:
    std::vector<CarSpec> cars_;
};

// frontend.md §12.2 (0x32E310 mode 1): the dealer's price on a day. The month has 28 days; days 21, 22-23, 24 and
// 25 take 3, 4, 5 and 8 percent off (in doubles, truncated). `day` is the save's day counter (capped at 999).
u32 dealer_price(u32 base_price, int day);

// frontend.md §12.2, 0x32E310 mode 5: what the dealer gives for a garage car traded in — half its database price
// less the record's +0xD0, lowered by the wear table for +0xC8 (0-100, in steps of 5), at least 1. Equipped parts
// would add 10 % of their prices with TRADE ALL (parts are not modelled yet).
u32 trade_in_value(u32 base_price, float wear, i32 deduction);
// frontend.md §13.2, 0x32E310 modes 2 / 3: a used car's price — the database price less a share by wear (tables
// 0x3C8B30 for mode 2, 0x3C8B90 for mode 3, index min(wear, 100) / 5), single floats, truncated; parts (× 0.7 /
// × 0.65) aren't modelled. 0x30A260: state bytes 2 and 3 use mode 3, the others mode 2.
u32 used_car_price(u32 base_price, float wear, int state);

} // namespace txrd2r
