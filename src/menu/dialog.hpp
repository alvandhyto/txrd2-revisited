// The front end's shared windows (docs/specs/frontend.md §7): the message window (screen number 6, entry 19,588) and
// the YES/NO window (screen number 7, entry 19,589). Any page can open them; GAME OPTION uses both for ALL DEFAULT.
#pragma once

#include "menu/frame_cursor.hpp"
#include "menu/screen_view.hpp"

#include <optional>
#include <vector>

namespace txrd2r {

class Vfs;

class Dialog {
public:
    enum class Kind : u8 { Message, YesNo };
    static constexpr u32 kMessageEntry = 19588, kYesNoEntry = 19589;
    static constexpr u32 kYes = 711, kNo = 712; // the YES/NO window's default answers

    bool load(const Vfs& vfs, Kind kind);

    // 0x21E080: starts the opening. `yes` / `no` replace the answers (−1 keeps YES and NO); `alt_pulse` picks the
    // second frame pulse (585 instead of 583).
    void open(const AnimBank* anims, int yes = -1, int no = -1, bool alt_pulse = false);
    // The second answer can't be chosen (its opacity, 0x2FD4CC); until the window is opened again.
    void dim_no();
    // 0x21CFE0: starts the closing; returns whether the window is still there (call until false).
    bool close();
    // 0x21DB60, once a frame: moves the window through its phases and sets its texts. `cursor` is the YES/NO
    // cursor (0 YES, 1 NO), `message` a string id or −1.
    void frame(TextRenderer* text, int cursor, int message);
    // The same with a composed message (a part's name built into a question, for one).
    void frame(TextRenderer* text, int cursor, const std::vector<u16>& message);
    void draw(Renderer2D& r, TextRenderer* text) const;

    // While the window opens or closes the front end's busy bit 0x40 is set, and menus get no input (0x2126B0).
    bool busy() const { return phase_ == Phase::Start || phase_ == Phase::Opening || phase_ == Phase::Closing; }
    // Takes the window away at once, without its closing.
    void hide() { phase_ = Phase::Closed; }
    bool shown() const { return phase_ != Phase::Closed; }

private:
    enum class Phase : u8 { Start = 0, Opening = 1, Shown = 2, Closing = 3, Closed = 4 }; // +0x1B0

    Kind kind_ = Kind::Message;
    std::optional<ScreenView> screen_;
    FrameCursor frame_; // the YES/NO frames, group 37
    bool frame_active_ = false; // +0x1B4
    const Anim* pulse_ = nullptr;
    int yes_ = kYes, no_ = kNo;  // +0x198, +0x19C
    Phase phase_ = Phase::Closed;
};

} // namespace txrd2r
