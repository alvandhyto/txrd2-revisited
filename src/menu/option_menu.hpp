// GAME OPTION (page 22): the menu's states, values and input, without any drawing (docs/specs/frontend.md §6).
//
// Mirrors the original's page object (made by 0x296F10): working copies of the settings that the navigators change,
// a state machine of eleven states with a history, and the rules for confirm (keep the changes) and back (drop them).
// The drawing side is game/option_page.cpp.
#pragma once

#include "game/system_config.hpp"
#include "input/key_bindings.hpp"
#include "input/menu_code.hpp"
#include "input/touch.hpp"
#include "menu/cursor.hpp"
#include "render/graphics.hpp"

#include <array>
#include <vector>

namespace txrd2r {

// frontend.md §6.1: the page's states (one navigator per state, 0x296F10).
enum class OptionState : u8 {
    Icons = 0,        // the seven icons
    Game = 1,         // GAME CONFIG
    Sound = 2,        // SOUND CONFIG
    Device = 3,       // BUTTON CONFIG: CONTROLLER / Driving Force / Driving Force Pro
    Pad = 4,          // controller settings
    Wheel = 5,        // Driving Force settings
    Buttons = 6,      // button assignment, both controllers
    Calibration = 7,  // wheel calibration message
    View = 8,         // VIEW CONFIG
    DefaultAsk = 9,   // ALL DEFAULT: "Restore all option settings to default?"
    DefaultDone = 10, // "Restored all option settings to default."
    Keyboard = 11,    // ours, not the original's: the keyboard's keys (docs/dev/APP.md "Keyboard")
    Graphics = 12,    // ours too: how the game is drawn (docs/dev/APP.md "Graphics settings")
    Touch = 13,       // ours too: the touch screen's settings (docs/dev/TOUCH.md)
    Layout = 14,      // and its editor, where the driving buttons are moved
};

// frontend.md §6.3: a value a navigator steps through. Options wrap around (0x2185C0, 0x2186D0); sliders stop at
// the ends (0x216040, 0x216150). Returns the move kind the original reports (Moved, Wrapped, Stayed).
CursorMove step_wrapping(int value, int count, int step);
CursorMove step_clamped(int value, int count, int step);

class OptionMenu {
public:
    // The icons in order (frontend.md §6.4), and the port's own, which stands after VIEW CONFIG.
    enum Icon : u8 { kGameConfig, kSoundConfig, kButtonConfig, kViewConfig, kLoad, kSave, kAllDefault, kIconCount, kGraphicsIcon = kIconCount };
    static constexpr int kGameRows = 10, kSoundRows = 3, kViewRows = 2;
    static constexpr int kViewPoints = 5;
    static constexpr int kDevices = 3, kKeyboardDevice = 3, kTouchDevice = 4, kPadRows = 2, kButtonRows = 10;
    // BUTTON CONFIG's values: 0 △, 1 □, 2 ○, 3 ✕, 4 L1, 5 L2, 6 L3, 7 R1, 8 R2, 9 R3, 10 none (frontend.md §6.10).
    static constexpr int kButtonNone = 10;

    // 0x296F10: `from_page` is the page the player came from (+0x260), where back leads.
    // `keys`: the keyboard's keys. With them the device list has a fourth entry, KEYBOARD; without, it is the original's.
    // `metric`: whether metric units are shown. With it GAME CONFIG has an eleventh row, UNITS; without, it is the original's.
    // `graphics`: the port's settings of the drawing. With them there is an eighth icon, GRAPHICS.
    // `most_samples`: how many samples a pixel can have (Graphics::step).
    // `touch`: the settings of a touch screen, where there is one. With them, and with `keys`, the device list has a fifth entry, TOUCH.
    // `fps`: whether the pictures a second are shown. With it VIEW CONFIG has a third row, FPS COUNTER.
    OptionMenu(SystemConfig& config, int from_page, KeyBindings* keys = nullptr, bool* metric = nullptr, Graphics* graphics = nullptr,
               int most_samples = 8, TouchSettings* touch = nullptr, bool* fps = nullptr);

    // One frame of pad 1's menu code (0x293990), only while no state switch is under way. Plays the menu sounds.
    void input(MenuCode code);

    OptionState state() const { return state_; }
    // A state switch asked for and not carried out yet (the page closes the current state first).
    bool switch_pending() const { return requested_ != state_; }
    OptionState requested_state() const { return requested_; }
    // The page frame logic, once the close is done: 0x293380 with the state being left, then the switch.
    void complete_switch();
    // +0x258: set when the page is being entered or left. Opening the icon row then plays the background's
    // entrance, and closing skips the exit animations (frontend.md §6.7).
    bool entering() const { return entering_; }
    // -1 when none; the page a confirm or back asked for (frontend.md §6.4–6.5), and whether with the front end's
    // timer (0x20C5C0's third argument).
    int requested_page() const { return requested_page_; }
    bool requested_page_timer() const { return requested_page_timer_; }
    // The kind of the last frame's handled move, 4 when no navigator handled the code (+0x1E8).
    int last_move_kind() const { return last_move_kind_; }

