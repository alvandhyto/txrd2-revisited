#include "formats/car_db.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

#include "base/ee_float.hpp"
#include "vfs/vfs.hpp"

namespace txrd2r {

std::optional<CarDatabase> CarDatabase::decode(ByteSpan data, std::string* error)
{
    if (data.size() == 0 || data.size() % kCarRecordSize != 0) {
        if (error) *error = "car database: size is not a multiple of 7168";
        return std::nullopt;
    }
    CarDatabase db;
    const std::size_t n = data.size() / kCarRecordSize;
    db.cars_.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        const u8* r = data.data() + i * kCarRecordSize;
        CarSpec c;
        for (int k = 0; k < 8 && r[k]; ++k) c.short_name += static_cast<char>(r[k]);
        while (!c.short_name.empty() && c.short_name.back() == ' ') c.short_name.pop_back();
        c.price = static_cast<u32>(r[0x2DC]) | static_cast<u32>(r[0x2DD]) << 8 | static_cast<u32>(r[0x2DE]) << 16 |
                  static_cast<u32>(r[0x2DF]) << 24;
        c.maker = r[0x2F5];
        c.record_state = r[0x2E0];
        c.special = r[0x2E4] != 0;
        c.weight = static_cast<u16>(r[0x2C8] | r[0x2C9] << 8);
        for (std::size_t k = 0; k < 3; ++k) c.size_mm[k] = txrd2r::read_le32(r + 0x2CC + 4 * k);
        auto f32 = [&](std::size_t off) {
            const u32 w = static_cast<u32>(r[off] | r[off + 1] << 8 | r[off + 2] << 16) | static_cast<u32>(r[off + 3]) << 24;
            float v;
            std::memcpy(&v, &w, 4);
            return v;
        };
        for (std::size_t axle = 0; axle < 2; ++axle) {
            const u8* b = r + 0x114 + 0x10 * axle;
            c.brake_disc[axle] = b[0];
            c.brake_caliper[axle] = b[1];
            c.brake_place[axle] = b[2];
        }
        c.wheelbase = f32(0x218);
        c.track_front = f32(0x21C);
        c.aero_track_front = f32(0x224);
        c.camber_front = f32(0x60);
        c.toe_front = f32(0x64);
        c.camber_rear = f32(0xA0);
        c.toe_rear = f32(0xA4);
        c.aero_track_rear = f32(0x228);
        c.track_rear = f32(0x220);
        for (const auto& [spec, base] : {std::pair<WheelSpec*, std::size_t>{&c.front, 0xBD4}, {&c.rear, 0x1360}}) {
            spec->radius = f32(base + 0x2C);
            spec->width = f32(base + 0x30);
            spec->rim_inch = f32(base + 0x50);
            spec->weight = f32(base + 0x34);
            spec->wear_rate = f32(base + 0x38);
            spec->worn_loss = f32(base + 0x3C);
            spec->grip_dry = f32(base + 0x40);
            spec->grip_wet = f32(base + 0x44);
            spec->rating_factor = f32(base + 0x48);
            spec->rated_load = f32(base + 0x4C);
        }
        c.paint = decode_paint_record(r + 0x1BC8);
        {
            const u32 n = static_cast<u32>(r[0x1BC4] | r[0x1BC5] << 8);
            for (u32 k = 0; k < n && k < 12; ++k) {
                std::array<PaintColour, 4> e{};
                for (u32 j = 0; j < 4; ++j) {
                    const u8* p = r + 0x1AF4 + 16 * k + 4 * j;
                    e[j] = {static_cast<u16>(p[0] | p[1] << 8), p[2], p[3]};
                }
                c.dealer_colours.push_back(e);
            }
        }
        c.displacement = static_cast<u16>(r[0x288] | r[0x289] << 8);
        c.power = f32(0x28C);
        c.power_rpm = f32(0x290);
        c.torque = f32(0x294);
        c.torque_rpm = f32(0x298);
        c.aspiration = r[0x2C5];
        c.drive = r[0x2F6];
        c.dress_up_parts = static_cast<u32>(r[0x2F0] | r[0x2F1] << 8 | r[0x2F2] << 16) | static_cast<u32>(r[0x2F3]) << 24;
        for (std::size_t level = 0; level < c.engines.size(); ++level) {
            const std::size_t base = 0x310 + 0xCC * level;
            CarSpec::Engine& e = c.engines[level];
            e.rev_limit = f32(base + 0x14);
            e.torque = f32(base + 0x18);
            for (std::size_t k = 0; k < e.curve.size(); ++k) e.curve[k] = f32(base + 0x1C + 4 * k);
            e.unit = f32(base + 0x0C);
            e.torque_scale = f32(base + 0xA0);
            e.braking = f32(base + 0xA4);
            e.flywheel = f32(base + 0xA8);
            e.boosted = r[base + 0xAC] != 0;
            e.boost_gain = f32(base + 0xB0);
            e.boost_top = f32(base + 0xB4);
            e.blow_off = f32(base + 0xB8);
            e.boost_share = f32(base + 0xBC);
            e.full_boost = r[base + 0xC0] != 0;
            e.speed_dial = r[base + 0xC8];
            e.rev_dial = r[base + 0xC9];
        }
        c.body_weight = f32(0x214);
        c.gravity_centre = f32(0x30);
        c.gears = r[0x170];
        c.final_ratio = f32(0x174);
        for (std::size_t g = 0; g < c.gear_ratios.size(); ++g) c.gear_ratios[g] = f32(0x184 + 4 * g);
        c.lowest_ratio = f32(0x1A0);
        c.height = f32(0x24);
        c.body_width = f32(0x28);
        c.drag = f32(0x23C);
        {
            CarHandling& h = c.handling;
            for (std::size_t k = 0; k < 3; ++k) h.inertia[k] = f32(0x10 + 4 * k);
            h.length = f32(0x20);
            for (std::size_t k = 0; k < 3; ++k) {
                h.hull_low[k] = f32(0x40 + 4 * k);
                h.hull_high[k] = f32(0x50 + 4 * k);
            }
            h.hull_friction = f32(0x244);
            h.centre_height = f32(0x34);
            h.centre_side = f32(0x38);
            for (std::size_t axle = 0; axle < 2; ++axle) {
                const std::size_t base = 0x68 + 0x40 * axle, springs = 0xE0 + 0x14 * axle;
                h.camber_gain[axle] = f32(base);
                h.tyre_grip[axle] = f32(base + 0x04);
                h.lock_drive[axle] = f32(base + 0x20);
                h.lock_coast[axle] = f32(base + 0x24);
                h.lock_always[axle] = f32(base + 0x28);
                h.travel_max[axle] = f32(base + 0x30);
                h.travel_min[axle] = f32(base + 0x34);
                h.spring[axle] = f32(springs);
                h.damper_in[axle] = f32(springs + 0x04);
                h.damper_out[axle] = f32(springs + 0x08);
                h.anti_roll[axle] = f32(springs + 0x10);
                h.brake_torque[axle] = f32(0x10C + 0x10 * axle);
                h.lift[axle] = f32(0x230 + 4 * axle);
            }
            h.side_brake_torque = f32(0x138);
            h.brake_heat_top = f32(0x128);
            h.brake_heat_fade = f32(0x12C);
            h.drive = r[0x164];
            h.centre_clutch = r[0x168];
            h.front_share = f32(0x16C);
            h.final_inertia = f32(0x178);
            h.final_efficiency = f32(0x17C);
            h.reverse_ratio = f32(0x180);
            for (std::size_t g = 0; g < h.gear_efficiency.size(); ++g) {
                h.gear_efficiency[g] = f32(0x1C8 + 4 * g);
                h.shift_time[g] = f32(0x1EC + 4 * g);
            }
            h.anti_dive = f32(0x248);
            h.anti_squat = f32(0x24C);
            h.anti_lift = f32(0x250);
            h.idle_rpm = f32(0x258);
            h.stiffness = f32(0x25C);
            h.side_scale = f32(0x260);
            h.along_scale = f32(0x264);
            h.pedal_time = f32(0x22C);
            h.steer_time = f32(0x268);
            h.return_time = f32(0x26C);
            h.steer_speed = f32(0x270);
            h.steer_top = f32(0x274);
        }
        c.cylinder_layout = r[0x2C4];
        c.strong_bolt_on = r[0x2E8] != 0;
        c.has_stock_wing = r[0x2EC] != 0;
        db.cars_.push_back(std::move(c));
    }
    return db;
}

