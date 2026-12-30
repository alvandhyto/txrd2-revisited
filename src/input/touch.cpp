#include "input/touch.hpp"

#include "input/key_bindings.hpp"
#include "input/pad.hpp"

#include <algorithm>
#include <charconv>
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
    std::array<const char*, 4> values;
    int count;
};
constexpr std::array<SettingWords, TouchSettings::kRows> kSettings{{
    {"steering", "STEERING", "TOUCH: two buttons. GYRO: turn the phone.", {"TOUCH", "SLIDER", "GYRO"}, 3},
    {"gyro", "GYRO TURN", "How far to turn the phone for full lock.", {"FAR", "NORMAL", "SHORT"}, 3},
    {"touch_opacity", "BUTTON OPACITY", "How clearly the buttons show while driving.", {"40%", "60%", "80%", "100%"}, 4},
    {"", "BUTTON LAYOUT", "Move, resize or hide the driving buttons.", {"EDIT"}, 1},
}};

constexpr std::array<const char*, TouchLayout::kPlaces> kPlaceNames{
    "slider", "left", "right", "accel", "brake", "side_brake", "shift_up", "shift_down", "view", "back_view", "light", "passing", "hazards", "pause",
    "hud_car", "hud_race", "hud_map", "hud_course_bar", "hud_meters", "hud_dials", "hud_bars", "hud_mirror", "hud_fps"};
static_assert(static_cast<std::size_t>(Id::Fps) - static_cast<std::size_t>(Id::Steer) + 1 == TouchLayout::kPlaces);

bool can_be_placed(Id id) { return id >= Id::Steer && id <= Id::Fps; }
bool of_display(Id id) { return id >= Id::Car && id <= Id::Fps; }
std::size_t place_of(Id id) { return static_cast<std::size_t>(id) - static_cast<std::size_t>(Id::Steer); }
// Without these there is no driving, or no way out of a race.
bool can_be_hidden(Id id) { return can_be_placed(id) && id != Id::Steer && id != Id::SteerLeft && id != Id::SteerRight && id != Id::Accel && id != Id::Brake && id != Id::Pause; }

bool in_reach(const TouchControl& c, TouchPoint p, float reach)
{
    const float x = (p.x - c.at.x) / (c.across * reach), y = (p.y - c.at.y) / (c.down * reach);
    return c.across == c.down ? x * x + y * y <= 1 : std::fabs(x) <= 1 && std::fabs(y) <= 1;
}

// Always whole on the screen, also on a narrower one than it was put on.
void put_there(TouchControl& c, const TouchLayout::Place& place, float width)
{
    const float size = static_cast<float>(place.size) / 100;
    c.home = c.at;
    if (place.turned) std::swap(c.across, c.down);
    c.across *= size;
    c.down *= size;
    c.at.x = std::clamp(c.at.x + static_cast<float>(place.x) / 1000, std::min(c.across, width / 2), std::max(width - c.across, width / 2));
    c.at.y = std::clamp(c.at.y + static_cast<float>(place.y) / 1000, std::min(c.down, 0.5f), std::max(1 - c.down, 0.5f));
    c.hidden = place.hidden;
}

// Where the display's parts are on the 640x448 screen, which is 4:3 in the middle of the window.
struct Corners {
    float x0, y0, x1, y1;
};
constexpr std::array<Corners, kHudPieces> kHudCorners{{
    {24, 24, 308, 72},    // the car's name, or the points
    {480, 24, 640, 98},   // times
    {24, 72, 152, 200},   // the course guide
    {24, 200, 48, 424},   // the course bar
    {456, 248, 608, 392}, // the meters from behind
    {156, 312, 424, 426}, // the driver's
    {456, 392, 616, 424}, // tyres and brakes
    {192, 72, 448, 136},  // the mirror
    {},                   // the FPS counter stands by the window's corner
}};
constexpr float kUnitsAcross = 480, kUnitsDown = 448; // to a height of the window

} // namespace

