// How a car is heard from the camera (docs/specs/race_sound.md §6).
#include "game/car_hearing.hpp"
#include "game/engine_sound.hpp"
#include "test.hpp"

#include <cstdlib>

using namespace txrd2r;

TXRD2R_TEST(car_heard_by_distance_and_side)
{
    const Listener at; // at the origin, looking along +z with +y up: the right is −x
    const auto place = [&](float x, float z) { return hear_car(at, {x, 0, z}, {}); };
    CHECK(place(0, 3).volume == 127 && place(0, 3).pan == 0 && place(0, 3).bend == 0);
    CHECK(place(0, 68).volume == 31);  // half of the way: a quarter
    CHECK(place(0, -68).volume == 7);  // and again behind
    CHECK(place(0, 131.9f).volume == 0 && place(0, 500).volume == 0);
    CHECK(place(-10, 0).pan == 63 && place(10, 0).pan == -64);
    CHECK(place(-10, 10).pan == 45);
    CHECK(place(0, 0).volume == 127);  // no way to it at all
}

TXRD2R_TEST(car_heard_higher_as_it_comes)
{
    Listener at;
    CHECK(hear_car(at, {0, 0, 10}, {0, 0, -34}).bend == 2048);  // 170 ÷ 136
    CHECK(hear_car(at, {0, 0, 10}, {0, 0, 34}).bend == -1365);  // 170 ÷ 204
    CHECK(hear_car(at, {0, 0, 10}, {34, 0, 0}).bend == 0);      // across
    CHECK(hear_car(at, {0, 0, 10}, {0, 0, -120}).bend == 8191);
    at.eye_before = {0, 0, -0.5f};                               // 30 m/s after a car as fast
    CHECK(std::abs(hear_car(at, {0, 0, 10}, {0, 0, 30}).bend) <= 1);
}

TXRD2R_TEST(hearing_of_a_note)
{
    SoundNote n{0, 60, 100, 90, 8192};
    CHECK(Hearing{}.of(n).volume == 100 && Hearing{}.of(n).bend == 8192 && Hearing{}.of(n).pan == 64);
    const Hearing far{64, -64, -8192};
    CHECK(far.loud(127) == 64);
    CHECK(far.of(n).volume == 50 && far.of(n).channel == 90 && far.of(n).pan == 0 && far.of(n).bend == 0);
    n.of_set = true;
    CHECK(far.of(n).channel == 45);
    n.bend = 16000;
    CHECK((Hearing{127, 63, 8191}.of(n).bend == 16383) && (Hearing{127, 63, 8191}.of(n).pan == 127));
}