std::optional<CarDatabase> CarDatabase::load(const Vfs& vfs, std::string* error)
{
    const auto data = vfs.load(kCarDbEntry, error);
    if (!data) return std::nullopt;
    return decode(*data, error);
}

u32 trade_in_value(u32 base_price, float wear, i32 deduction)
{
    // Table at 0x3C8BF0 (21 floats): the share taken off for wear 0-4, 5-9, … 100.
    static constexpr float kWear[21] = {0.20f, 0.22f, 0.24f, 0.28f, 0.30f, 0.32f, 0.34f, 0.36f, 0.38f, 0.40f, 0.42f,
                                        0.44f, 0.48f, 0.55f, 0.60f, 0.64f, 0.70f, 0.72f, 0.76f, 0.78f, 0.80f};
    i32 v = static_cast<i32>(base_price) / 2 - deduction;
    const float w = std::min(wear, 100.0f);
    if (w > 0.0f) {
        const float f = kWear[static_cast<int>(w) / 5];
        const float p = ee::toward_zero(v);
        v = static_cast<i32>(ee::sub(p, ee::mul(p, f)));
    }
    return v > 0 ? static_cast<u32>(v) : 1u;
}

u32 dealer_price(u32 base_price, int day)
{
    if (day > 999) day = 999;
    const int dom = ((day - 1) % 28 + 28) % 28 + 1;
    double rate = 0;
    if (dom == 21) rate = 0.03;
    else if (dom == 22 || dom == 23) rate = 0.04;
    else if (dom == 24) rate = 0.05;
    else if (dom == 25) rate = 0.08;
    if (rate == 0) return base_price;
    const double p = static_cast<double>(static_cast<i32>(base_price));
    return static_cast<u32>(static_cast<i32>(p - ee::mul_double(p, rate)));
}

