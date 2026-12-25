// Which music and which sounds of the place a race plays (docs/specs/race_sound.md §7).
//
// The lists of tracks are read from the player's own disc.
#pragma once

#include "base/bytes.hpp"

#include <optional>
#include <string>

namespace txrd2r {

class ExeImage;
struct Purse;
struct RaceReport;

struct RaceMusic {
    static constexpr int kNone = -1;
    static constexpr int kWon = 43, kLost = 44; // RESULT_WIN, RESULT_LOSE
    static constexpr u8 kFirstPlaceSound = 22;  // of the system's sounds

    int race = kNone;    // the music, from before the countdown until the race has faded out
    int driving = kNone; // the sounds of the place under it
    int paused = kNone;  // and those of the pause menu

    // `row` of the course table; one of three takes the draw when it's dry. (0x1E1940, 0x1E1830)
    // Some kinds of drivers of the parking areas have a theme of their own.
    static std::optional<RaceMusic> choose(const ExeImage& exe, int row, int weather, bool night, u32& seed, std::string* error, int rival_kind = 0);
    // For the results. (0x1DF020)
    static int result(int reason, int winner);
    // Whether kFirstPlaceSound goes with it. Unlike the results, it asks for a place by time also against a rival, where
    // there is none to have.
    static bool in_first_place(const Purse& purse, const RaceReport& report);
};

// How loud the sounds of the place are: a setting like the one of BGM VOLUME, which goes in. A lighter car lets more
// in. (0x1E1520)
int place_volume(int bgm_volume, int weight_level);

} // namespace txrd2r
