#include "input/touch.hpp"

#include "input/key_bindings.hpp"
#include "input/pad.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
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
constexpr float kLevel = 1.5f; // degrees around level that count as straight ahead
constexpr std::array<float, 3> kGyroDegrees{45, 30, 20};

TouchControl control(Id id, float x, float y, float across, float down, float reach, u16 buttons, u32 functions = 0)
{
    return {id, {x, y}, across, down, reach, buttons, functions};
}

struct SettingWords {
    const char *key, *name, *help;
    std::array<const char*, 3> values;
};
constexpr std::array<SettingWords, TouchSettings::kRows> kSettings{{
    {"steering", "STEERING", "TOUCH: two buttons. GYRO: turn the phone.", {"TOUCH", "SLIDER", "GYRO"}},
    {"gyro", "GYRO TURN", "How far to turn the phone for full lock.", {"FAR", "NORMAL", "SHORT"}},
}};

} // namespace

const char* TouchSettings::name(Row row) { return row < kRows ? kSettings[static_cast<std::size_t>(row)].name : ""; }
const char* TouchSettings::help(Row row) { return row < kRows ? kSettings[static_cast<std::size_t>(row)].help : ""; }
const char* TouchSettings::text(Row row, int value)
{
    return row < kRows && value >= 0 && value < 3 ? kSettings[static_cast<std::size_t>(row)].values[static_cast<std::size_t>(value)] : "";
}

void TouchSettings::step(Row row, int by)
{
    int& v = row == kSteering ? steering : gyro_turn;
    v = ((v + by) % 3 + 3) % 3;
}

float TouchSettings::gyro_degrees() const { return kGyroDegrees[static_cast<std::size_t>(std::clamp(gyro_turn, 0, 2))]; }

std::string TouchSettings::to_text() const
{
    std::string out;
    for (const Row row : {kSteering, kGyroTurn}) out += std::string(kSettings[static_cast<std::size_t>(row)].key) + " = " + text(row, value(row)) + "\n";
    return out;
}

bool TouchSettings::read(const std::string& name, const std::string& value)
{
    for (const Row row : {kSteering, kGyroTurn}) {
        if (name != kSettings[static_cast<std::size_t>(row)].key) continue;
        for (int v = 0; v < 3; ++v)
            if (value == text(row, v)) (row == kSteering ? steering : gyro_turn) = v;
        return true;
    }
    return false;
}

void TouchControls::set_window(float width)
{
    if (width == width_ && !controls_.empty()) return;
    width_ = width;
    lay_out();
}

void TouchControls::set_steering(TouchSettings::Steering choice, std::optional<float> gyro)
{
    const bool same = choice == choice_ && gyro.has_value() == gyro_.has_value();
    choice_ = choice;
    gyro_ = gyro;
    if (same || controls_.empty() || in_menu()) return;
    for (auto& [id, f] : fingers_) // the pedals stay as they are
        if (f.on == Finger::On::Steer || f.on == Finger::On::Sides) f.on = Finger::On::Nothing;
    struck_ = 0;
    struck_side_ = 0;
    steer_.reset();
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
    struck_side_ = 0;
    lay_out();
}

