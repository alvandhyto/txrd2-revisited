// The controller as game logic sees it: one DualShock 2 (CLAUDE.md §2: "game logic sees the original controller").
// Keyboards and modern gamepads are mapped onto it in input/pad.cpp; game code never sees SDL events.
#pragma once

#include "base/bytes.hpp"
#include "input/key_bindings.hpp"
#include "input/touch.hpp"

#include <set>
#include <string>
#include <vector>

union SDL_Event;

namespace txrd2r {

// Bit layout of the PS2 pad's digital buttons (libpad order, active-high here).
enum PadButton : u16 {
    kPadSelect = 1u << 0,
    kPadL3 = 1u << 1,
    kPadR3 = 1u << 2,
    kPadStart = 1u << 3,
    kPadUp = 1u << 4,
    kPadRight = 1u << 5,
    kPadDown = 1u << 6,
    kPadLeft = 1u << 7,
    kPadL2 = 1u << 8,
    kPadR2 = 1u << 9,
    kPadL1 = 1u << 10,
    kPadR1 = 1u << 11,
    kPadTriangle = 1u << 12,
    kPadCircle = 1u << 13,
    kPadCross = 1u << 14,
    kPadSquare = 1u << 15,
};

struct PadState {
    u16 held = 0;     // buttons down this frame
    u16 pressed = 0;  // went down since last frame
    u16 released = 0; // went up since last frame
    // The same without the keyboard, for driving (driving_controls.md): there the keys come as `key_functions`.
    u16 gamepad = 0, gamepad_pressed = 0;
    u8 l2 = 255, r2 = 255; // how far L2 and R2 are pressed while they are down
    u8 lx = 128, ly = 128, rx = 128, ry = 128; // analog sticks, 128 = centre
    // How many controllers are connected, like the PS2's two ports (1 or 2). The keyboard and the first gamepad are
    // both controller 1; a second gamepad is controller 2. Menus use it where the original checks for pad 2
    // (frontend.md §4.3: VS BATTLE).
    u8 controllers = 1;
    // The keyboard beside the pad (key_bindings.hpp): the functions its keys give, one bit per KeyFunction, and the key that
    // went down this frame (SDL keycode, 0: none) for BUTTON CONFIG's KEYBOARD page.
    u32 key_functions = 0;
    u32 key_pressed = 0;
    // Which of the held d-pad buttons only the letters W A S D press, and I J K L in the same places, for a camera that the keyboard moves
    // while the arrows choose. And what a mouse or fingers do to a view.
    u16 letter_dpad = 0, letter_move = 0;
    ViewDrag view{};
    std::string pasted{}; // text put in with Cmd+V or Ctrl+V this frame, for a room's address
    // The keyboard was used last, or there is no gamepad: menus show keys in place of the pad's buttons (key_pictures.hpp).
    bool keyboard = true;

    bool down(u16 b) const { return (held & b) != 0; }
    bool just_pressed(u16 b) const { return (pressed & b) != 0; }
};

// Collects host input between frames and produces one PadState per game frame.
class PadInput {
public:
    void handle_event(const SDL_Event& event);
    // The keys in use; they apply from the next frame on.
    void set_bindings(const KeyBindings& b) { bindings_ = b; }
    // Called once per 60 Hz game tick.
    PadState next_frame();
    // For scripted runs (headless screenshots, tests): force buttons down for the next frame only.
    void inject(u16 buttons) { injected_ |= buttons; }
    // What a touch screen gives for the next frame: as a keyboard does, and the left stick for steering.
    void set_touch(const TouchFrame& frame);
    // Turns the large motor of the first gamepad: 0 (still) to 255, until the next call. Not while the keyboard is in use.
    void shake(u8 power);
    // For scripted runs: pretend a second controller is (or isn't) connected.
    void force_controllers(int n) { forced_controllers_ = n; }

private:
    void drag(const SDL_Event& motion);

    KeyBindings bindings_ = KeyBindings::defaults();
    std::set<u32> keys_held_; // SDL keycodes of the keys that are down
    u32 key_pressed_ = 0;
    std::string pasted_;
    bool keyboard_ = true;
    u16 gamepad_ = 0;
    u16 injected_ = 0;
    u16 previous_ = 0;
    u16 previous_gamepad_ = 0;
    int gamepads_ = 0;
    std::vector<u32> opened_; // SDL's ids of them, the first one first
    u8 shaking_ = 0;
    u64 shaken_ = 0; // when it was last told, ms
    TouchFrame touch_;
    ViewDrag view_; // of the mouse
    bool touch_screen_ = false; // the mouse stands for a finger
    int forced_controllers_ = 0;
    u8 lx_ = 128, ly_ = 128, rx_ = 128, ry_ = 128, l2_ = 0, r2_ = 0;
};

} // namespace txrd2r
