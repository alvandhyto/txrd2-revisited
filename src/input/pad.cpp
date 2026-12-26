#include "input/pad.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <utility>

namespace txrd2r {

namespace {

u16 gamepad_to_button(Uint8 button)
{
    switch (button) {
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return kPadUp;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return kPadDown;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return kPadLeft;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return kPadRight;
    case SDL_GAMEPAD_BUTTON_START: return kPadStart;
    case SDL_GAMEPAD_BUTTON_BACK: return kPadSelect;
    case SDL_GAMEPAD_BUTTON_SOUTH: return kPadCross;
    case SDL_GAMEPAD_BUTTON_EAST: return kPadCircle;
    case SDL_GAMEPAD_BUTTON_NORTH: return kPadTriangle;
    case SDL_GAMEPAD_BUTTON_WEST: return kPadSquare;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return kPadL1;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return kPadR1;
    case SDL_GAMEPAD_BUTTON_LEFT_STICK: return kPadL3;
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return kPadR3;
    default: return 0;
    }
}

} // namespace

void PadInput::handle_event(const SDL_Event& e)
{
    switch (e.type) {
    case SDL_EVENT_KEY_DOWN:
        if (e.key.key == SDLK_V && (e.key.mod & (SDL_KMOD_GUI | SDL_KMOD_CTRL)) != 0) {
            if (char* text = SDL_GetClipboardText()) {
                pasted_ = text;
                SDL_free(text);
            }
            break;
        }
        // Keys are tracked, not buttons: with two keys on one button, releasing one must not release the button.
        if (keys_held_.insert(e.key.key).second) key_pressed_ = e.key.key;
        keyboard_ = true;
        break;
    case SDL_EVENT_KEY_UP: keys_held_.erase(e.key.key); break;
    case SDL_EVENT_WINDOW_FOCUS_LOST: keys_held_.clear(); break; // the key-up events go to another window
    case SDL_EVENT_GAMEPAD_ADDED:
        if (SDL_OpenGamepad(e.gdevice.which)) {
            ++gamepads_;
            opened_.push_back(e.gdevice.which);
        }
        break;
    case SDL_EVENT_GAMEPAD_REMOVED:
        if (gamepads_ > 0) --gamepads_;
        std::erase(opened_, e.gdevice.which);
        if (gamepads_ == 0) keyboard_ = true;
        break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
        // SDL axes are -32768..32767; the PS2's are 0..255 with 128 at rest.
        const u8 v = static_cast<u8>((static_cast<int>(e.gaxis.value) + 32768) >> 8);
        if (e.gaxis.value > 16384 || e.gaxis.value < -16384) keyboard_ = false; // not a stick that rests off its middle
        if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX) lx_ = v;
        if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY) ly_ = v;
        if (e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHTX) rx_ = v;
        if (e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHTY) ry_ = v;
        // Triggers go from 0 to 32767. They stand for L2 and R2, which are down from an eighth of the way on (ours).
        const auto trigger = [&](u8& travel, u16 button) {
            travel = static_cast<u8>(std::max<int>(e.gaxis.value, 0) >> 7);
            gamepad_ = static_cast<u16>(travel < 32 ? gamepad_ & ~button : gamepad_ | button);
        };
        if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER) trigger(l2_, kPadL2);
        if (e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) trigger(r2_, kPadR2);
        break;
    }
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        gamepad_ |= gamepad_to_button(e.gbutton.button);
        keyboard_ = false;
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
        gamepad_ &= static_cast<u16>(~gamepad_to_button(e.gbutton.button));
        break;
    default:
        break;
    }
}

void PadInput::shake(u8 power)
{
    constexpr u32 kLasts = 500; // ms, so that it stops by itself if the game does
    if (keyboard_) power = 0;
    const u64 now = SDL_GetTicks();
    if (opened_.empty() || (power == shaking_ && (power == 0 || now < shaken_ + kLasts / 2))) return;
    if (SDL_Gamepad* pad = SDL_GetGamepadFromID(opened_.front())) SDL_RumbleGamepad(pad, static_cast<Uint16>(power * 257), 0, kLasts);
    shaking_ = power;
    shaken_ = now;
}

void PadInput::set_touch(const TouchFrame& frame)
{
    touch_ = frame;
    if (frame.buttons != 0 || frame.functions != 0 || frame.steer) keyboard_ = false; // the menus show the pad's buttons, as ours do
}

PadState PadInput::next_frame()
{
    PadState s;
    u16 keyboard = 0;
    for (const u32 key : keys_held_) {
        keyboard = static_cast<u16>(keyboard | bindings_.menu_buttons(key));
        s.key_functions |= bindings_.functions(key);
    }
    s.key_pressed = key_pressed_;
    key_pressed_ = 0;
    s.pasted = std::exchange(pasted_, {});
    s.keyboard = keyboard_;
    s.key_functions |= touch_.functions;
    s.held = static_cast<u16>(keyboard | gamepad_ | injected_ | touch_.buttons);
    s.pressed = static_cast<u16>(s.held & ~previous_);
    s.released = static_cast<u16>(previous_ & ~s.held);
    previous_ = s.held;
    s.gamepad = static_cast<u16>(gamepad_ | injected_);
    s.gamepad_pressed = static_cast<u16>(s.gamepad & ~previous_gamepad_);
    previous_gamepad_ = s.gamepad;
    if (gamepad_ & kPadL2) s.l2 = l2_;
    if (gamepad_ & kPadR2) s.r2 = r2_;
    injected_ = 0;
    s.lx = touch_.steer ? stick_for_steering(*touch_.steer) : lx_;
    s.ly = ly_;
    s.rx = rx_;
    s.ry = ry_;
    touch_ = {};
    s.controllers = static_cast<u8>(forced_controllers_ ? forced_controllers_ : (gamepads_ >= 2 ? 2 : 1));
    return s;
}

} // namespace txrd2r