    // Cursors and working values (the page object's bytes from +0x1F9).
    int icon() const { return icon_; }
    int from_page() const { return from_page_; }
    // 0x296F10 coming back from page 1: the icon cursor from page 1's stash.
    void restore_icon(int icon) { if (icon >= 0 && icon < kIconCount) icon_ = static_cast<u8>(icon); }
    bool with_graphics() const { return graphics_ != nullptr; }
    int game_row() const { return game_row_; }
    int game_value(int row) const { return game_[static_cast<std::size_t>(row)]; } // 0 = ON / AT / MAN
    static int game_value_count(int row) { return row == 9 ? 3 : 2; }
    static constexpr int kUnitsRow = kGameRows; // ours, not the original's (docs/dev/APP.md "Metric units")
    int game_rows() const { return kGameRows + (metric_ ? 1 : 0); }
    int units() const { return units_; } // 0 miles, 1 km
    int sound_row() const { return sound_row_; }
    int bgm() const { return bgm_; }
    int se() const { return se_; }
    int window() const { return window_; }
    int view_row() const { return view_row_; }
    static constexpr int kFpsRow = kViewRows; // ours, not the original's
    int view_rows() const { return kViewRows + (fps_ ? 1 : 0); }
    int fps() const { return fps_value_; } // 0 on, 1 off, as in GAME CONFIG
    int view() const { return view_; }
    int view_point() const { return view_point_; }
    int dialog_cursor() const { return dialog_cursor_; } // ALL DEFAULT's YES (0) / NO (1)
    int device() const { return device_; }               // 0 CONTROLLER, 1 Driving Force, 2 Driving Force Pro
    int pad_row() const { return pad_row_; }
    int pad_value(int row) const { return pad_[static_cast<std::size_t>(row)]; } // 0 = ON
    int button_row(int pad) const { return button_row_[static_cast<std::size_t>(pad)]; }
    int button_value(int pad, int row) const
    {
        return buttons_[static_cast<std::size_t>(pad)][static_cast<std::size_t>(row)];
    }
    bool button_row_enabled(int row) const { return ((row_mask_ >> row) & 1u) != 0; }

    // KEYBOARD: one row per function with its two keys side by side. Confirm waits for a key (the page hands it to bind_key).
    // Unlike the original's sections nothing has to be confirmed at the end: a key counts from the moment it is chosen.
    static constexpr int kKeyRows = kKeyFunctions, kKeyRowsShown = 10;
    int devices() const { return kDevices + (keys_ ? touch_ ? 2 : 1 : 0); }
    int key_row() const { return key_row_; }
    int key_slot() const { return key_slot_; } // which of the two keys
    int key_first_row() const { return key_first_row_; } // the first row on screen
    bool waiting_for_key() const { return waiting_for_key_; }
    void bind_key(u32 key); // 0: none, the wait ends without a change

    // GRAPHICS: a row for each of the settings. As with KEYBOARD, a change counts at once and there is nothing to confirm.
    int graphics_row() const { return graphics_row_; }
    // TOUCH: the same.
    int touch_row() const { return touch_row_; }

    // +0x248: two rows of one controller name the same button.
    bool buttons_redundant() const { return redundant_; }

private:
    struct Move {
        bool handled = false;
        MoveKind kind = MoveKind::Stayed;
    };
    Move navigate(MenuCode code);
    Move move_icon(int step);
    void live_apply();     // 0x292CD0
    void back();           // 0x292E50
    void confirm();        // 0x293050
    void restore_section(); // 0x292800 for pad 1
    void request(OptionState s, bool entering);
    void load_working();   // from the settings (0x296F10, 0x293380)
    void not_implemented(const char* what);
    void load_buttons();       // 0x292490 for the controller
    void load_button_map(int pad, const ButtonMap& map); // 0x292040 over buttons 6..15
    void commit_buttons();     // 0x293380, leaving state 6 after a confirm
    void check_redundant();    // the test of 0x294060

    SystemConfig& config_;
    int from_page_;
    OptionState state_ = OptionState::Icons;
    OptionState requested_ = OptionState::Icons;
    struct HistoryEntry {
        OptionState state;
        bool entering;
    };
    std::vector<HistoryEntry> history_; // +0x40, count at +0xC0
    bool confirmed_ = false;            // +0x25C: the last action was a confirm
    bool entering_ = true;              // +0x258
    int requested_page_ = -1;
    bool requested_page_timer_ = false;
    int last_move_kind_ = 4;

    int icon_ = 0;                  // +0x1F9
    int game_row_ = 0;              // +0x1FA
    std::array<int, kGameRows> game_{}; // +0x1FB..+0x204
    int sound_row_ = 0;             // +0x205
    int bgm_ = 15, se_ = 15;        // +0x208, +0x20C
    int window_ = 0;                // +0x210
    int saved_bgm_ = 15, saved_se_ = 15; // +0x211, +0x212: restored by back
    int view_row_ = 0;              // +0x21C
    int view_ = 0, view_point_ = 2; // +0x21D, +0x21E
    int dialog_cursor_ = 0;         // +0x250
    int device_ = 0;                // +0x213
    KeyBindings* keys_ = nullptr;
    bool* metric_ = nullptr;
    int units_ = 0;
    bool* fps_ = nullptr;
    int fps_value_ = 1;
    Graphics* graphics_ = nullptr;
    int most_samples_ = 8;
    int graphics_row_ = 0;
    TouchSettings* touch_ = nullptr;
    int touch_row_ = 0;
    int key_row_ = 0, key_first_row_ = 0, key_slot_ = 0;
    bool waiting_for_key_ = false;
    int pad_row_ = 0;               // +0x214
    std::array<int, kPadRows> pad_{1, 0}; // +0x215 right analog stick, +0x216 D/A SETUP
    std::array<int, 2> button_row_{};     // +0x234, +0x238
    std::array<std::array<int, kButtonRows>, 2> buttons_{}; // +0x21F, +0x229
    u32 row_mask_ = 0x3FF;          // +0x23C
    u32 value_mask_ = 0x3FF;        // +0x240: values the rows 2..9 may take
    u32 value_mask_first_ = 0x1BF;  // +0x244: rows 0 and 1 (ACCEL, BRAKE)
    bool redundant_ = false;        // +0x248
};

} // namespace txrd2r
