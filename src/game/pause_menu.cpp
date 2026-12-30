#include "game/pause_menu.hpp"

#include "audio/menu_sound.hpp"
#include "game/system_config.hpp"
#include "menu/option_menu.hpp"
#include "menu/text_draw.hpp"
#include "vfs/vfs.hpp"

namespace txrd2r {

namespace {

constexpr u32 kAnimsEntry = 19183;
constexpr std::size_t kOpenSlot = 0, kCloseSlot = 1, kPulseAnim = 42;
constexpr i32 kOpacity = 15, kPalette = 23; // properties (docs/formats/anim.md §3)
constexpr u8 kConfirmSound = 5, kBackSound = 6, kStartSound = 9; // system sounds
constexpr float kLinesEnd = 520; // where the lines end
constexpr std::size_t kVibrationSwitch = 0; // row of GAME CONFIG
constexpr float kLineHeight = 32;
// The items of 19112 that aren't a line's name: the title, the bars and squares, the volumes, ON and OFF, what darkens the race; the
// lines themselves
constexpr std::array<i32, 7> kNotLines{98, 102, 6, 7, 8, 9, 104};
constexpr i32 kLines = 103;

// Strings of the race's bank (text.md §1): a row's name, and what follows it.
struct Name {
    u32 first, second;
};
constexpr std::array<Name, 7> kNames{{{876, 0}, {923, 0}, {870, 936}, {925, 936}, {935, 0}, {}, {1691, 0}}}; // PHOTO MODE is our own
constexpr u32 kTwoStrings = 863, kNumber = 938, kOn = 798, kOff = 799, kChosenPalette = 3;

} // namespace

struct PauseMenu::Layout {
    u32 screen;
    std::size_t open, close;  // animations
    i32 rows, vibration;      // the groups of the cursor's frames
    i32 bgm_text, se_text, on_text, off_text;
    Slider bgm, se;
};

const PauseMenu::Layout& PauseMenu::layout_of(bool with_retry)
{
    static constexpr Layout kPlain{19111, 32, 33, 92, 26, 5, 6, 7, 8, {58, 64, 28, 2, 34}, {60, 65, 43, 3, 37}};
    static constexpr Layout kWithRetry{19112, 35, 36, 101, 31, 6, 7, 8, 9, {63, 69, 33, 2, 34}, {65, 70, 48, 3, 37}};
    return with_retry ? kWithRetry : kPlain;
}

PauseMenu::PauseMenu(ScreenView screen, AnimBank anims, bool with_retry)
    : screen_(std::move(screen)), anims_(std::move(anims)), layout_(&layout_of(with_retry)), with_retry_(with_retry)
{
}

std::optional<PauseMenu> PauseMenu::load(const Vfs& vfs, bool with_retry, bool with_photo, std::string* error)
{
    auto screen = ScreenView::load(vfs, layout_of(with_retry).screen, error);
    const auto bytes = vfs.load(kAnimsEntry, error);
    if (!screen || !bytes) return std::nullopt;
    auto anims = AnimBank::decode(*bytes, error);
    if (!anims) return std::nullopt;
    PauseMenu menu(std::move(*screen), std::move(*anims), with_retry);
    if (with_retry && with_photo) menu.add_line();
    return menu;
}

void PauseMenu::add_line()
{
    last_ = screen_;
    for (const i32 id : kNotLines) last_->set_visible(last_->item_by_id(id), false);
    const auto lines = last_->children(last_->item_by_id(kLines));
    for (std::size_t i = 0; i + 1 < lines.size(); ++i) last_->set_visible(lines[i], false);
}

PauseMenu::Row PauseMenu::row() const
{
    int at = at_;
    if (!with_retry_ && at > Continue) ++at;
    if (!last_ && at > Vibration) ++at;
    return static_cast<Row>(at);
}

void PauseMenu::open(SystemConfig& config)
{
    config_ = &config;
    bgm_before_ = config.bgm_volume;
    se_before_ = config.se_volume;
    vibration_before_ = config.game_switches[kVibrationSwitch];
    at_ = 0;
    cursor_.set_taps(FrameCursor::Taps::None);
    on_vibration_ = false;
    cursor_.attach(&screen_, layout_->vibration);
    cursor_.deactivate();
    cursor_.attach(&screen_, layout_->rows);
    cursor_.deactivate();
    fill(layout_->bgm, 0, false);
    fill(layout_->se, 0, false);
    screen_.stop(kCloseSlot);
    screen_.play(kOpenSlot, anims_.get(layout_->open), false);
    if (last_) {
        for (const i32 group : {layout_->vibration, layout_->rows}) {
            last_cursor_.attach(&*last_, group);
            last_cursor_.set_taps(FrameCursor::Taps::None);
            last_cursor_.deactivate();
        }
        last_->stop(kCloseSlot);
        last_->play(kOpenSlot, anims_.get(layout_->open), false);
    }
    state_ = State::Opening;
    play_system_sound(kStartSound);
}

PauseMenu::Event PauseMenu::frame(MenuCode code)
{
    Event event = Event::None;
    if (state_ == State::Open) event = answer(code);
    if (last_ && state_ == State::Opening) last_->advance(kOpenSlot);
    if (last_ && state_ == State::Closing) last_->advance(kCloseSlot);
    switch (state_) { // 0x1ED130
    case State::Off: break;
    case State::Opening:
        if (screen_.advance(kOpenSlot)) break;
        fill(layout_->bgm, config_->bgm_volume, true);
        fill(layout_->se, config_->se_volume, true);
        settle(layout_->bgm, config_->bgm_volume);
        settle(layout_->se, config_->se_volume);
        state_ = State::Open;
        break;
    case State::Open: {
        int value = 0;
        if (const Slider* s = slider_at(row(), &value); s && value > 0) screen_.advance(s->slot);
        follow_cursor();
        break;
    }
    case State::Closing:
        if (!screen_.advance(kCloseSlot)) state_ = State::Off;
        break;
    }
    return event;
}

// 0x1DC5E0, 0x1ED540
PauseMenu::Event PauseMenu::answer(MenuCode code)
{
    switch (code) {
    case MenuCode::Up: move(-1); break;
    case MenuCode::Down: move(1); break;
    case MenuCode::Left: change(-1); break;
    case MenuCode::Right: change(1); break;
    case MenuCode::Confirm:
        if (row() == Photo) {
            play_system_sound(kConfirmSound);
            return Event::Photo;
        }
        if (row() != Continue && row() != Retry && row() != Retire) break;
        close(kConfirmSound);
        if (row() == Continue) return Event::Resumed;
        state_ = State::Off; // the end of the race takes it away at once (0x1DCA30)
        return row() == Retry ? Event::Again : Event::Retired;
    case MenuCode::Back:
        config_->bgm_volume = static_cast<u8>(bgm_before_);
        config_->se_volume = static_cast<u8>(se_before_);
        config_->game_switches[kVibrationSwitch] = vibration_before_;
        close(kBackSound);
        return Event::Resumed;
    case MenuCode::Start: close(kStartSound); return Event::Resumed;
    default: break;
    }
    return Event::None;
}

void PauseMenu::move(int step)
{
    int value = 0;
    if (const Slider* s = slider_at(row(), &value)) settle(*s, value);
    at_ = step_wrapping(at_, rows(), step).index;
    if (const Slider* s = slider_at(row(), &value)) fill(*s, value, true);
    play_menu_sound(kMenuSoundCursor);
}

void PauseMenu::change(int step)
{
    int value = 0;
    if (const Slider* s = slider_at(row(), &value)) {
        const CursorMove to = step_clamped(value, kVolumeSteps, step);
        (row() == BgmVolume ? config_->bgm_volume : config_->se_volume) = static_cast<u8>(to.index);
        fill(*s, to.index, true);
        play_menu_sound(to.kind == MoveKind::Stayed ? kMenuSoundRefused : kMenuSoundCursor);
    } else if (row() == Vibration) {
        u32& on = config_->game_switches[kVibrationSwitch];
        on = on ? 0 : 1;
        play_menu_sound(kMenuSoundCursor);
    }
}

void PauseMenu::close(u8 sound)
{
    play_system_sound(sound);
    cursor_.deactivate();
    fill(layout_->bgm, 0, false);
    fill(layout_->se, 0, false);
    screen_.stop(kOpenSlot);
    screen_.play(kCloseSlot, anims_.get(layout_->close), false);
    if (last_) {
        last_cursor_.deactivate();
        last_->stop(kOpenSlot);
        last_->play(kCloseSlot, anims_.get(layout_->close), false);
    }
    state_ = State::Closing;
}

const PauseMenu::Slider* PauseMenu::slider_at(Row row, int* value) const
{
    if (row != BgmVolume && row != SeVolume) return nullptr;
    *value = row == BgmVolume ? config_->bgm_volume : config_->se_volume;
    return row == BgmVolume ? &layout_->bgm : &layout_->se;
}

// The bar's palette is the value, and squares cover what is beyond it; the last one uncovered blinks. (0x1ECAE0, 0x1EC8B0)
void PauseMenu::fill(const Slider& s, int value, bool blink)
{
    screen_.set_property(screen_.item_by_id(s.bar), kPalette, static_cast<float>(value));
    for (const std::size_t square : screen_.children(screen_.item_by_id(s.squares))) {
        screen_.set_property(square, kOpacity, 1);
        screen_.set_visible(square, true);
    }
    screen_.stop(s.slot);
    if (!blink || value <= 0) return;
    for (i32 k = 0; k < value - 1; ++k) screen_.set_visible(screen_.item_by_id(s.first + k), false);
    screen_.play(s.slot, anims_.get(s.blink), true, screen_.item_by_id(s.first + value - 1));
}

// The blinking square as it ends: gone.
void PauseMenu::settle(const Slider& s, int value)
{
    if (value > 0) screen_.finish(anims_.get(s.blink), screen_.item_by_id(s.first + value - 1));
}

void PauseMenu::follow_cursor()
{
    const bool on_vibration = row() == Vibration;
    if (on_vibration != on_vibration_) {
        cursor_.deactivate();
        cursor_.attach(&screen_, on_vibration ? layout_->vibration : layout_->rows);
        cursor_.deactivate();
        if (on_vibration) screen_.set_visible(screen_.item_by_id(layout_->vibration), true);
        on_vibration_ = on_vibration;
    }
    const bool on_last = last_ && at_ == rows() - 1;
    if (on_last) cursor_.deactivate();
    else cursor_.set(on_vibration ? (config_->game_switches[kVibrationSwitch] ? 0 : 1) : at_, anims_.get(kPulseAnim));
    cursor_.advance();
    if (last_) {
        if (on_last) last_cursor_.set(at_ - 1, anims_.get(kPulseAnim));
        else last_cursor_.deactivate();
        last_cursor_.advance();
    }
    // For a touch screen the menu is its lines, whichever frame the cursor has.
    TapTargets* const taps = tap_targets();
    if (!taps) return;
    std::vector<TapPlace> lines;
    for (i32 i = 0; i < rows(); ++i) {
        const bool beyond = last_ && i == rows() - 1;
        lines.push_back(screen_.place_of(screen_.item_by_id(beyond ? i - 1 : i))); // the names
        if (beyond) lines.back().y0 += kLineHeight, lines.back().y1 += kLineHeight;
        lines.back().x1 = kLinesEnd;
    }
    taps->offer(this, at_, std::move(lines), false, false);
}

// 0x1ECF30
void PauseMenu::set_texts(TextRenderer& text)
{
    const TextBank* bank = text.bank();
    if (!bank) return;
    const auto set = [&](i32 id, std::vector<u16> glyphs, u32 palette = 0) { screen_.set_text(screen_.item_by_id(id), std::move(glyphs), palette); };
    const bool there = state_ == State::Open;
    i32 line = 0;
    for (std::size_t i = 0; i < kNames.size(); ++i) {
        if ((i == Retry && !with_retry_) || (i == Photo && !last_)) continue;
        std::vector<u16> name;
        if (there) name = i == Photo ? ascii_to_glyphs("PHOTO MODE") : bank->string(kNames[i].first);
        if (there && kNames[i].second)
            name = format_text(bank->string(kTwoStrings), {TextArg::str(std::move(name)), TextArg::str(bank->string(kNames[i].second))});
        if (i == Retire && last_) last_->set_text(last_->item_by_id(line - 1), std::move(name));
        else set(line++, std::move(name));
    }
    const auto number = [&](int n) { return there ? format_text(bank->string(kNumber), {TextArg::num(n)}) : std::vector<u16>{}; };
    set(layout_->bgm_text, number(config_->bgm_volume));
    set(layout_->se_text, number(config_->se_volume));
    const bool on = config_->game_switches[kVibrationSwitch] != 0;
    set(layout_->on_text, there ? bank->string(kOn) : std::vector<u16>{}, on ? kChosenPalette : 0);
    set(layout_->off_text, there ? bank->string(kOff) : std::vector<u16>{}, on ? 0 : kChosenPalette);
}

void PauseMenu::draw(Renderer2D& r, TextRenderer& text)
{
    if (!shown()) return;
    set_texts(text);
    screen_.draw(r, &text);
    if (last_) last_->draw(r, &text, 0, kLineHeight);
}

} // namespace txrd2r
