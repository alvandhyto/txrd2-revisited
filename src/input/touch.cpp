#include "input/touch.hpp"

#include "input/key_bindings.hpp"
#include "input/pad.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace txrd2r {

namespace {

using Id = TouchControl::Id;

constexpr float kDeadMiddle = 0.035f; // of the d-pad
constexpr float kTapSlack = 0.045f;   // a finger that moves less than this taps
constexpr float kSwipeStep = 0.11f;   // from one step of a swipe to the next
constexpr int kPauseFrames = 8;       // PAUSE counts once it has been held for four
constexpr float kSteerTop = 0.24f;    // the steering's part of the screen starts under the row of small buttons
constexpr std::size_t kMostSwipes = 4;

TouchControl control(Id id, float x, float y, float across, float down, float reach, u16 buttons, u32 functions = 0)
{
    return {id, {x, y}, across, down, reach, buttons, functions};
}

} // namespace

void TouchControls::set_window(float width)
{
    if (width == width_ && !controls_.empty()) return;
    width_ = width;
    lay_out();
}

void TouchControls::set_use(TouchUse use)
{
    if (use == use_ && !controls_.empty()) return;
    use_ = use;
    for (auto& [id, f] : fingers_) f.on = Finger::On::Nothing;
    struck_ = 0;
    struck_dpad_ = 0;
    swipes_.clear();
    tap_.reset();
    skip_ = false;
    steer_.reset();
    lay_out();
}

// The menus' picture is 4:3 in the middle: on a phone all of it is free, with the buttons beside it.
void TouchControls::lay_out()
{
    controls_.clear();
    const float r = width_; // the right edge
    const auto key = [](KeyFunction f) { return key_function_bit(f); };
    if (use_ == TouchUse::Menu) {
        controls_ = {
            control(Id::DPad, 0.215f, 0.70f, 0.165f, 0.165f, 1.25f, 0),
            control(Id::L2, 0.135f, 0.10f, 0.065f, 0.045f, 1.35f, kPadL2),
            control(Id::L1, 0.305f, 0.10f, 0.065f, 0.045f, 1.35f, kPadL1),
            control(Id::R1, r - 0.305f, 0.10f, 0.065f, 0.045f, 1.35f, kPadR1),
            control(Id::R2, r - 0.135f, 0.10f, 0.065f, 0.045f, 1.35f, kPadR2),
            control(Id::Start, r - 0.22f, 0.245f, 0.085f, 0.045f, 1.35f, kPadStart),
            control(Id::Ok, r - 0.155f, 0.80f, 0.095f, 0.095f, 1.2f, kPadCross),
            control(Id::Back, r - 0.31f, 0.62f, 0.08f, 0.08f, 1.2f, kPadTriangle),
        };
    } else if (use_ == TouchUse::Drive || use_ == TouchUse::DriveManual) {
        controls_ = {
            control(Id::Steer, 0.27f, 0.74f, 0.22f, 0.07f, 1, 0),
            control(Id::Accel, r - 0.165f, 0.74f, 0.125f, 0.125f, 1.5f, 0, key(KeyFunction::Accel)),
            control(Id::Brake, r - 0.37f, 0.84f, 0.085f, 0.085f, 1.4f, 0, key(KeyFunction::Brake)),
            control(Id::SideBrake, r - 0.19f, 0.49f, 0.08f, 0.08f, 1.4f, 0, key(KeyFunction::SideBrake)),
            control(Id::Light, 0.135f, 0.10f, 0.055f, 0.045f, 1.3f, 0, key(KeyFunction::Light)),
            control(Id::Passing, 0.29f, 0.10f, 0.055f, 0.045f, 1.3f, 0, key(KeyFunction::Passing)),
            control(Id::Pause, r - 0.135f, 0.10f, 0.055f, 0.045f, 1.3f, kPadStart, key(KeyFunction::Pause)),
            control(Id::View, r - 0.29f, 0.10f, 0.055f, 0.045f, 1.3f, 0, key(KeyFunction::ViewChange)),
            control(Id::BackView, r - 0.29f, 0.23f, 0.055f, 0.045f, 1.3f, 0, key(KeyFunction::BackView)),
        };
        if (use_ == TouchUse::DriveManual) {
            controls_.push_back(control(Id::ShiftUp, r - 0.375f, 0.42f, 0.06f, 0.06f, 1.3f, 0, key(KeyFunction::ShiftUp)));
            controls_.push_back(control(Id::ShiftDown, r - 0.375f, 0.60f, 0.06f, 0.06f, 1.3f, 0, key(KeyFunction::ShiftDown)));
        }
        steer_middle_ = controls_.front().at;
    }
}

