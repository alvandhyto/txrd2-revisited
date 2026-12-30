// The controls on a touch screen (docs/dev/TOUCH.md). An addition of the port: the original has a pad only.
//
// What is where, and what the fingers on it ask for; without SDL and without drawing. Everything is measured in heights of the
// window, from its top left corner, so that a button is as large on every screen.
#pragma once

#include "base/bytes.hpp"
#include "render/hud_pieces.hpp"

#include <array>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace txrd2r {

struct TouchPoint {
    float x = 0, y = 0;
};

// What the player drags or pinches of a view, in heights of the window: to the right and down.
struct ViewDrag {
    float turn_x = 0, turn_y = 0; // around what is seen
    float move_x = 0, move_y = 0; // it along
    float closer = 0;             // it grows by e^this
    bool operator==(const ViewDrag&) const = default;
};

// What the screen is needed for now; a mode says which (Mode::touch_use).
enum class TouchUse : u8 {
    Menu,        // a d-pad and buttons beside the picture; the picture takes taps and swipes
    Drive,       // steering at the left, pedals at the right
    DriveManual, // the same with the two buttons of a manual gearbox
    Edit,        // all of driving's controls, to be moved and resized
    Skip,        // movies: SKIP, or a tap anywhere, is START and CROSS
    Watch,       // a movie or picture that can't be skipped: nothing
    Photo,       // the photo mode with its panel: a d-pad and three buttons; the picture takes taps, and drags for its camera
    PhotoAlone,  // without its panel: only the picture; a tap brings the panel back
};

// Where the player put driving's controls and the parts of a race's display, as changes to where they are to begin with.
struct TouchLayout {
    struct Place {
        int x = 0, y = 0;   // thousandths of the window's height
        int size = 100;     // percent
        bool hidden = false;
        bool turned = false;    // the course bar, lying instead of upright
        bool operator==(const Place&) const = default;
    };
    static constexpr int kLeast = 50, kMost = 200;
    static constexpr std::size_t kPlaces = 14 + kHudPieces; // TouchControl::Id from Steer to Fps
    std::array<Place, kPlaces> places{};

    bool operator==(const TouchLayout&) const = default;
};

// BUTTON CONFIG's TOUCH SCREEN page.
struct TouchSettings {
    enum Row { kSteering, kGyroTurn, kOpacity, kLayout, kRows }; // the last opens the editor
    enum Steering { kTouch, kSlider, kGyro }; // buttons, a slider under the thumb, or turning the phone

    int steering = kTouch;
    int gyro_turn = 1; // how far the phone is turned for full lock: 0 far to 2 little
    int opacity = 2;   // of driving's controls: 40, 60, 80 or 100 percent
    TouchLayout layout;

    bool operator==(const TouchSettings&) const = default;

    int value(Row row) const { return row == kSteering ? steering : row == kGyroTurn ? gyro_turn : row == kOpacity ? opacity : 0; }
    void step(Row row, int by); // round at the ends
    static const char* name(Row row);
    static const char* help(Row row);
    static const char* text(Row row, int value);
    float gyro_degrees() const; // to full lock

    // As lines of the port's settings file, and back: true if the line was one of these.
    std::string to_text() const;
    bool read(const std::string& name, const std::string& value);
};

struct TouchControl {
    enum class Id : u8 {
        DPad, Ok, Back, L1, L2, R1, R2, Start,                                                           // menus
        Steer, SteerLeft, SteerRight, Accel, Brake, SideBrake, ShiftUp, ShiftDown, View, BackView, Light, Passing, Hazards, Pause, // driving
        Car, Race, Map, CourseBar, Meters, Dials, Bars, Mirror, Fps,                                     // HudPiece, only in the editor
        Smaller, Bigger, Hide, Reset, Done, Turn,                                                            // the editor's own
        Skip,                                                                                            // movies
    };
    Id id = Id::Ok;
    TouchPoint at;             // the middle
    float across = 0, down = 0; // half its width and height
    float reach = 1;           // how far around it a finger still counts, in its own size
    u16 buttons = 0;           // of the pad
    u32 functions = 0;         // as keys give them (key_bindings.hpp)
    bool hidden = false;       // by the player: only the editor still has it
    TouchPoint home{};         // where it is until the player moves it
};

// A part of the display where the layout has it, and what that does to all of them. `width`: of the window, in heights.
TouchControl hud_control(HudPiece piece, const TouchLayout& layout, float width);
HudMoves hud_moves(const TouchLayout& layout, float width);

// What the fingers gave since the last frame.
struct TouchFrame {
    u16 buttons = 0;
    u32 functions = 0;
    std::optional<float> steer; // -1 (left) to 1, while a finger steers
    std::optional<TouchPoint> tap; // on the picture, beside every button
    ViewDrag view;                 // in the photo mode
};

class TouchControls {
public:
    static constexpr float kFullLock = 0.16f; // how far the thumb goes from the middle to full lock