TouchControl hud_control(HudPiece piece, const TouchLayout& layout, float width)
{
    const Id id = static_cast<Id>(static_cast<std::size_t>(Id::Car) + static_cast<std::size_t>(piece));
    const Corners& k = kHudCorners[static_cast<std::size_t>(piece)];
    TouchControl c = piece == HudPiece::Fps ? control(id, 0.232f, 0.026f, 32 / kUnitsDown, 7 / kUnitsDown, 1, 0)
                                            : control(id, width / 2 + ((k.x0 + k.x1) / 2 - 320) / kUnitsAcross, (k.y0 + k.y1) / 2 / kUnitsDown,
                                                      (k.x1 - k.x0) / 2 / kUnitsAcross, (k.y1 - k.y0) / 2 / kUnitsDown, 1, 0);
    put_there(c, layout.places[place_of(id)], width);
    return c;
}

HudMoves hud_moves(const TouchLayout& layout, float width)
{
    HudMoves moves;
    for (std::size_t i = 0; i < kHudPieces; ++i) {
        const TouchControl c = hud_control(static_cast<HudPiece>(i), layout, width);
        const float scale = static_cast<float>(layout.places[place_of(c.id)].size) / 100;
        const float x = 320 + (c.home.x - width / 2) * kUnitsAcross, y = c.home.y * kUnitsDown;
        HudMove& m = moves[i];
        m = {0, 0, scale, c.hidden, layout.places[place_of(c.id)].turned};
        m.right = x + (c.at.x - c.home.x) * kUnitsAcross - m.x_of(x, y); // its middle goes where the control's is
        m.down = y + (c.at.y - c.home.y) * kUnitsDown - m.y_of(x, y);
    }
    return moves;
}

const char* TouchSettings::name(Row row) { return row < kRows ? kSettings[static_cast<std::size_t>(row)].name : ""; }
const char* TouchSettings::help(Row row) { return row < kRows ? kSettings[static_cast<std::size_t>(row)].help : ""; }
const char* TouchSettings::text(Row row, int value)
{
    return row < kRows && value >= 0 && value < kSettings[static_cast<std::size_t>(row)].count ? kSettings[static_cast<std::size_t>(row)].values[static_cast<std::size_t>(value)] : "";
}

void TouchSettings::step(Row row, int by)
{
    if (row >= kLayout) return;
    int& v = row == kSteering ? steering : row == kGyroTurn ? gyro_turn : opacity;
    const int count = kSettings[static_cast<std::size_t>(row)].count;
    v = ((v + by) % count + count) % count;
}

float TouchSettings::gyro_degrees() const { return kGyroDegrees[static_cast<std::size_t>(std::clamp(gyro_turn, 0, 2))]; }

std::string TouchSettings::to_text() const
{
    std::string out;
    for (const Row row : {kSteering, kGyroTurn, kOpacity}) out += std::string(kSettings[static_cast<std::size_t>(row)].key) + " = " + text(row, value(row)) + "\n";
    // Only what was moved: x, y, size and whether it is hidden.
    for (std::size_t i = 0; i < TouchLayout::kPlaces; ++i) {
        const TouchLayout::Place& p = layout.places[i];
        if (p == TouchLayout::Place{}) continue;
        out += std::string("touch_") + kPlaceNames[i] + " = " + std::to_string(p.x) + "," + std::to_string(p.y) + "," + std::to_string(p.size) + (p.hidden ? ",1" : ",0") + (p.turned ? ",1" : "") + "\n";
    }
    return out;
}

