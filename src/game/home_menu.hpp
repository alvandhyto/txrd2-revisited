// HOMEMENU, the front end (docs/specs/frontend.md).
#pragma once

#include "game/modes.hpp"

#include <array>
#include <memory>

namespace txrd2r {

// Page 15, the main menu: its own screens after the 21 shared ones, which its background covers
// (frontend.md §2, §4; page list at 0x3C74F0).
inline constexpr std::array<u32, 3> kMainMenuScreens{19642, 19643, 19644};
inline constexpr u32 kMainMenuSubMenuScreen = 19644;

std::unique_ptr<Mode> make_home_menu_mode();

} // namespace txrd2r
