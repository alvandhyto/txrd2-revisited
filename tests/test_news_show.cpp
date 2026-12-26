// The news show of a new morning: what it shows and in which order (docs/specs/frontend.md §10.6).
#include "test.hpp"

#include "game/news_show.hpp"

using namespace txrd2r;

TXRD2R_TEST(news_show_order)
{
    const u8 car = SaveState::kEventUsedCar, race = SaveState::kEventRace;
    const std::vector<SaveState::Event> events{
        {race, 2, 4, {}}, {car, 5, 0, {}}, {SaveState::kEventMessage, 1, {}, {}}, {race, 1, 9, {}}, {car, 2, 6, {}}, {race, 1, 3, {}}, {car, 5, 1, {}}, {car, 9, 1, {}}};
    std::vector<std::array<int, 3>> shown;
    for (const auto& e : NewsShow::to_show(events)) shown.push_back({e.type, *e.first, *e.second});
    // the cars by kind, then the races by rank, each as they came
    const std::vector<std::array<int, 3>> expected{{car, 2, 6}, {car, 5, 0}, {car, 5, 1}, {race, 1, 9}, {race, 1, 3}, {race, 2, 4}};
    CHECK(shown == expected);
    CHECK(NewsShow::to_show({}).empty());
}

TXRD2R_TEST(news_show_banners)
{
    CHECK(NewsShow::banner(1) == 0 && NewsShow::banner(13) == 7 && NewsShow::banner(29) == 18);
    CHECK(NewsShow::banner(0) == 0 && NewsShow::banner(26) == 0); // races without a picture of their own
}