// The menus' picture is 4:3 in the middle: on a phone all of it is free, with the buttons beside it.
void TouchControls::lay_out()
{
    controls_.clear();
    const float r = width_; // the right edge
    const auto key = [](KeyFunction f) { return key_function_bit(f); };
    if (in_menu()) {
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
        if (use_ == TouchUse::Pause) controls_.push_back(control(Id::Steering, 0.215f, 0.345f, 0.135f, 0.095f, 1.1f, 0));
    } else if (use_ == TouchUse::Drive || use_ == TouchUse::DriveManual) {
        controls_ = {
            control(Id::Accel, r - 0.165f, 0.74f, 0.125f, 0.125f, 1.5f, 0, key(KeyFunction::Accel)),
            control(Id::Brake, r - 0.385f, 0.84f, 0.085f, 0.085f, 1.4f, 0, key(KeyFunction::Brake)),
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
        if (choice_ == TouchSettings::kSlider) {
            controls_.push_back(control(Id::Steer, 0.27f, 0.74f, 0.24f, 0.06f, 1, 0));
            steer_middle_ = controls_.back().at;
        } else if (choice_ == TouchSettings::kTouch || !gyro_) {
            controls_.push_back(control(Id::SteerLeft, 0.13f, 0.77f, 0.1f, 0.1f, 1, 0));
            controls_.push_back(control(Id::SteerRight, 0.36f, 0.77f, 0.1f, 0.1f, 1, 0));
        }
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
        if (c.id == Id::Steer || c.id == Id::SteerLeft || c.id == Id::SteerRight) continue;
        const float x = (p.x - c.at.x) / (c.across * c.reach), y = (p.y - c.at.y) / (c.down * c.reach);
        const bool round = c.across == c.down;
        if (round ? x * x + y * y <= 1 : std::fabs(x) <= 1 && std::fabs(y) <= 1) hits |= 1u << i;
    }
    return hits;
}

// Everything left of the line between the two buttons is the left one, so that a thumb needn't look for them.
int TouchControls::side(TouchPoint p) const
{
    const TouchControl *left = find(Id::SteerLeft), *right = find(Id::SteerRight);
    if (!left || !right) return 0;
    return p.x < (left->at.x + right->at.x) / 2 ? -1 : 1;
}

int TouchControls::sides() const
{
    bool left = false, right = false;
    for (const auto& [id, f] : fingers_)
        if (f.on == Finger::On::Sides) (side(f.now) < 0 ? left : right) = true;
    return static_cast<int>(right) - static_cast<int>(left);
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
    } else if (!in_menu()) {
        const bool taken = std::ranges::any_of(fingers_, [](const auto& other) { return other.second.on == Finger::On::Steer; });
        // Right of the middle a finger beside the pedals may still slide onto one.
        if (p.x >= width_ / 2) f.on = Finger::On::Buttons;
        else if (p.y < kSteerTop) f.on = Finger::On::Nothing;
        else if (find(Id::SteerLeft)) {
            f.on = Finger::On::Sides;
            struck_side_ = side(p);
        } else f.on = find(Id::Steer) && !taken ? Finger::On::Steer : Finger::On::Nothing;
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
    } else if (f.on == Finger::On::Picture && in_menu()) {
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
    } else if (f.on == Finger::On::Picture && in_menu() && !f.swiped) {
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
    struck_side_ = 0;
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
    if (id == Id::SteerLeft || id == Id::SteerRight)
        return std::ranges::any_of(fingers_, [&](const auto& f) { return f.second.on == Finger::On::Sides && (side(f.second.now) < 0) == (id == Id::SteerLeft); });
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
        // Once for a finger, not for as long as it is down.
        if (controls_[i].id == Id::Steering) out.next_steering = !std::exchange(steering_held_, true);
    }
    out.buttons |= std::exchange(struck_dpad_, u16{0});
    if (!pressed(Id::Steering)) steering_held_ = false;
    if (find(Id::SteerLeft)) {
        const bool any = std::ranges::any_of(fingers_, [](const auto& f) { return f.second.on == Finger::On::Sides; });
        const int struck_side = std::exchange(struck_side_, 0);
        if (any) out.steer = static_cast<float>(sides());
        else if (struck_side != 0) out.steer = static_cast<float>(struck_side);
    } else if (!in_menu() && use_ != TouchUse::Skip && choice_ == TouchSettings::kGyro) {
        out.steer = gyro_;
    } else {
        out.steer = steer_;
    }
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

void TiltSteering::step(const Axes& pull, const std::optional<Axes>& turning, float seconds)
{
    const auto length = [](const Axes& v) { return std::hypot(v[0], v[1], v[2]); };
    const float weight = length(pull);
    if (weight < 1) return; // no reading yet, or falling
    const Axes to{pull[0] / weight, pull[1] / weight, pull[2] / weight};
    if (!up_) {
        up_ = to;
        return;
    }
    Axes up = *up_;
    if (turning) { // what stands still turns the other way for the phone
        const Axes& w = *turning;
        up = {up[0] + (up[1] * w[2] - up[2] * w[1]) * seconds, up[1] + (up[2] * w[0] - up[0] * w[2]) * seconds, up[2] + (up[0] * w[1] - up[1] * w[0]) * seconds};
    }
    const float share = 1 - std::exp(-seconds / (turning ? 0.5f : 0.06f));
    for (std::size_t i = 0; i < 3; ++i) up[i] += (to[i] - up[i]) * share;
    const float far = length(up);
    if (far < 0.01f) up = to;
    else
        for (float& v : up) v /= far;
    up_ = up;
}

std::optional<float> TiltSteering::steer(bool flipped, float full_lock_degrees) const
{
    if (!up_) return std::nullopt;
    // Turned to the right the screen's right edge sinks, which is the phone's top or its foot.
    const float sunk = flipped ? -(*up_)[1] : (*up_)[1];
    const float degrees = std::asin(std::clamp(sunk, -1.0f, 1.0f)) * 180 / std::numbers::pi_v<float>;
    const float far = std::clamp((std::fabs(degrees) - kLevel) / (full_lock_degrees - kLevel), 0.0f, 1.0f);
    return std::copysign(far, degrees);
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
