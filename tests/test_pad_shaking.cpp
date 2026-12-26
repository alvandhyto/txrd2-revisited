// How the controller shakes in a race (docs/specs/driving_controls.md §7).
#include "test.hpp"

#include "game/pad_shaking.hpp"

using namespace txrd2r;

namespace {

struct Driving {
    physics::Car car;
    RaceCar racer;
    Driving()
    {
        racer.car = &car;
        for (auto& w : car.wheel) w.grounded = true;
    }
    int at(float kmh, int kind)
    {
        car.speed = kmh / 3.6f;
        return shaking_of(racer, {0, 0, kind, 0});
    }
};

} // namespace

TXRD2R_TEST(pad_shaking_on_rough_ground)
{
    Driving d;
    CHECK(d.at(100, 0) == 0 && d.at(100, 5) == 0 && d.at(100, 1) == 0);
    CHECK(d.at(100.2F, 3) == 124 && d.at(100.2F, 7) == 124); // 124.9
    CHECK(d.at(99.5F, 8) == 106 && d.at(98.5F, 8) == 0);     // 106.6; 105.5, an odd one
    CHECK(d.at(5, 4) == 0 && d.at(5.7F, 8) == 0);            // 13.4; 6.1, too weak
    CHECK(d.at(66, 4) == 176 && d.at(90.2F, 4) == 0);        // 176.7; 241.5
    CHECK(d.at(80, 4) == 178);                               // 214.2, at most 178.5
    CHECK(d.at(300, 8) == 64);                               // 107.1 × 0.6
    for (auto& w : d.car.wheel) w.grounded = false;
    CHECK(d.at(80, 4) == 0);
}

TXRD2R_TEST(pad_shaking_hits_and_landings)
{
    Driving d;
    d.racer.touched_wall = true;
    for (const float blow : {0.0F, 900.0F, 200.0F, 0.0F}) d.car.touches.emplace_back().blow = blow;
    CHECK(d.at(80, 4) == 80); // the oldest with a blow, before the ground
    d.car.touches.pop_back();
    d.car.touches.pop_back();
    CHECK(d.at(80, 4) == 255);
    d.racer.landed = true;
    d.racer.air_frames = 19;
    CHECK(d.at(80, 4) == 127);
    d.racer.air_frames = 20;
    CHECK(d.at(80, 4) == 255);
}

TXRD2R_TEST(pad_shaking_comes_two_frames_late)
{
    Driving d;
    d.car.speed = 80 / 3.6F;
    PadShaking pad;
    const std::array<int, 4> rough{4, 4, 4, 4}, smooth{};
    CHECK(pad.frame(d.racer, rough) == 0 && pad.frame(d.racer, smooth) == 0);
    CHECK(pad.frame(d.racer, smooth) == 178 && pad.frame(d.racer, rough) == 178);
    CHECK(pad.frame(d.racer, smooth) == 0);
}
