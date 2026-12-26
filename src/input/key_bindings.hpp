// The keyboard's keys (docs/dev/APP.md "Keyboard"). An addition of the port: the original has no keyboard.
//
// Every function has up to two keys, either of which gives it. The functions form two sets that are never read at the same time: driving and menus; left
// and right belong to both. Two functions of one set never share a key.
#pragma once

#include "base/bytes.hpp"

#include <array>
#include <string>

namespace txrd2r {

enum class KeyFunction : u8 {
    // The ten functions of BUTTON CONFIG in its order (frontend.md §6.10), then PAUSE and the port's own HAZARDS.
    Accel, Brake, SideBrake, ShiftUp, ShiftDown, Back, ViewChange, BackView, Passing, Light, Pause, Hazards,
    MenuOk, MenuCancel, Up, Down, Left, Right,
    // The pad's other buttons, in menus.
    MenuL1, MenuR1, MenuL2, MenuR2, MenuSelect, MenuStart,
};
inline constexpr int kKeyFunctions = 24;
inline constexpr int kButtonConfigFunctions = 10; // the ones with a name in the game's own text

constexpr u32 key_function_bit(KeyFunction f) { return 1u << static_cast<u32>(f); }

inline constexpr int kKeysEach = 2;

struct KeyBindings {
    using Keys = std::array<u32, kKeysEach>;
    std::array<Keys, kKeyFunctions> keys{}; // SDL keycodes; 0 = none

    static KeyBindings defaults();
    // The pad buttons a key presses in menus. A key bound to a menu function does only that; the others keep the fixed
    // layout (README "Controls"), so the arrows, Enter and Esc go on working until they are given another menu function.
    u16 menu_buttons(u32 key) const;
    // The key to show for a pad button in a menu: its function's, or else one of the fixed layout. 0 if no key presses it.
    u32 menu_key(u16 button) const;
    // The functions a key gives, one bit per KeyFunction. Driving reads these, so the pad's own button map doesn't
    // move the keyboard.
    u32 functions(u32 key) const;
    // Gives a function a key in place of the one in `slot`; the key it already has there is taken away. A function of the
    // same set that had the new key gets the old one for it, or none where the old one would clash.
    void bind(int function, int slot, u32 key);
    // Another function of the same set has one of this function's keys.
    bool shared(int function) const;
    bool any_shared() const;

    // One "function = key, key" line each. Reading: a line that isn't understood is skipped and keeps the default. A file from
    // before there were two keys keeps the keys that were changed in it; the others are today's defaults.
    std::string to_text() const;
    static KeyBindings from_text(const std::string& text);
    static KeyBindings load(const std::string& path); // defaults when there is no file
    bool save(const std::string& path) const;

    bool operator==(const KeyBindings&) const = default;
};

// "A", "SPACE", "UP ARROW", ...; "KEY <number>" for keys without a name here. key_from_name is its inverse, 0 for none.
std::string key_name(u32 key);
// The same in few letters, for a picture of the key: "ENTER", "SHIFT", "PGUP". The arrows are '<', '>', '^' and '_' after a '\x1'.
std::string key_short_name(u32 key);
u32 key_from_name(const std::string& name);

} // namespace txrd2r
