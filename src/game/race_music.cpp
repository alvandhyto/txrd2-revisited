#include "game/race_music.hpp"

#include "base/c_random.hpp"
#include "base/ee_float.hpp"
#include "disc/exe_image.hpp"
#include "game/career.hpp"

#include <algorithm>
#include <array>

namespace txrd2r {

namespace {

constexpr u32 kDryMusic = 0x3D6E58, kWetMusic = 0x3D6E60, kSnowMusic = 0x3D6E68; // a byte a track; three a time of day, then one
constexpr int kDryChoices = 3;

constexpr u32 kPlaces = 0x3D6E80, kPlaceSize = 64; // by day and night, four kinds of weather, {driving, paused}
constexpr int kPlaceRows = 21;
// The place of a row of the course table. (0x3D7280)
constexpr std::array<u8, kPlaceRows> kPlaceOfRow{0, 1, 2, 3, 4, 5, 6, 12, 12, 7, 8, 9, 10, 11, 11, 11, 11, 11, 11, 11, 11};
constexpr std::array<u8, 6> kWeatherKinds{0, 2, 2, 1, 3, 3}; // 0x22AF60

int theme_of(int rival_kind) // 0x1E1940
{
    switch (rival_kind) {
    case 3: return 16;
    case 9: return 17;
    case 10:
    case 11:
    case 12: return 21;
    case 13: return 20;
    case 14: return 19;
    case 15: return 18;
    default: return RaceMusic::kNone;
    }
}

constexpr bool snows(int weather) { return weather == 2 || weather == 5; }
constexpr bool rains(int weather) { return weather == 1 || weather == 4; }

} // namespace

std::optional<RaceMusic> RaceMusic::choose(const ExeImage& exe, int row, int weather, bool night, u32& seed, std::string* error,
                                          int rival_kind)
{
    const auto trouble = [&](const char* why) {
        if (error) *error = why;
        return std::nullopt;
    };
    if (row < 0 || row >= kPlaceRows || weather < 0 || weather >= static_cast<int>(kWeatherKinds.size())) return trouble("race music: no such course or weather");

    const u32 dark = night ? 1 : 0;
    const int theme = theme_of(rival_kind);
    const u32 at = snows(weather)   ? kSnowMusic + dark
                   : rains(weather) ? kWetMusic + dark
                                    : kDryMusic + kDryChoices * dark + static_cast<u32>(next_random(seed) % kDryChoices);
    u8 track = 0;
    if (theme != kNone) track = static_cast<u8>(theme);
    else if (!exe.read(at, &track, 1)) return trouble("race music: the list of tracks isn't in the program");

    const u32 pair = kPlaces + kPlaceSize * kPlaceOfRow[static_cast<std::size_t>(row)] + 32 * dark + 8u * kWeatherKinds[static_cast<std::size_t>(weather)];
    const auto driving = exe.word(pair), paused = exe.word(pair + 4);
    if (!driving || !paused) return trouble("race music: the sounds of the places aren't in the program");
    const auto named = [](u32 t) { return t >= 0xFF ? kNone : static_cast<int>(t); };
    return RaceMusic{named(track), named(*driving), named(*paused)};
}

int RaceMusic::result(int reason, int winner)
{
    if (reason == 4 || reason == 5 || reason == 6 || reason == 8) return kNone;
    return winner == 1 ? kWon : kLost;
}

bool RaceMusic::in_first_place(const Purse& purse, const RaceReport& report)
{
    if (report.winner != 1) return false;
    return (report.kind == 1 || report.kind == 8 ? purse.place_by_score(report.time, report.score) : purse.place_by_time(report.time)) == 0;
}

int place_volume(int bgm_volume, int weight_level)
{
    constexpr std::array<float, 5> kLetIn{0.90f, 0.92f, 0.94f, 0.96f, 0.98f};
    ee::Real part = 0.4f;
    if (weight_level >= 0 && weight_level < static_cast<int>(kLetIn.size())) part = part * ee::Real(kLetIn[static_cast<std::size_t>(weight_level)]);
    return static_cast<int>((ee::Real(static_cast<float>(bgm_volume)) * part).v);
}

} // namespace txrd2r