const TouchControl* TouchControls::find(Id id) const
{
    const auto at = std::ranges::find(controls_, id, &TouchControl::id);
    return at == controls_.end() ? nullptr : &*at;
}

// A finger between two pedals presses both: gas with the hand brake, for one, needs no second thumb.
u32 TouchControls::hit(TouchPoint p) const
{
    u32 hits = 0;
    for (std::size_t i = 0; i < controls_.size(); ++i) {
        const TouchControl& c = controls_[i];
        if (c.id == Id::Steer) continue;
        const float x = (p.x - c.at.x) / (c.across * c.reach), y = (p.y - c.at.y) / (c.down * c.reach);
        const bool round = c.across == c.down;
        if (round ? x * x + y * y <= 1 : std::fabs(x) <= 1 && std::fabs(y) <= 1) hits |= 1u << i;
    }
    return hits;
}

u16 TouchControls::direction(TouchPoint from, TouchPoint p)
{
    const float x = p.x - from.x, y = p.y - from.y;
    if (std::hypot(x, y) < kDeadMiddle) return 0;
    if (std::fabs(x) > std::fabs(y)) return x < 0 ? kPadLeft : kPadRight;
    return y < 0 ? kPadUp : kPadDown;
}

void TouchControls::press(Finger& f)
{
    if (f.on == Finger::On::Buttons) struck_ |= hit(f.now);
    else if (const TouchControl* pad = find(Id::DPad); f.on == Finger::On::DPad && pad) struck_dpad_ |= direction(pad->at, f.now);
}

void TouchControls::finger_down(u64 finger, TouchPoint p)
{
    Finger& f = fingers_[finger];
    f = {Finger::On::Picture, p, p};
    if (use_ == TouchUse::Skip) {
        skip_ = true;
        return;
    }
    if (const u32 hits = hit(p)) {
        const TouchControl* pad = find(Id::DPad);
        f.on = pad && (hits & 1u) ? Finger::On::DPad : Finger::On::Buttons; // the d-pad is the first of its layout
        press(f);
    } else if (find(Id::Steer)) {
        const bool taken = std::ranges::any_of(fingers_, [](const auto& other) { return other.second.on == Finger::On::Steer; });
        // Right of the middle a finger beside the pedals may still slide onto one.
        f.on = p.x >= width_ / 2 ? Finger::On::Buttons : taken || p.y < kSteerTop ? Finger::On::Nothing : Finger::On::Steer;
        if (f.on != Finger::On::Steer) return;
        steer_middle_ = p;
        steer_ = 0.0f;
    }
}

void TouchControls::finger_moved(u64 finger, TouchPoint p)
{
    const auto it = fingers_.find(finger);
    if (it == fingers_.end()) return;
    Finger& f = it->second;
    f.now = p;
    if (f.on == Finger::On::Steer) {
        // Beyond full lock the middle comes along, so that the way back begins at once.
        steer_middle_.x = std::clamp(steer_middle_.x, p.x - kFullLock, p.x + kFullLock);
        steer_ = (p.x - steer_middle_.x) / kFullLock;
    } else if (f.on == Finger::On::Picture && use_ == TouchUse::Menu) {
        if (!f.swiped && std::hypot(p.x - f.start.x, p.y - f.start.y) >= kTapSlack) f.swiped = true;
        while (std::hypot(p.x - f.start.x, p.y - f.start.y) >= kSwipeStep) {
            const float x = p.x - f.start.x, y = p.y - f.start.y;
            const bool across = std::fabs(x) > std::fabs(y);
            // The finger pulls what is there along: to the left comes what stands at the right.
            const u16 way = across ? (x < 0 ? kPadRight : kPadLeft) : (y < 0 ? kPadDown : kPadUp);
            if (swipes_.size() < kMostSwipes) swipes_.push_back(way);
            if (across) f.start = {f.start.x + std::copysign(kSwipeStep, x), p.y};
            else f.start = {p.x, f.start.y + std::copysign(kSwipeStep, y)};
        }
    } else {
        press(f);
    }
}

