// The pause menu of a race (docs/specs/race_hud.md §5): the one with RETRY, and the one without for VS BATTLE.
#pragma once

#include "formats/anim.hpp"
#include "input/menu_code.hpp"
#include "menu/frame_cursor.hpp"
#include "menu/screen_view.hpp"

#include <array>
#include <optional>
#include <string>

namespace txrd2r {

struct SystemConfig;
class Renderer2D;
class TextRenderer;
class Vfs;

class PauseMenu {
public:
    enum Row : int { Continue, Retry, BgmVolume, SeVolume, Vibration, Photo, Retire };
    enum class Event : u8 { None, Resumed, Retired, Again, Photo };

    // `with_photo`: PHOTO MODE before RETIRE, the port's own; only beside RETRY.
    static std::optional<PauseMenu> load(const Vfs& vfs, bool with_retry, bool with_photo, std::string* error);

    // The volumes and VIBRATION are changed in `config` as the player moves them. It must stay until the menu is gone.
    void open(SystemConfig& config);
    // Once a frame, the one of `open` too. The race goes on from the frame that returns Resumed. After Photo the menu stays open.
    Event frame(MenuCode code);
    bool paused() const { return state_ == State::Opening || state_ == State::Open; }
    bool shown() const { return state_ != State::Off; } // also while it closes over the running race
    int rows() const { return (with_retry_ ? 6 : 5) + (last_ ? 1 : 0); }
    Row row() const;
    void draw(Renderer2D& r, TextRenderer& text);

    const ScreenView& screen() const { return screen_; }

private:
    enum class State : u8 { Off, Opening, Open, Closing };
    struct Slider {
        i32 bar, squares, first; // items: the bar, the group of what covers it, and the first of those
        std::size_t slot, blink; // animation
    };
    struct Layout; // of one of its two screens
    static const Layout& layout_of(bool with_retry);

    PauseMenu(ScreenView screen, AnimBank anims, bool with_retry);
    Event answer(MenuCode code);
    void move(int step);
    void change(int step);
    void close(u8 sound);
    void fill(const Slider& s, int value, bool blink);
    void settle(const Slider& s, int value);
    void follow_cursor();
    void set_texts(TextRenderer& text);
    void add_line();
    const Slider* slider_at(Row row, int* value) const;

    ScreenView screen_;
    AnimBank anims_;
    const Layout* layout_;
    bool with_retry_;
    FrameCursor cursor_;
    std::optional<ScreenView> last_; // the same screen again, of which only the last line is left: one line further down
    FrameCursor last_cursor_;
    SystemConfig* config_ = nullptr;
    State state_ = State::Off;
    int at_ = 0; // the cursor's line
    bool on_vibration_ = false; // the cursor runs on ON and OFF
    int bgm_before_ = 0, se_before_ = 0;
    u32 vibration_before_ = 0;
};

} // namespace txrd2r
