// The option settings of the system data (docs/specs/frontend.md §6.2): what GAME OPTION shows and changes.
//
// The original keeps these inside its save state, at save state + 0x21D40 (0x314C00 returns the save state). The
// comments give each value's offset there.
#pragma once

#include "base/bytes.hpp"

#include <array>

namespace txrd2r {

// frontend.md §6.10: a button map has one byte per logical button (input.md §1, 26 of them): the button the game
// reads in its place. 0x1A means none.
inline constexpr std::size_t kButtonMapSize = 26;
inline constexpr u8 kNoButton = 0x1A;
using ButtonMap = std::array<u8, kButtonMapSize>;

// 0x22CF50: every logical button stands for itself.
inline ButtonMap identity_button_map()
{
    ButtonMap m{};
    for (std::size_t i = 0; i < m.size(); ++i) m[i] = static_cast<u8>(i);
    return m;
}

// One player's controls, 0x58 bytes from +0x34 (player 2 from +0x8C). Defaults from 0x157B40.
struct PlayerControls {
    // +0x00 controller, +0x1A Driving Force, +0x34 Driving Force Pro.
    std::array<ButtonMap, 3> maps{default_map(0), default_map(1), default_map(2)};
    u32 analog_buttons = 1; // +0x50 (+0x84): D/A SETUP, analog pressure for each button; 1 = ON
    u32 stick_accel = 0;    // +0x54 (+0x88): accelerate with the right analog stick; 1 = ON

    static ButtonMap default_map(int device)
    {
        ButtonMap m = identity_button_map();
        if (device == 1) {
            m[0] = 6;
            m[1] = 13;
            m[6] = 1;
            m[7] = 7;
        } else if (device == 2) {
            m[8] = m[9] = kNoButton;
        }
        return m;
    }
};

struct SystemConfig {
    // GAME CONFIG rows 0..8 in screen order, each a word that is 1 for ON (for MISSION: 1 for AT). Offsets in row
    // order: +0x24 VIBRATION, +0x18 COURSE PICT, +0x14 COURSE GUIDE, +0x10 COURSE BAR, +0x20 METER,
    // +0x0C CAUTION BAR, +0x04 BACK MIRROR, +0x1C GHOST, +0x00 MISSION (frontend.md §6.2).
    std::array<u32, 9> game_switches{1, 1, 1, 1, 1, 1, 1, 1, 1};
    u8 ca_sign = 0;      // +0x08: 0 MAN, 1 WOMAN, 2 SE
    u8 view = 0;         // +0x28: 0 DRIVER'S, 1 BEHIND
    u8 view_point = 2;   // +0x29: 0..4, shown as 1..5
    u8 bgm_volume = 15;  // +0x2C: 0..15
    u8 se_volume = 15;   // +0x2D: 0..15
    u32 window = 0;      // +0x30: SFX heard outside the car; 0 CLOSE, 1 OPEN
    std::array<PlayerControls, 2> players{}; // +0x34, +0x8C

    // 0x157C10: everything ON / AT, CA SIGN MAN, DRIVER'S view at view point 3, both volumes 15, window closed, and
    // each player's controls at their defaults.
    void reset_to_defaults() { *this = SystemConfig{}; }
    // The section defaults R1 restores (frontend.md §6.5): 0x157BE0, 0x157BB0, 0x157BD0.
    void reset_game_section()
    {
        game_switches.fill(1);
        ca_sign = 0;
    }
    void reset_sound_section()
    {
        bgm_volume = se_volume = 15;
        window = 0;
    }
    void reset_view_section()
    {
        view = 0;
        view_point = 2;
    }
};

inline constexpr int kVolumeSteps = 16; // the volume ranges are {0, 16}: 0..15

// sound_bank.md §4 (0x1D80E0): a system sound request's volume scaled by the SE volume option, in integers like
// the original: volume × setting / 15, rounded down.
inline u8 scale_se_request(u8 volume, u8 se_volume) { return static_cast<u8>(volume * se_volume / 15u); }

// frontend.md §6.6: the level of the music (0x1D82B0) and of the sound channels (0x1D8020), whose full levels are
// 0x3FFF and 0x100.
inline float bgm_gain(u8 bgm_volume) { return static_cast<float>(0x3998u * bgm_volume / 15u) / 0x3FFF; }
inline int sound_port(u8 se_volume) { return static_cast<int>(0x180u * se_volume / 15u); }

} // namespace txrd2r
