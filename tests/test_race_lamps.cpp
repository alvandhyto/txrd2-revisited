// The lamps of a car in a race (docs/specs/race_place.md §4).
#include "test.hpp"

#include "game/car_lamps.hpp"

#include <cmath>

using namespace txrd2r;

namespace {

struct Lamps {
    physics::Car car;
    RaceCar racer;
    bool night;
    int weather;

    Lamps(bool dark, int sky) : night(dark), weather(sky)
    {
        racer.car = &car;
        car.gear = 1;
        racer.light_up(night, weather);
    }
    int frame(int buttons = 0)
    {
        DrivingControls c;
        c.buttons = static_cast<decltype(c.buttons)>(buttons);
        racer.obey(c, night, weather);
        return racer.lit;
    }
};

bool near(float a, float b) { return std::fabs(a - b) < 1e-4F; }

} // namespace

TXRD2R_TEST(race_lamps_by_weather)
{
    CHECK(Lamps(true, 0).frame() == 0x0D);
    CHECK(Lamps(false, 0).frame() == 0);
    CHECK(Lamps(false, 1).frame() == 0x0C);
    CHECK(Lamps(false, 3).frame() == 0x0C);
    CHECK(Lamps(false, 4).frame() == 0x0D);

    Lamps storm(false, 5); // on whatever the switch says
    CHECK(storm.frame(DrivingControls::kLight) == 0x0D);
    Lamps night(true, 0);
    CHECK(night.frame(DrivingControls::kLight) == 0);
    night.car.gear = -1;
    CHECK(night.frame(DrivingControls::kBrake) == 0x30);
}

TXRD2R_TEST(race_lamps_rise_and_flash)
{
    Lamps day(false, 0);
    int dark = 0;
    for (int lit = day.frame(DrivingControls::kLight); !(lit & 1); lit = day.frame()) {
        CHECK(lit == 0x0C); // the headlamps come up first
        if (++dark > 30) break;
    }
    CHECK(dark >= 19 && dark <= 20);

    // eight frames of high beam, eight without, twice
    Lamps night(true, 0);
    std::string seen;
    for (int f = 0; f < 34; ++f) seen += night.frame(f == 0 ? DrivingControls::kPassing : 0) & 2 ? 'h' : '.';
    CHECK(seen == "hhhhhhhh........hhhhhhhh..........");
    CHECK(!night.racer.passing);
}

TXRD2R_TEST(race_hazards)
{
    // Both winkers, 20 frames lit and 20 dark, with the headlamps on or off
    Lamps day(false, 0);
    for (int f = 0; f < 100; ++f) CHECK(day.frame(f == 0 ? DrivingControls::kHazards : 0) == (f / 20 % 2 == 0 ? 0xC0 : 0));
    CHECK(day.frame(DrivingControls::kHazards) == 0 && !day.racer.hazards);
    CHECK(day.frame(DrivingControls::kHazards) == 0xC0); // each time they begin lit

    Lamps night(true, 0);
    CHECK(night.frame() == 0x0D); // the headlamps alone
    CHECK(night.frame(DrivingControls::kHazards) == 0xCD);
    CHECK(night.frame(DrivingControls::kLight) == 0xC0);
    CHECK(night.frame(DrivingControls::kHazards) == 0);
}

TXRD2R_TEST(race_lamp_levels_and_beam)
{
    CarLamps lamps(true, 0);
    const PartPlace frame;
    CHECK(!lamps.beam(frame));
    lamps.frame(0x1D);
    const LampLevels first = lamps.levels();
    CHECK(near(first[kHeadlamp], 0.4F) && near(first[kTailLamp], 0.2F) && near(first[kTailLampGlow], 0.12F));
    CHECK(near(first[kBrakeLamp], 0.2F) && near(first[kBodyBrakeLamp], 1.0F) && first[kReverseLamp] == 0);

    const auto low = lamps.beam(frame);
    REQUIRE(low);
    CHECK(near(low->eye[0], 2.0F) && near(low->eye[1], 0.2F) && near(low->width, 8.4F) && near(low->length, 14.0F));
    CHECK(low->way[1] < 0 && near(low->right[2], -1.0F));
    lamps.frame(0x0F);
    CHECK(near(lamps.beam(frame)->length, 16.8F));
}

// race_camera.md §4 "The shadows"
TXRD2R_TEST(race_shadows_stay_on_the_road)
{
    const std::array<Vec3, 4> road{Vec3{1.2F, 5, 0.7F}, {1.2F, 5, -0.7F}, {-1.2F, 5, 0.7F}, {-1.2F, 5, -0.7F}};
    const Vec3 sun{0, 0.6F, 0.8F};
    const auto point = [](const PartPlace& p, const Vec3& v) {
        Vec3 out = p.at;
        for (std::size_t i = 0; i < 3; ++i)
            for (std::size_t k = 0; k < 3; ++k) out[k] += v[i] * p.axes[i][k];
        return out;
    };
    PartPlace car;
    for (const float height : {0.3F, 1.0F, 2.5F}) { // the last ones with every wheel in the air
        car.at = {0, 5 + height, 0};
        const auto [under, thrown] = shadow_places(car, road, sun);
        const Vec3 nose = point(under, {2, -0.3F, 0.5F});
        CHECK(under.shown && near(nose[0], 2) && near(nose[2], 0.5F) && std::fabs(nose[1] - 5.01F) < 0.011F);
        // The sun's goes halfway between its own way and straight down: 0.8 across for each 1.6 down.
        const Vec3 roof = point(thrown, {0, 0.7F, 0});
        CHECK(std::fabs(roof[2] + 0.5F * (height + 0.7F)) < 1e-4F && std::fabs(roof[1] - 5.01F) < 0.011F);
    }
}

TXRD2R_TEST(race_shadow_strength)
{
    CHECK(near(shadow_strength({0, 0, 0}, false, 0), 0.5F) && near(shadow_strength({2, 2, 2}, false, 0), 0.9F));
    CHECK(near(shadow_strength({0, 0, 0}, true, 0), 0.7F) && near(shadow_strength({2, 2, 2}, false, 1), 1.0F));
    CHECK(near(shadow_strength({1, 0, 0}, false, 0), 0.587F));
}
