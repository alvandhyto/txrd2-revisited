// The settings of what the port adds to the game (docs/dev/APP.md). All of it is off to begin with, and none of it goes into
// the game's own system data: they have a small text file of their own.
#pragma once

#include "input/touch.hpp"
#include "render/graphics.hpp"

#include <string>

namespace txrd2r {

struct Extras {
    bool metric = false; // UNITS in GAME CONFIG: km/h, km and metres for mph, miles and yards
    bool fps = false;    // FPS COUNTER in VIEW CONFIG
    Graphics graphics;   // the GRAPHICS page
    TouchSettings touch; // BUTTON CONFIG's TOUCH page
    std::string friend_address; // where VS BATTLE joined last: a room's code or an address

    bool operator==(const Extras&) const = default;

    static Extras load(const std::string& path); // what the file doesn't say stays as it is to begin with
    bool save(const std::string& path) const;
    static Extras from_text(const std::string& text);
    std::string to_text() const;
};

} // namespace txrd2r