u32 used_car_price(u32 base_price, float wear, int state)
{
    // the two share tables (values read from the program's data, frontend.md §13.2)
    static constexpr float kModeTwo[21] = {0.16f, 0.18f, 0.2f,  0.22f, 0.24f, 0.26f, 0.27f, 0.28f, 0.3f,  0.32f, 0.35f,
                                           0.38f, 0.42f, 0.45f, 0.5f,  0.54f, 0.58f, 0.6f,  0.63f, 0.65f, 0.7f};
    static constexpr float kModeThree[21] = {0.2f,  0.22f, 0.24f, 0.28f, 0.3f,  0.32f, 0.34f, 0.36f, 0.38f, 0.4f, 0.42f,
                                             0.44f, 0.48f, 0.55f, 0.6f,  0.64f, 0.7f,  0.72f, 0.76f, 0.78f, 0.8f};
    const float w = std::min(wear, 100.0f);
    if (!(w > 0.0f)) return base_price; // nothing off a car without wear
    const int step = static_cast<int>(w) / 5;
    const float share = (state == 2 || state == 3) ? kModeThree[step] : kModeTwo[step];
    const float p = ee::toward_zero(base_price);
    return static_cast<u32>(ee::sub(p, ee::mul(p, share)));
}

} // namespace txrd2r
