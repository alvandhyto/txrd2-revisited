// The weather dolls (docs/specs/weather_dolls.md).
#include "game/weather_dolls.hpp"
#include "test.hpp"

#include <utility>
#include <vector>

using namespace txrd2r;

namespace {

void write(SaveState& save, u32 at, u32 value)
{
    std::vector<u8> bytes = save.bytes();
    for (u32 i = 0; i < 4; ++i) bytes[at + i] = static_cast<u8>(value >> (8 * i));
    save.assign(std::move(bytes));
}

} // namespace

TXRD2R_TEST(weather_dolls_offered_go_with_the_courses)
{
    SaveState save;
    save.reset_conquest();
    write(save, SaveState::kUnlockedCourses, 0x1);
    CHECK(WeatherDolls::offered(save) == 1);
    write(save, SaveState::kUnlockedCourses, 0x7); // the third course begins stage 2
    CHECK(WeatherDolls::offered(save) == 2);
    write(save, SaveState::kUnlockedCourses, 0x7 | 1u << 15); // a short course says nothing
    CHECK(WeatherDolls::offered(save) == 2);
    write(save, SaveState::kUnlockedCourses, 0x7FF); // stage 5, and there are only four
    CHECK(WeatherDolls::offered(save) == 4);
}

TXRD2R_TEST(weather_dolls_are_paid_for_and_kept)
{
    SaveState save;
    save.reset_conquest();
    CHECK(!save.has_any_doll());
    CHECK(WeatherDolls::choices(save) == std::vector<int>{SaveState::kWeatherAnew});
    write(save, SaveState::kMoneyOffset, 8000);
    CHECK(!WeatherDolls::can_pay(save, 0));
    CHECK(WeatherDolls::can_pay(save, 1));
    WeatherDolls::buy(save, 1);
    CHECK(save.money() == 0);
    CHECK(save.has_doll(1) && !save.has_doll(0));
    write(save, SaveState::kMoneyOffset, 3000);
    WeatherDolls::buy(save, 3);
    CHECK((WeatherDolls::choices(save) == std::vector<int>{1, 3, SaveState::kWeatherAnew}));
    CHECK(!save.weather_is_set());
    save.set_weather_setting(3);
    CHECK(save.weather_is_set() && save.weather_setting() == 3);
}