void TouchControls::finger_up(u64 finger)
{
    const auto it = fingers_.find(finger);
    if (it == fingers_.end()) return;
    const Finger f = it->second;
    fingers_.erase(it);
    if (f.on == Finger::On::Steer) {
        steer_.reset();
        if (const TouchControl* c = find(Id::Steer)) steer_middle_ = c->at;
    } else if (f.on == Finger::On::Picture && use_ == TouchUse::Menu && !f.swiped) {
        tap_ = f.now;
    }
}

void TouchControls::lift_all()
{
    fingers_.clear();
    struck_ = 0;
    struck_dpad_ = 0;
    swipes_.clear();
    tap_.reset();
    skip_ = false;
    steer_.reset();
    if (const TouchControl* c = find(Id::Steer)) steer_middle_ = c->at;
}

void TouchControls::pause() { pause_frames_ = kPauseFrames; }

u16 TouchControls::dpad() const
{
    u16 ways = 0;
    if (const TouchControl* pad = find(Id::DPad))
        for (const auto& [id, f] : fingers_)
            if (f.on == Finger::On::DPad) ways |= direction(pad->at, f.now);
    return ways;
}

bool TouchControls::pressed(Id id) const
{
    if (id == Id::Steer) return steer_.has_value();
    if (id == Id::DPad) return dpad() != 0;
    u32 hits = 0;
    for (const auto& [finger, f] : fingers_)
        if (f.on == Finger::On::Buttons) hits |= hit(f.now);
    for (std::size_t i = 0; i < controls_.size(); ++i)
        if (controls_[i].id == id) return (hits >> i & 1u) != 0;
    return false;
}

TouchPoint TouchControls::steering_middle() const { return steer_middle_; }

TouchFrame TouchControls::next_frame()
{
    TouchFrame out;
    for (auto& [id, f] : fingers_) press(f);
    const u32 struck = std::exchange(struck_, 0u);
    for (std::size_t i = 0; i < controls_.size(); ++i) {
        if (!(struck >> i & 1u)) continue;
        out.buttons |= controls_[i].buttons;
        out.functions |= controls_[i].functions;
    }
    out.buttons |= std::exchange(struck_dpad_, u16{0});
    out.steer = steer_;
    out.tap = std::exchange(tap_, std::nullopt);
    if (std::exchange(skip_, false)) out.buttons |= kPadStart | kPadCross;
    // A step of a swipe is one press, so there is a frame without between two.
    if (swipe_gap_) {
        swipe_gap_ = false;
    } else if (!swipes_.empty()) {
        out.buttons |= swipes_.front();
        swipes_.erase(swipes_.begin());
        swipe_gap_ = true;
    }
    if (pause_frames_ > 0) {
        --pause_frames_;
        if (use_ == TouchUse::Drive || use_ == TouchUse::DriveManual) out.functions |= key_function_bit(KeyFunction::Pause);
        else pause_frames_ = 0;
    }
    return out;
}

u8 stick_for_steering(float steer)
{
    constexpr float kNone = 0.31f, kAll = 0.95f, kStill = 0.03f; // the stick's travel; how little a thumb moves without meaning it
    const float far = std::min(std::fabs(steer), 1.0f);
    if (far < kStill) return 128;
    const float push = 255 * (kNone + (kAll - kNone) * (far - kStill) / (1 - kStill));
    const float at = steer < 0 ? (255 - push) / 2 : (255 + push) / 2;
    return static_cast<u8>(std::clamp(std::lround(at), 0L, 255L));
}

} // namespace txrd2r
