// The four weather dolls: the MYSTERIOUS SHOP sells them, the garage's DOLL page puts one up, and the next change between
// day and night then has its weather (docs/specs/weather_dolls.md; new_day.cpp).
#pragma once

#include "game/career.hpp"
#include "save/save_state.hpp"

#include <algorithm>
#include <array>
#include <vector>

namespace txrd2r {

struct WeatherDolls {
    static constexpr int kCount = SaveState::kDollCount;                           // fine, cloudy, rainy, stormy: the weathers 0 to 3
    static constexpr std::array<u32, kCount> kPrice{10000, 8000, 5500, 3000}; // thousands of CP

    // How many the shop has: the stage of the last long course that is open, four at most.
    static int offered(const SaveState& save) { return std::min(Career::stage_of(save), kCount); }
    static bool can_pay(const SaveState& save, int doll) { return save.money() >= kPrice[static_cast<std::size_t>(doll)]; }
    static void buy(SaveState& save, int doll)
    {
        save.spend_money(kPrice[static_cast<std::size_t>(doll)]);
        save.add_doll(doll);
    }

    // What the DOLL page lists: the player's dolls in order, then "no doll" (SaveState::kWeatherAnew).
    static std::vector<int> choices(const SaveState& save)
    {
        std::vector<int> list;
        for (int d = 0; d < kCount; ++d)
            if (save.has_doll(d)) list.push_back(d);
        list.push_back(SaveState::kWeatherAnew);
        return list;
    }
};

} // namespace txrd2r