    void set_window(float width); // in heights
    void set_use(TouchUse use);   // fingers that are down count again only once they have been lifted
    TouchUse use() const { return use_; }
    bool in_photo() const { return use_ == TouchUse::Photo || use_ == TouchUse::PhotoAlone; }
    bool in_menu() const { return use_ == TouchUse::Menu || in_photo(); }
    // `gyro`: how far the turned phone steers (TiltSteering), without a value when it can't tell; then there are buttons.
    void set_steering(TouchSettings::Steering choice, std::optional<float> gyro = std::nullopt);
    // The editor (TouchUse::Edit) changes it: a finger drags a control, a second one makes it larger or smaller.
    void set_layout(const TouchLayout& layout);
    const TouchLayout& layout() const { return layout_; }
    void show_fps(bool on); // whether the editor has the FPS counter
    bool touched() const { return !fingers_.empty(); }
    bool second_word(TouchControl::Id id) const; // of the editor's buttons: SHOW for HIDE, SURE for RESET

    void finger_down(u64 finger, TouchPoint p);
    void finger_moved(u64 finger, TouchPoint p);
    void finger_up(u64 finger);
    void lift_all(); // the system took the fingers away
    void pause();    // as if PAUSE were held for a moment, for when the player comes back to the app

    TouchFrame next_frame(); // once a 60 Hz tick

    // For drawing.
    std::span<const TouchControl> controls() const { return controls_; }
    bool pressed(TouchControl::Id id) const;
    u16 dpad() const;                                  // the d-pad's directions that are down
    TouchPoint steering_middle() const;                // where the thumb's middle is, or would be
    float full_lock() const { return full_lock_; }     // kFullLock in the size the slider has
    float steering() const { return steer_.value_or(0.0f); }

private:
    struct Finger {
        enum class On : u8 { Nothing, Buttons, DPad, Steer, Sides, Picture, Move, Pinch } on = On::Nothing;
        TouchPoint start, now;
        bool swiped = false;
    };

    void lay_out();
    void drag_view(u64 finger, TouchPoint to);
    u32 hit(TouchPoint p) const; // one bit for each control
    void press(Finger& f);
    void press_editor(TouchControl::Id id);
    void drag(TouchPoint to);
    void pinch();
    void resize(int percent);
    TouchLayout::Place* chosen_place();
    static u16 direction(TouchPoint from, TouchPoint p);
    const TouchControl* find(TouchControl::Id id) const;
    int side(TouchPoint p) const; // which steering button a thumb there presses: -1 or 1
    int sides() const;            // by all fingers

    float width_ = 16.0f / 9;
    TouchUse use_ = TouchUse::Skip;
    std::vector<TouchControl> controls_;
    bool laid_out_ = false;
    std::map<u64, Finger> fingers_;
    u32 struck_ = 0;          // controls touched since the last frame, however short
    u16 struck_dpad_ = 0;
    std::vector<u16> swipes_; // directions still to be given, one each second frame
    bool swipe_gap_ = false;
    std::optional<TouchPoint> tap_;
    ViewDrag view_;
    bool skip_ = false;
    TouchPoint steer_middle_;
    std::optional<float> steer_;
    TouchSettings::Steering choice_ = TouchSettings::kTouch;
    std::optional<float> gyro_;
    TouchLayout layout_;
    bool fps_ = false;
    float full_lock_ = kFullLock;
    std::optional<TouchControl::Id> chosen_; // in the editor
    TouchPoint grip_;                        // from the finger to the chosen control's middle
    float pinch_from_ = 0;                   // how far apart the two fingers were
    int size_from_ = 100;
    bool sure_ = false;                      // RESET was pressed once
    int struck_side_ = 0; // a steering button touched since the last frame, however short
    int pause_frames_ = 0;
};

// Whether the controls are on the screen. They go only when a pad or a keyboard has been in use for a while without a touch, so that
// playing with both doesn't make them flicker. Times in nanoseconds.
class TouchPresence {
public:
    static constexpr u64 kPatience = 5000000000ull;

    explicit TouchPresence(bool shown) : shown_(shown) {}
    bool shown() const { return shown_; }
    bool touched(); // false: this touch only brought them back
    bool others_used(u64 now); // a pad or a keyboard; true: they went just now

private:
    bool shown_;
    std::optional<u64> others_since_; // their first use since the last touch
};

// Steering by turning the phone like a wheel, from its two sensors in the units and axes of SDL's (m/s2 and rad/s; x to the right
// and y to the top of the phone held upright). Level is straight ahead, however far the phone leans back.
class TiltSteering {
public:
    using Axes = std::array<float, 3>;
    // The gyroscope follows the hands at once, and gravity keeps it from drifting away; without a gyroscope gravity does both.
    void step(const Axes& pull, const std::optional<Axes>& turning, float seconds);
    void reset() { up_.reset(); }
    // -1 to 1. `flipped`: the phone's left side is up instead of its right one.
    std::optional<float> steer(bool flipped, float full_lock_degrees) const;

private:
    std::optional<Axes> up_; // which way is up, length 1
};

// The left stick's place (PadState::lx) that steers this far: the original's stick does nothing for its first part and
// everything a little before its end (driving_controls.md), which a thumb on glass can't feel.
u8 stick_for_steering(float steer);

} // namespace txrd2r