bool TouchSettings::read(const std::string& name, const std::string& value)
{
    for (const Row row : {kSteering, kGyroTurn, kOpacity}) {
        if (name != kSettings[static_cast<std::size_t>(row)].key) continue;
        for (int v = 0; v < kSettings[static_cast<std::size_t>(row)].count; ++v)
            if (value == text(row, v)) (row == kSteering ? steering : row == kGyroTurn ? gyro_turn : opacity) = v;
        return true;
    }
    for (std::size_t i = 0; i < TouchLayout::kPlaces; ++i) {
        if (name != std::string("touch_") + kPlaceNames[i]) continue;
        std::array<int, 5> n{}; // the last only where it isn't 0
        const char *at = value.data(), *const end = at + value.size();
        for (std::size_t k = 0; k < n.size(); ++k) {
            const auto [next, wrong] = std::from_chars(at, end, n[k]);
            const bool ends = next == end;
            if (wrong != std::errc{} || (ends ? k < 3 : *next != ',' || k + 1 == n.size())) return true;
            if (ends) break;
            at = next + 1;
        }
        const Id id = static_cast<Id>(static_cast<std::size_t>(Id::Steer) + i);
        layout.places[i] = {std::clamp(n[0], -4000, 4000), std::clamp(n[1], -1000, 1000), std::clamp(n[2], TouchLayout::kLeast, TouchLayout::kMost), n[3] != 0 && can_be_hidden(id), n[4] != 0 && id == Id::CourseBar};
        return true;
    }
    return false;
}

void TouchControls::set_window(float width)
{
    if (width == width_ && laid_out_) return;
    width_ = width;
    lay_out();
}

void TouchControls::set_steering(TouchSettings::Steering choice, std::optional<float> gyro)
{
    const bool same = choice == choice_ && gyro.has_value() == gyro_.has_value();
    choice_ = choice;
    gyro_ = gyro;
    if (same || !laid_out_ || in_menu()) return;
    for (auto& [id, f] : fingers_) // the pedals stay as they are
        if (f.on == Finger::On::Steer || f.on == Finger::On::Sides) f.on = Finger::On::Nothing;
    struck_ = 0;
    struck_side_ = 0;
    steer_.reset();
    lay_out();
}

void TouchControls::set_layout(const TouchLayout& layout)
{
    if (layout == layout_) return;
    layout_ = layout;
    if (laid_out_) lay_out();
}

void TouchControls::show_fps(bool on)
{
    if (on == fps_) return;
    fps_ = on;
    if (laid_out_) lay_out();
}

void TouchControls::set_use(TouchUse use)
{
    if (use == use_ && laid_out_) return; // called every frame: a use without controls must not start over
    use_ = use;
    for (auto& [id, f] : fingers_) f.on = Finger::On::Nothing;
    struck_ = 0;
    struck_dpad_ = 0;
    swipes_.clear();
    tap_.reset();
    view_ = {};
    skip_ = false;
    steer_.reset();
    struck_side_ = 0;
    chosen_.reset();
    sure_ = false;
    lay_out();
}

