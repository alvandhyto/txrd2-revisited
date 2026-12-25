// System sound effects requested by menus (docs/specs/frontend.md §4.6).
#pragma once

#include "base/bytes.hpp"

#include <array>
#include <functional>

namespace txrd2r {

// frontend.md §4.6 (0x20DDC0): menu sound n plays system sound effect kMenuSoundIds[n] at volume 0x60.
inline constexpr std::array<u8, 8> kMenuSoundIds{5, 4, 6, 7, 8, 15, 18, 21};
inline constexpr u8 kMenuSoundVolume = 0x60;

enum MenuSound : u8 {
    kMenuSoundConfirm = 0,
    kMenuSoundBack = 2,
    kMenuSoundCursor = 3,
    kMenuSoundRefused = 4,
};

// Requests menu sound n. The app installs a handler that plays it (audio/system_sounds.hpp); without one the
// request is only recorded.
void play_menu_sound(u8 n);
// Requests a system sound by its own number: a race's countdown is 1, 1, 1 and 2 (docs/specs/race_hud.md §4).
inline constexpr u8 kMenuSoundNote = 60;
void play_system_sound(u8 id, u8 note = kMenuSoundNote);
// The handler gets the system sound id, the note and the request volume (sound_bank.md §4).
void set_menu_sound_handler(std::function<void(u8 id, u8 note, u8 volume)> handler);
// The last sound requested, for tests; 0xFF when none.
u8 last_menu_sound();

} // namespace txrd2r