// The menus' picture is 4:3 in the middle: on a phone all of it is free, with the buttons beside it.
void TouchControls::lay_out()
{
    laid_out_ = true;
    controls_.clear();
    const float r = width_; // the right edge
    const auto key = [](KeyFunction f) { return key_function_bit(f); };
    if (use_ == TouchUse::PhotoAlone) return;
    if (use_ == TouchUse::Photo) {
        controls_ = {
            control(Id::DPad, 0.215f, 0.70f, 0.165f, 0.165f, 1.25f, 0),
            control(Id::Ok, r - 0.155f, 0.80f, 0.095f, 0.095f, 1.2f, kPadCross),
            control(Id::Back, r - 0.31f, 0.62f, 0.08f, 0.08f, 1.2f, kPadTriangle),
            control(Id::Hide, r - 0.18f, 0.10f, 0.095f, 0.045f, 1.35f, kPadSquare),
        };
    } else if (in_menu()) {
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
    } else if (use_ == TouchUse::Skip) {
        controls_ = {control(Id::Skip, r - 0.22f, 0.10f, 0.085f, 0.045f, 1.35f, 0)}; // the whole screen does the same
    } else if (use_ != TouchUse::Watch) {
        controls_ = {
            control(Id::Accel, r - 0.165f, 0.74f, 0.125f, 0.125f, 1.5f, 0, key(KeyFunction::Accel)),
            control(Id::Brake, r - 0.385f, 0.84f, 0.085f, 0.085f, 1.4f, 0, key(KeyFunction::Brake)),
            control(Id::SideBrake, r - 0.19f, 0.49f, 0.08f, 0.08f, 1.4f, 0, key(KeyFunction::SideBrake)),
            control(Id::Light, 0.135f, 0.10f, 0.055f, 0.045f, 1.3f, 0, key(KeyFunction::Light)),
            control(Id::Passing, 0.29f, 0.10f, 0.055f, 0.045f, 1.3f, 0, key(KeyFunction::Passing)),
            control(Id::Hazards, 0.135f, 0.23f, 0.055f, 0.045f, 1.3f, 0, key(KeyFunction::Hazards)),
            control(Id::Pause, r - 0.135f, 0.10f, 0.055f, 0.045f, 1.3f, kPadStart, key(KeyFunction::Pause)),
            control(Id::View, r - 0.29f, 0.10f, 0.055f, 0.045f, 1.3f, 0, key(KeyFunction::ViewChange)),
            control(Id::BackView, r - 0.29f, 0.23f, 0.055f, 0.045f, 1.3f, 0, key(KeyFunction::BackView)),
        };
        if (use_ != TouchUse::Drive) { // the editor has them always
            controls_.push_back(control(Id::ShiftUp, r - 0.375f, 0.42f, 0.06f, 0.06f, 1.3f, 0, key(KeyFunction::ShiftUp)));
            controls_.push_back(control(Id::ShiftDown, r - 0.375f, 0.60f, 0.06f, 0.06f, 1.3f, 0, key(KeyFunction::ShiftDown)));
        }
        if (choice_ == TouchSettings::kSlider) {
            controls_.push_back(control(Id::Steer, 0.27f, 0.74f, 0.24f, 0.06f, 1, 0));
        } else if (choice_ == TouchSettings::kTouch || !gyro_) {
            controls_.push_back(control(Id::SteerLeft, 0.13f, 0.77f, 0.1f, 0.1f, 1, 0));
            controls_.push_back(control(Id::SteerRight, 0.36f, 0.77f, 0.1f, 0.1f, 1, 0));
        }
        for (TouchControl& c : controls_) {
            const TouchLayout::Place& place = layout_.places[place_of(c.id)];
            put_there(c, place, width_);
            if (c.id != Id::Steer) continue;
            steer_middle_ = c.at;
            full_lock_ = kFullLock * static_cast<float>(place.size) / 100;
        }
        if (use_ != TouchUse::Edit) {
            std::erase_if(controls_, [](const TouchControl& c) { return c.hidden; });
        } else {
            for (std::size_t i = 0; i < kHudPieces; ++i)
                if (const HudPiece piece = static_cast<HudPiece>(i); piece != HudPiece::Fps || fps_) controls_.push_back(hud_control(piece, layout_, width_));
            const float middle = width_ / 2, y = 0.51f; // where nothing else is to begin with
            for (const TouchControl& c : {control(Id::Smaller, middle - 0.48f, y, 0.06f, 0.045f, 1.15f, 0), control(Id::Bigger, middle - 0.33f, y, 0.06f, 0.045f, 1.15f, 0),
                                          control(Id::Hide, middle - 0.14f, y, 0.095f, 0.045f, 1.1f, 0), control(Id::Reset, middle + 0.14f, y, 0.115f, 0.045f, 1.1f, 0),
                                          control(Id::Done, middle + 0.41f, y, 0.095f, 0.045f, 1.15f, 0)})
                controls_.push_back(c);
            if (chosen_ == Id::CourseBar) controls_.push_back(control(Id::Turn, middle, y - 0.11f, 0.095f, 0.045f, 1.1f, 0));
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
        if (in_reach(c, p, c.reach)) hits |= 1u << i;
    }
    return hits;
}

// The nearer of the two buttons, so that a thumb needn't look for them.
int TouchControls::side(TouchPoint p) const
{
    const TouchControl *left = find(Id::SteerLeft), *right = find(Id::SteerRight);
    if (!left || !right) return 0;
    return std::hypot(p.x - left->at.x, p.y - left->at.y) < std::hypot(p.x - right->at.x, p.y - right->at.y) ? -1 : 1;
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
    if (use_ == TouchUse::Watch) {
        f.on = Finger::On::Nothing;
        return;
    }
    if (use_ == TouchUse::Edit) {
        f.on = Finger::On::Nothing;
        const auto own = std::ranges::find_if(controls_, [&](const TouchControl& c) { return !can_be_placed(c.id) && in_reach(c, p, c.reach); });
        if (own != controls_.end()) {
            f.on = Finger::On::Buttons;
            press_editor(own->id);
            return;
        }
        sure_ = false;
        const bool moving = std::ranges::any_of(fingers_, [](const auto& other) { return other.second.on == Finger::On::Move; });
        if (moving) { // the second finger sets the size
            for (auto& [id, other] : fingers_)
                if (other.on == Finger::On::Move) {
                    other.on = Finger::On::Pinch;
                    pinch_from_ = std::max(std::hypot(p.x - other.now.x, p.y - other.now.y), 0.05f);
                }
            f.on = Finger::On::Pinch;
            size_from_ = chosen_place() ? chosen_place()->size : 100;
            return;
        }
        if (std::ranges::any_of(fingers_, [](const auto& other) { return other.second.on == Finger::On::Pinch; })) return;
        // A button under the finger, else a part of the display, else a button close by.
        const TouchControl* nearest = nullptr;
        const auto look = [&](bool display, float reach) {
            const auto far = [&](const TouchControl& of) { return std::hypot(p.x - of.at.x, p.y - of.at.y); };
            for (const TouchControl& c : controls_)
                if (can_be_placed(c.id) && of_display(c.id) == display && in_reach(c, p, reach) && (!nearest || far(c) < far(*nearest))) nearest = &c;
            return nearest != nullptr;
        };
        if (!look(false, 1) && !look(true, 1)) look(false, 1.25f);
        if (!nearest) {
            chosen_.reset();
            lay_out();
            return;
        }
        chosen_ = nearest->id;
        grip_ = {nearest->at.x - p.x, nearest->at.y - p.y};
        lay_out(); // TURN comes and goes
        f.on = Finger::On::Move;
        return;
    }
    const TouchControl *const slider = find(Id::Steer), *const left = find(Id::SteerLeft), *const right = find(Id::SteerRight);
    const auto on = [&](const TouchControl* c) { return c && in_reach(*c, p, 1); };
    const auto right_half = [&](float x) { return x >= width_ / 2; };
    // The buttons themselves come first. Beside them the whole half of the screen steers, unless there is one button in each.
    if (const u32 hits = on(left) || on(right) || on(slider) ? 0 : hit(p)) {
        const TouchControl* pad = find(Id::DPad);
        f.on = pad && (hits & 1u) ? Finger::On::DPad : Finger::On::Buttons; // the d-pad is the first of its layout
        press(f);
    } else if (!in_menu()) {
        const bool taken = std::ranges::any_of(fingers_, [](const auto& other) { return other.second.on == Finger::On::Steer; });
        const bool low = p.y >= kSteerTop;
        f.on = Finger::On::Buttons; // beside everything it may still slide onto a pedal
        if (left && right) {
            const bool together = right_half(left->at.x) == right_half(right->at.x);
            const bool near = in_reach(*left, p, 1.5f) || in_reach(*right, p, 1.5f);
            if (on(left) || on(right) || (together ? low && right_half(p.x) == right_half(left->at.x) : near)) {
                f.on = Finger::On::Sides;
                struck_side_ = side(p);
            }
        } else if (slider && !taken && (on(slider) || (low && right_half(p.x) == right_half(slider->at.x)))) {
            f.on = Finger::On::Steer;
        }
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
    if (in_photo() && f.on == Finger::On::Picture) return drag_view(finger, p);
    f.now = p;
    if (f.on == Finger::On::Steer) {
        // Beyond full lock the middle comes along, so that the way back begins at once.
        steer_middle_.x = std::clamp(steer_middle_.x, p.x - full_lock_, p.x + full_lock_);
        steer_ = (p.x - steer_middle_.x) / full_lock_;
    } else if (f.on == Finger::On::Move) {
        drag(p);
    } else if (f.on == Finger::On::Pinch) {
        pinch();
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

// One finger turns, two move and pinch. A finger that has only just begun may still be a tap.
void TouchControls::drag_view(u64 finger, TouchPoint to)
{
    Finger& f = fingers_[finger];
    const TouchPoint from = f.now;
    const Finger* other = nullptr;
    for (const auto& [id, o] : fingers_)
        if (id != finger && o.on == Finger::On::Picture) other = &o;
    if (!f.swiped && !other && std::hypot(to.x - f.start.x, to.y - f.start.y) < kTapSlack) return;
    f.swiped = true;
    f.now = to;
    const float x = to.x - from.x, y = to.y - from.y;
    if (!other) {
        view_.turn_x += x;
        view_.turn_y += y;
        return;
    }
    for (auto& [id, o] : fingers_)
        if (o.on == Finger::On::Picture) o.swiped = true; // neither taps now
    view_.move_x += x / 2; // their middle
    view_.move_y += y / 2;
    const auto apart = [&](TouchPoint p) { return std::max(std::hypot(p.x - other->now.x, p.y - other->now.y), 0.05f); };
    view_.closer += std::log(apart(to) / apart(from));
}

void TouchControls::finger_up(u64 finger)
{
    const auto it = fingers_.find(finger);
    if (it == fingers_.end()) return;
    const Finger f = it->second;
    fingers_.erase(it);
    if (f.on == Finger::On::Pinch) // the other one lets go too, or the control would jump to it
        for (auto& [id, other] : fingers_)
            if (other.on == Finger::On::Pinch) other.on = Finger::On::Nothing;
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
    view_ = {};
    skip_ = false;
    steer_.reset();
    struck_side_ = 0;
    if (const TouchControl* c = find(Id::Steer)) steer_middle_ = c->at;
}

TouchLayout::Place* TouchControls::chosen_place() { return chosen_ ? &layout_.places[place_of(*chosen_)] : nullptr; }

void TouchControls::drag(TouchPoint to)
{
    const TouchControl* c = chosen_ ? find(*chosen_) : nullptr;
    if (!c) return;
    TouchLayout::Place& place = *chosen_place();
    const TouchPoint before = c->at;
    const float x = std::clamp(to.x + grip_.x, c->across, std::max(width_ - c->across, c->across)), y = std::clamp(to.y + grip_.y, c->down, std::max(1 - c->down, c->down));
    const TouchPoint home = c->home;
    if (x != before.x) place.x = static_cast<int>(std::lround(1000 * (x - home.x)));
    if (y != before.y) place.y = static_cast<int>(std::lround(1000 * (y - home.y)));
    lay_out();
}

void TouchControls::resize(int percent)
{
    TouchLayout::Place* const place = chosen_place();
    if (!place) return;
    place->size = std::clamp(percent, TouchLayout::kLeast, TouchLayout::kMost);
    lay_out();
}

void TouchControls::pinch()
{
    std::vector<TouchPoint> at;
    for (const auto& [id, f] : fingers_)
        if (f.on == Finger::On::Pinch) at.push_back(f.now);
    if (at.size() != 2) return;
    const float apart = std::hypot(at[0].x - at[1].x, at[0].y - at[1].y);
    resize(5 * static_cast<int>(std::lround(static_cast<float>(size_from_) * apart / pinch_from_ / 5)));
}

void TouchControls::press_editor(Id id)
{
    const bool sure = std::exchange(sure_, false);
    TouchLayout::Place* const place = chosen_place();
    switch (id) {
    case Id::Smaller:
        if (place) resize(place->size - 10);
        break;
    case Id::Bigger:
        if (place) resize(place->size + 10);
        break;
    case Id::Hide:
        if (!place || !can_be_hidden(*chosen_)) break;
        place->hidden = !place->hidden;
        lay_out();
        break;
    case Id::Turn:
        if (chosen_ != Id::CourseBar) break;
        place->turned = !place->turned;
        lay_out();
        break;
    case Id::Reset: // everything goes back with the second press
        sure_ = !sure;
        if (!sure) break;
        layout_ = {};
        chosen_.reset();
        lay_out();
        break;
    case Id::Done: tap_ = TouchPoint{}; break; // next_frame() makes it the button that goes back
    default: break;
    }
}

bool TouchControls::second_word(Id id) const
{
    if (id == Id::Reset) return sure_;
    return id == Id::Hide && chosen_ && layout_.places[place_of(*chosen_)].hidden;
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
    if (use_ == TouchUse::Edit) {
        const TouchControl* const c = find(id);
        return c && (can_be_placed(id) ? chosen_ == id : std::ranges::any_of(fingers_, [&](const auto& f) { return f.second.on == Finger::On::Buttons && in_reach(*c, f.second.now, c->reach); }));
    }
    if (id == Id::Steer) return steer_.has_value();
    if (id == Id::SteerLeft || id == Id::SteerRight)
        return std::ranges::any_of(fingers_, [&](const auto& f) { return f.second.on == Finger::On::Sides && (side(f.second.now) < 0) == (id == Id::SteerLeft); });
    if (id == Id::DPad) return dpad() != 0;
    if (id == Id::Skip) return std::ranges::any_of(fingers_, [](const auto& f) { return f.second.on == Finger::On::Picture; });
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
    if (use_ == TouchUse::Edit) {
        if (std::exchange(tap_, std::nullopt)) out.buttons = kPadTriangle;
        return out;
    }
    for (auto& [id, f] : fingers_) press(f);
    const u32 struck = std::exchange(struck_, 0u);
    for (std::size_t i = 0; i < controls_.size(); ++i) {
        if (!(struck >> i & 1u)) continue;
        out.buttons |= controls_[i].buttons;
        out.functions |= controls_[i].functions;
    }
    out.buttons |= std::exchange(struck_dpad_, u16{0});
    if (find(Id::SteerLeft)) {
        const bool any = std::ranges::any_of(fingers_, [](const auto& f) { return f.second.on == Finger::On::Sides; });
        const int struck_side = std::exchange(struck_side_, 0);
        if (any) out.steer = static_cast<float>(sides());
        else if (struck_side != 0) out.steer = static_cast<float>(struck_side);
    } else if (!in_menu() && use_ != TouchUse::Skip && use_ != TouchUse::Watch && choice_ == TouchSettings::kGyro) {
        out.steer = gyro_;
    } else {
        out.steer = steer_;
    }
    out.tap = std::exchange(tap_, std::nullopt);
    out.view = std::exchange(view_, {});
    if (use_ == TouchUse::PhotoAlone && std::exchange(out.tap, std::nullopt)) out.buttons |= kPadSquare;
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

bool TouchPresence::touched()
{
    others_since_.reset();
    return std::exchange(shown_, true);
}

bool TouchPresence::others_used(u64 now)
{
    if (!shown_) return false;
    if (!others_since_) others_since_ = now;
    if (now - *others_since_ < kPatience) return false;
    shown_ = false;
    return true;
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
