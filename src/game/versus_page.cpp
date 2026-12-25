// Page 47: VS BATTLE, between two machines (docs/dev/ONLINE.md "The menus"). The pages for the course, its conditions and the battle
// mode are the original's own (docs/specs/vs_battle.md §2); the room around them, where both players see what is chosen, is the
// port's, made of GAME CONFIG's lines on VS BATTLE's background, and the room's code is typed on the name entry's keyboard.
#include "audio/menu_sound.hpp"
#include "audio/music_player.hpp"
#include "base/log.hpp"
#include "disc/exe_image.hpp"
#include "formats/car_db.hpp"
#include "formats/text.hpp"
#include "game/car_record.hpp"
#include "game/car_view.hpp"
#include "game/course_picture.hpp"
#include "game/front_end.hpp"
#include "game/race_session.hpp"
#include "game/system_config.hpp"
#include "game/versus_lobby.hpp"
#include "game/versus_race.hpp"
#include "input/menu_code.hpp"
#include "menu/dialog.hpp"
#include "menu/frame_cursor.hpp"
#include "menu/help_bar.hpp"
#include "menu/screen_view.hpp"
#include "menu/text_draw.hpp"
#include "net/room_code.hpp"
#include "render/renderer2d.hpp"
#include "save/save_state.hpp"
#include "save/system_data.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

namespace {

// vs_battle.md §1; the last three are GAME CONFIG's lines and the name entry's background and keyboard
enum ScreenIndex : std::size_t { kTitle, kCourses, kMap, kOptions, kBackdrop, kModes, kTab, kRows, kEntryBackdrop, kKeyboard, kScreenCount };
constexpr std::array<u32, kScreenCount> kEntries{19297, 19413, 19414, 19298, 19299, 19300, 19300, 19513, 19653, 19654};

enum class State : u8 { Room, Course, Options, Mode, Contact, Shift, Leave, Entry, Calling, Result, Message };

constexpr std::size_t kEnterSlot = 0, kExitSlot = 1, kLoopSlot = 2, kTitleSlot = 3, kPulseSlot = 4, kSlideRightSlot = 11, kSlideLeftSlot = 12;
constexpr i32 kPictureProperty = 0, kXProperty = 2, kYProperty = 3, kWidthProperty = 8, kOpacityProperty = 15;
constexpr float kDimmed = 0.3f;
constexpr u32 kLabelPalette = 4, kChosenPalette = 3;

// Strings
constexpr u32 kSlope = 819, kTime = 831, kWayLabel = 1000, kWeatherLabel = 999, kTimeLabel = 933, kCourseHelp = 960, kWayHelp = 961,
              kWeatherHelp = 963, kTimeHelp = 964, kContactQuestion = 10290, kShiftQuestion = 835;
constexpr std::array<u32, 6> kWeatherName{825, 826, 829, 827, 828, 830};
constexpr std::array<u32, VersusSettings::kCourses> kCourseName{714, 722, 713, 717, 723, 716, 725, 715, 719, 718, 724, 733, 726, 727, 728, 729, 731, 732, 730};

// The room's pictures: 1PLAYER's car, the course and 2PLAYER's car over the lines. Units of the 640x448 screen; the port's own.
constexpr int kStripTop = 57, kStripHeight = 122, kPanelWidth = 176, kPanelStep = 184, kPanelLeft = 48, kTextHeight = 16;
constexpr int kLinePitch = 32, kRoomPitch = 25, kRoomDrop = 116; // GAME CONFIG's lines, and the room's under the pictures
constexpr Rgba kPanel{255, 255, 255, 56}, kBand{0, 0, 0, 110};
// Pictures of the conditions' page (19,298)
constexpr std::array<u32, 2> kWayPicture{21, 23}, kTimePicture{20, 24};
constexpr std::array<u32, 6> kWeatherPicture{22, 25, 26, 19, 28, 27}; // by weather, as weather_of() and the page's icons have them
constexpr u32 kTilePicture = 30;

constexpr int kHomeTrack = 1; // HOME_DAY, once the music of the result is over with (music.md §3)

bool snows(int course) { return course == 8 || course == 9; }
int weather_of(int course, int icon) // 0x22AFC0
{
    constexpr std::array<int, 4> plain{0, 3, 1, 4}, snowy{0, 3, 2, 5};
    return (snows(course) ? snowy : plain)[static_cast<std::size_t>(icon)];
}
int icon_of(int course, int weather)
{
    for (int i = 0; i < 4; ++i)
        if (weather_of(course, i) == weather) return i;
    return 0;
}
bool is_short(int course) { return course >= VersusSettings::kLongCourses; }

// frontend.md §9: the keyboard's keys, 0 for Bs and End
constexpr int kKeyColumns = 13, kEndRow = 5, kMostSprites = 10, kMostTyped = 40;
char key_char(int row, int col)
{
    if (row <= 1) return static_cast<char>('A' + kKeyColumns * row + col);
    if (row <= 3) return static_cast<char>('a' + kKeyColumns * (row - 2) + col);
    if (row == 4 && col < 10) return static_cast<char>('0' + col);
    return row == 4 && col == 10 ? '-' : row == 4 && col == 11 ? '_' : '\0';
}
int key_of(char c) // −1: the keyboard hasn't got it
{
    for (int k = 0; k < 5 * kKeyColumns - 1; ++k)
        if (key_char(k / kKeyColumns, k % kKeyColumns) == c) return k;
    return -1;
}

std::string clock_text(int thousandths)
{
    char text[24];
    std::snprintf(text, sizeof text, "%d'%02d\"%03d", thousandths / 60000, thousandths / 1000 % 60, thousandths % 1000);
    return text;
}

class VersusPage final : public FrontEndPage {
public:
    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        fe_ = &fe;
        ctx_ = &ctx;
        save_ = ctx.system_data ? &ctx.system_data->state() : nullptr;
        std::string error;
        for (const u32 e : kEntries) {
            auto v = ScreenView::load(ctx.vfs, e, &error);
            if (!v) {
                TXRD2R_LOG_ERROR("versus screen %u: %s", e, error.c_str());
                screens_.clear();
                return;
            }
            screens_.push_back(std::move(*v));
        }
        question_.load(ctx.vfs, Dialog::Kind::YesNo);
        message_.load(ctx.vfs, Dialog::Kind::Message);
        if (auto db = CarDatabase::load(ctx.vfs, &error)) db_ = std::make_shared<const CarDatabase>(std::move(*db));
        else TXRD2R_LOG_ERROR("car database: %s", error.c_str());
        ScreenView& tab = screens_[kTab]; // only the name of the page is left of it
        for (const i32 id : {12, 13, 14, 15, 16, 17}) tab.set_visible(tab.item_by_id(id), false);
        tab.finish(anim(9));
        for (const i32 id : {162, 163}) rows_view().set_visible(rows_view().item_by_id(id), false);
        ScreenView& kb = screens_[kKeyboard];
        keys_.attach(&kb, 109);
        keys_.set_taps(FrameCursor::Taps::AtOnce);
        letters_ = kb.children(kb.item_by_id(105));
        reflections_ = kb.children(kb.item_by_id(104));

        if (!ctx.versus && fe.versus_joins) {
            typed_ = ctx.extras ? ctx.extras->friend_address : "";
            by_keyboard_ = false;
            open(State::Entry);
            return;
        }
        if (!ctx.versus) {
            ctx.versus = VersusLobby::host(net::kDefaultPort, disc(), &error);
            if (!ctx.versus) {
                TXRD2R_LOG_ERROR("versus: %s", error.c_str());
                open(State::Room);
                tell("The room can't be opened:\nno network.", -1);
                return;
            }
        }
        settle_in();
        VersusLobby& room = *ctx.versus;
        if (!room.hosting() && !room.link().connected()) return open(State::Calling); // from the command line
        if (fe.previous_page == kPlayerCarPage) {
            row_ = kCar;
            garage_at_ = std::clamp(fe.picked_car, 0, std::max(garage_count() - 1, 0));
            const bool other = garage_count() > 0 && save_->garage_record(garage_at_) != room.player(room.own()).record;
            if (other) take_car();
            open(other && !always_assist() ? State::Shift : State::Room);
        } else if (room.outcome()) {
            after_race();
        } else {
            open(State::Room);
        }
    }

    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.empty() || leaving_) return;
        const MenuCode code = read(ctx.pad);
        if (ctx.versus && ctx.versus->race_due()) return start_race(ctx);
        watch(ctx);
        if (phase_ == Phase::Steady && !sliding_ && !question_.busy() && !message_.busy() && !leaving_) handle(ctx, code);
        if (leaving_) return;
        advance();
        fill();
        fe.help_hints = HelpBar::kHintOk | HelpBar::kHintCancel;
        if (strip_shown()) {
            const VersusSettings& s = room().settings();
            picture_.tick(ctx, s.course, s.night != 0);
            show_cars(ctx);
        } else if (picture_shown()) {
            picture_.tick(ctx, choice_.course, choice_.night != 0);
        } else {
            picture_.hide();
        }
    }

    void draw(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.empty()) return;
        Renderer2D& r = ctx.renderer;
        const auto put = [&](ScreenIndex s) { screens_[s].draw(r, fe.text); };
        switch (shown_state()) {
        case State::Course:
            put(kTitle);
            picture_.draw(r);
            put(kMap);
            put(kCourses);
            break;
        case State::Options:
            put(kBackdrop);
            picture_.draw(r);
            put(kOptions);
            break;
        case State::Mode:
            put(kBackdrop);
            put(kModes);
            if (phase_ == Phase::Steady) draw_more_modes();
            break;
        case State::Entry:
            put(kEntryBackdrop);
            put(kKeyboard);
            draw_typed();
            break;
        default:
            put(kBackdrop);
            put(kTab);
            put(kRows);
            draw_lines();
            if (strip_shown()) draw_strip(ctx);
            break;
        }
        if (question_.shown()) question_.draw(r, fe.text);
        if (message_.shown()) message_.draw(r, fe.text);
        if (!fe.help_bar) return;
        if (const auto text = help(); !text.empty()) fe.help_bar->draw(r, fe.text, text, fe.help_hints);
        else fe.help_bar->draw(r, fe.text, -1, fe.help_hints);
    }

private:
    enum Row : int { kRoom, kCourse, kConditions, kMode, kContact, kCar, kShift, kReady, kRowCount };
    enum class Phase : u8 { Opening, Steady, Closing };
    struct Line { // of the room or of the result
        std::string label;
        std::vector<u16> value;
        bool arrows = false, lit = false;
    };

    const Anim* anim(u32 n) const { return fe_ ? fe_->anim(n) : nullptr; }
    const Anim* pulse() const { return anim(FrameCursor::kPulseAnim); }
    ScreenView& rows_view() { return screens_[kRows]; }
    std::vector<u16> str(u32 id) const
    {
        const TextBank* b = fe_->text ? fe_->text->bank() : nullptr;
        return b ? b->string(id) : std::vector<u16>{};
    }
    static bool asks(State s) { return s == State::Contact || s == State::Shift || s == State::Leave; }
    // What is behind the windows
    State shown_state() const { return asks(state_) || state_ == State::Message ? behind_ : state_; }
    bool with_lines() const
    {
        const State s = shown_state();
        return s == State::Room || s == State::Calling || s == State::Result;
    }
    // The room has pictures over its lines; the other pages with lines have none.
    bool strip_shown() const { return shown_state() == State::Room && ctx_->versus != nullptr; }
    bool picture_shown() const { return shown_state() == State::Course || shown_state() == State::Options; }
    VersusLobby& room() { return *ctx_->versus; }
    const VersusLobby& room() const { return *ctx_->versus; }

    u32 disc() const { return ctx_->exe ? VersusLobby::disc_mark(*ctx_->exe, ctx_->vfs) : 0; }

    // --- The own car ---
    int garage_count() const
    {
        return save_ ? static_cast<int>(save_->garage().size()) : 0;
    }
    // Without a garage, as a friend's new game has none: any car of the dealers, as they sell it.
    void take_car()
    {
        VersusLobby& r = room();
        const bool automatic = r.player(r.own()).record.empty() ? !fe_->config || fe_->config->game_switches.back() == 1 : r.player(r.own()).automatic;
        std::vector<u8> record = garage_count() > 0 ? save_->garage_record(garage_at_) : db_ ? new_car_record(*db_, dealer_car_) : std::vector<u8>{};
        const CarSpec* spec = db_ && record.size() == VersusPlayer::kRecordSize ? db_->car(record[8] | record[9] << 8) : nullptr;
        always_assist_ = spec && spec->lowest_ratio > 0.0f; // frontend.md §21.3
        if (spec) r.choose_car(std::move(record), automatic || always_assist_);
    }
    bool always_assist() const { return always_assist_; }
    void next_car(int step)
    {
        if (const int n = garage_count(); n > 0) {
            garage_at_ = (garage_at_ + step + n) % n;
        } else if (db_) {
            do dealer_car_ = (dealer_car_ + step + kDealerCars) % kDealerCars;
            while (!db_->car(dealer_car_));
        }
        take_car();
    }
    void settle_in()
    {
        VersusLobby& r = room();
        r.set_database(db_);
        const std::string name = save_ ? save_->player_name() : "";
        r.introduce(!name.empty() ? name : r.hosting() ? "1PLAYER" : "2PLAYER");
        const std::vector<u8>& driven = r.player(r.own()).record;
        const int n = garage_count();
        garage_at_ = n > 0 ? std::clamp(save_->current_car(), 0, n - 1) : 0;
        for (int i = 0; i < n; ++i)
            if (save_->garage_record(i) == driven) garage_at_ = i;
        if (n == 0 && driven.size() == VersusPlayer::kRecordSize) dealer_car_ = driven[8] | driven[9] << 8;
        if (driven.empty()) take_car();
        else if (const CarSpec* spec = db_ ? db_->car(driven[8] | driven[9] << 8) : nullptr) always_assist_ = spec->lowest_ratio > 0.0f;
        choice_ = r.settings();
    }

    // --- What happens by itself ---
    void watch(GameContext& ctx)
    {
        if (!ctx.versus || state_ == State::Message) return;
        const net::PeerLink& link = room().link();
        using Link = net::PeerLink::State;
        if (state_ == State::Calling) {
            if (link.connected() && room().here(0)) {
                if (ctx.extras && !typed_.empty() && ctx.extras->friend_address != typed_) {
                    ctx.extras->friend_address = typed_;
                    if (!ctx.extras->save(ctx.extras_file)) TXRD2R_LOG_ERROR("can't write %s", ctx.extras_file.c_str());
                }
                settle_in();
                go(State::Room);
            } else if (room().name_unknown()) {
                give_up("No machine has that name.");
            } else if (link.state() == Link::NoAnswer) {
                give_up("Nobody answers there.\nIs the room still open?");
            } else if (link.state() == Link::Refused) {
                using Why = net::PeerLink::Refusal;
                give_up(link.refusal() == Why::Full ? "There are two players in that room already." : link.refusal() == Why::OtherBuild ? "The other game is another version.\nBoth need the same build." : "The other game has another disc.\nBoth need the same one.");
            } else if (link.state() == Link::Lost || link.state() == Link::Left) {
                give_up(link.state() == Link::Left ? "1PLAYER has closed the room." : "The connection was lost.");
            }
            return;
        }
        if (!room().hosting() && !link.connected() && state_ != State::Entry && state_ != State::Result)
            give_up(link.state() == Link::Left ? "1PLAYER has closed the room." : "The connection was lost.");
    }
    // The guest's room is gone.
    void give_up(const char* why)
    {
        ctx_->versus.reset();
        question_.hide();
        behind_ = State::Calling;
        tell(why, static_cast<int>(State::Entry));
    }
    // `then`: the state after it; −1 leaves the page.
    void tell(std::string text, int then)
    {
        if (state_ != State::Message && !asks(state_)) behind_ = state_;
        told_ = std::move(text);
        after_message_ = then;
        state_ = State::Message;
        phase_ = Phase::Steady;
        message_.open(fe_->anims);
    }
    void after_race()
    {
        if (room().outcome()->broken_off) {
            room().forget_outcome();
            open(State::Room);
            if (room().hosting() || room().link().connected()) tell("The race was broken off.", static_cast<int>(State::Room));
            return;
        }
        open(State::Result);
    }
    void start_race(GameContext& ctx)
    {
        VersusLobby& r = room();
        r.begin_race();
        const VersusSettings& s = r.race_settings();
        auto race = std::make_shared<RaceSession>();
        race->versus = true;
        race->run = {s.course, s.direction, s.weather, s.night != 0, r.racer(r.own()).automatic};
        race->kind = battle_mode(s.mode).kind;
        // The whole course: of its two lists of gates the ends (docs/formats/course.md §9); one beyond the last is the last.
        constexpr int kLast = 99;
        race->start_gate = s.direction != 0 ? 0 : kLast;
        race->goal_gate = s.direction != 0 ? kLast : 0;
        race->back_page = fe_->page;
        ctx.race = std::move(race);
        leaving_ = true;
        fe_->requested_page = kCarRunPage;
    }
    void leave(int page)
    {
        leaving_ = true;
        fe_->request_page(page, true);
    }

    // --- States ---
    void open(State s)
    {
        const State from = shown_state();
        const bool had_lines = opened_ && with_lines();
        const bool was_open = opened_;
        opened_ = true;
        if (!asks(s)) question_.hide();
        if (asks(s) && !asks(state_)) behind_ = from;
        state_ = s;
        phase_ = Phase::Opening;
        const auto start = [&](ScreenIndex v, u32 enter, u32 exit) {
            screens_[v].play(kEnterSlot, anim(enter), false);
            screens_[v].stop(kExitSlot);
            exit_ = {v, exit};
        };
        switch (s) {
        case State::Course: {
            choice_ = room().settings();
            shown_course_ = choice_.course;
            sliding_ = false;
            start(kTitle, 0, 1);
            screens_[kTitle].play(kLoopSlot, anim(2), true);
            screens_[kTitle].play(kTitleSlot, anim(3), false);
            screens_[kCourses].play(kEnterSlot, anim(205), false);
            screens_[kMap].play(kEnterSlot, anim(209), false);
            pulse_arrows();
            break;
        }
        case State::Options: {
            backdrop(from != State::Mode && !had_lines);
            start(kOptions, 4, 5);
            screens_[kOptions].play(kLoopSlot, anim(6), true);
            if (from != State::Course) choice_ = room().settings();
            ScreenView& v = screens_[kOptions];
            set_picture(v, 13, snows(choice_.course) ? 26 : 25); // the course's own third and fourth weather
            set_picture(v, 14, snows(choice_.course) ? 27 : 28);
            set_picture(v, 72, choice_.course);
            option_ = 0;
            select_option();
            break;
        }
        case State::Mode:
            if (from != State::Mode) choice_ = room().settings();
            backdrop(!had_lines);
            start(kModes, 9, 10);
            top_ = std::clamp(choice_.mode - 1, 0, kBattleModes - 3);
            icons_.attach(&screens_[kModes], 16);
            icons_.restart(choice_.mode - top_, pulse());
            break;
        case State::Contact:
            answer_ = room().settings().contact != 0 ? 0 : 1;
            question_.open(fe_->anims);
            put_room_behind(had_lines, !was_open);
            break;
        case State::Shift:
            answer_ = room().player(room().own()).automatic ? 0 : 1;
            question_.open(fe_->anims);
            put_room_behind(had_lines, !was_open);
            break;
        case State::Leave:
            answer_ = 1;
            question_.open(fe_->anims);
            break;
        case State::Entry:
            screens_[kEntryBackdrop].play(kExitSlot, anim(576), false);
            screens_[kKeyboard].play(kExitSlot, anim(577), false);
            screens_[kKeyboard].play(kLoopSlot, anim(579), false);
            screens_[kKeyboard].play(kTitleSlot, anim(580), true);
            keys_.restart(key_row_ * kKeyColumns + key_col_, pulse());
            phase_ = Phase::Steady;
            break;
        case State::Room:
        case State::Calling:
        case State::Result:
            if (!had_lines) show_rows(from != State::Options && from != State::Mode);
            else phase_ = Phase::Steady;
            break;
        case State::Message: break;
        }
    }
    void put_room_behind(bool there, bool with_backdrop)
    {
        behind_ = State::Room;
        if (!there) show_rows(with_backdrop);
    }
    void backdrop(bool enters)
    {
        if (!enters) return;
        screens_[kBackdrop].play(kEnterSlot, anim(7), false);
        screens_[kBackdrop].play(kLoopSlot, anim(8), true);
    }
    void show_rows(bool with_backdrop)
    {
        backdrop(with_backdrop);
        rows_view().play(kEnterSlot, anim(476), false);
        rows_view().stop(kExitSlot);
        exit_ = {kRows, 477};
    }
    // Closes the state and opens `next`.
    void go(State next)
    {
        if (with_lines() && (next == State::Room || next == State::Result || next == State::Calling || asks(next))) return open(next);
        next_ = next;
        phase_ = Phase::Closing;
        icons_.deactivate();
        options_.deactivate();
        if (state_ == State::Entry) exit_ = {kEntryBackdrop, 0};
        else if (!asks(state_)) screens_[exit_.screen].play(kExitSlot, anim(exit_.anim), false);
    }

    void advance()
    {
        for (const ScreenIndex s : {kTitle, kCourses, kMap, kOptions, kBackdrop}) screens_[s].advance(kLoopSlot);
        screens_[kTitle].advance(kTitleSlot);
        icons_.advance();
        options_.advance();
        screens_[kOptions].advance(kPulseSlot);
        if (state_ == State::Entry) {
            screens_[kEntryBackdrop].advance(kExitSlot);
            for (const std::size_t slot : {kExitSlot, kLoopSlot, kTitleSlot}) screens_[kKeyboard].advance(slot);
            keys_.advance();
        }
        if (sliding_ && !screens_[kCourses].advance(slide_slot_)) {
            sliding_ = false;
            shown_course_ = choice_.course;
            pulse_arrows();
        }
        if (state_ == State::Contact) question_.frame(fe_->text, answer_, static_cast<int>(kContactQuestion));
        else if (state_ == State::Shift) question_.frame(fe_->text, answer_, static_cast<int>(kShiftQuestion));
        else if (state_ == State::Leave) question_.frame(fe_->text, answer_, ascii_to_glyphs("Leave this room?"));
        if (state_ == State::Message) {
            message_.frame(fe_->text, 0, ascii_to_glyphs(told_));
            if (message_closing_ && !message_.close()) {
                message_closing_ = false;
                if (after_message_ < 0) return leave(kMainMenuPage);
                state_ = behind_;
                open(static_cast<State>(after_message_));
            }
            return;
        }
        if (phase_ == Phase::Opening) {
            bool busy = false;
            for (ScreenView& v : screens_) busy |= v.advance(kEnterSlot);
            if (!busy && !question_.busy()) phase_ = Phase::Steady;
        } else if (phase_ == Phase::Closing) {
            const bool busy = asks(state_) ? question_.close() : state_ != State::Entry && screens_[exit_.screen].advance(kExitSlot);
            if (!busy) {
                const State from = state_;
                if (asks(from)) state_ = behind_;
                open(next_);
            }
        }
    }

    // --- Keys ---
    // On the entry's page the keyboard types; its keys are no buttons then.
    MenuCode read(const PadState& pad)
    {
        PadState p = pad;
        if (state_ == State::Entry) {
            const u32 k = pad.key_pressed;
            const char c = k == ';' ? ':' : k > ' ' && k < 0x7F ? static_cast<char>(k >= 'a' && k <= 'z' ? k - 'a' + 'A' : k) : '\0';
            if (!pad.pasted.empty()) {
                typed_.clear();
                for (const char q : pad.pasted)
                    if (q > ' ' && q < 0x7F && typed_.size() < static_cast<std::size_t>(kMostTyped)) typed_ += q;
                by_keyboard_ = key_down_ = true;
            } else if (c != 0) {
                type(c);
                by_keyboard_ = key_down_ = true;
            } else if (k == '\b') {
                if (!typed_.empty()) typed_.pop_back();
                by_keyboard_ = key_down_ = true;
            } else if (k == '\r' && by_keyboard_) {
                key_down_ = true;
                end_typing();
            }
        }
        if (key_down_) {
            key_down_ = pad.held != 0;
            p.held = p.pressed = 0;
        }
        return reader_.next(p);
    }
    void type(char c)
    {
        if (typed_.size() < static_cast<std::size_t>(kMostTyped)) typed_ += c;
    }

    void handle(GameContext& ctx, MenuCode code)
    {
        const int across = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        const int down = code == MenuCode::Up ? -1 : code == MenuCode::Down ? 1 : 0;
        const bool yes = code == MenuCode::Confirm, back = code == MenuCode::Back;
        const auto moved = [](bool changed) { play_menu_sound(changed ? kMenuSoundCursor : kMenuSoundRefused); };
        if (yes && state_ != State::Room && state_ != State::Entry) play_menu_sound(kMenuSoundConfirm);
        if (back) play_menu_sound(kMenuSoundBack);
        switch (state_) {
        case State::Room: return handle_room(code, across, down);
        case State::Course:
            if (yes) {
                if (is_short(choice_.course)) choice_.weather = choice_.night = 0;
                choice_.weather = static_cast<u8>(weather_of(choice_.course, icon_of(choice_.course, choice_.weather)));
                go(State::Options);
            } else if (back) {
                go(State::Room);
            } else if (across != 0) {
                moved(true);
                choice_.course = static_cast<u8>((choice_.course + across + VersusSettings::kCourses) % VersusSettings::kCourses);
                sliding_ = true;
                slide_slot_ = across > 0 ? kSlideRightSlot : kSlideLeftSlot;
                screens_[kCourses].play(slide_slot_, anim(across > 0 ? 207 : 208), false);
            }
            return;
        case State::Options:
            if (yes) {
                room().choose(choice_);
                go(State::Room);
            } else if (back) {
                go(State::Room);
            } else if (down != 0) {
                moved(true);
                option_ = (option_ + down + 3) % 3;
                select_option();
            } else if (across != 0) {
                const bool changes = option_ == 0 || !is_short(choice_.course);
                moved(changes);
                if (!changes) return;
                if (option_ == 0) choice_.direction ^= 1;
                else if (option_ == 1) choice_.weather = static_cast<u8>(weather_of(choice_.course, (icon_of(choice_.course, choice_.weather) + across + 4) % 4));
                else choice_.night ^= 1;
                options_.set(option_value(), pulse());
            }
            return;
        case State::Mode:
            if (yes) {
                if (!battle_mode(choice_.mode).asks_contact) choice_.contact = 1;
                room().choose(choice_);
                go(battle_mode(choice_.mode).asks_contact ? State::Contact : State::Room);
            } else if (back) {
                go(State::Room);
            } else if (across != 0) {
                const int to = std::clamp(choice_.mode + across, 0, kBattleModes - 1);
                moved(to != choice_.mode);
                choice_.mode = static_cast<u8>(to);
                top_ = std::clamp(top_, to - 2, to);
                icons_.set(to - top_, pulse());
            }
            return;
        case State::Contact:
        case State::Shift:
        case State::Leave:
            if (down != 0 || across != 0) {
                moved(true);
                answer_ ^= 1;
            } else if (yes) {
                if (state_ == State::Leave && answer_ == 0) {
                    ctx.versus.reset();
                    return leave(kMainMenuPage);
                }
                if (state_ == State::Contact) {
                    VersusSettings s = room().settings();
                    s.contact = answer_ == 0 ? 1 : 0;
                    room().choose(s);
                } else if (state_ == State::Shift) {
                    room().choose_car(room().player(room().own()).record, answer_ == 0);
                }
                go(State::Room);
            } else if (back) {
                go(State::Room);
            }
            return;
        case State::Entry: return handle_entry(code, across, down);
        case State::Calling:
            if (back) {
                ctx.versus.reset();
                go(State::Entry);
            }
            return;
        case State::Result:
            if (yes || back) {
                room().forget_outcome();
                if (ctx.music) ctx.music->play(kHomeTrack);
                go(State::Room);
            }
            return;
        case State::Message:
            if (yes || back) message_closing_ = true;
            return;
        }
    }
    void handle_room(MenuCode code, int across, int down)
    {
        VersusLobby& r = room();
        const auto refuse = [] { play_menu_sound(kMenuSoundRefused); };
        if (down != 0) {
            play_menu_sound(kMenuSoundCursor);
            row_ = (row_ + down + kRowCount) % kRowCount;
            return;
        }
        if (code == MenuCode::Back) {
            if (r.ready(r.own())) r.set_ready(false);
            else go(State::Leave);
            return;
        }
        const bool yes = code == MenuCode::Confirm;
        if (!yes && across == 0) return;
        const bool chooses = r.hosting() || row_ == kCar || row_ == kShift || row_ == kReady;
        if (!chooses) return refuse();
        if (row_ != kReady && row_ != kRoom && r.ready(r.own())) r.set_ready(false); // something changes
        VersusSettings s = r.settings();
        const auto done = [&](bool confirm) { play_menu_sound(confirm ? kMenuSoundConfirm : kMenuSoundCursor); };
        switch (row_) {
        case kRoom: {
            const int n = static_cast<int>(r.addresses().size());
            if (yes || n < 2) return refuse();
            done(false);
            address_ = (address_ + across + n) % n;
            return;
        }
        case kCourse:
            done(yes);
            if (yes) return go(State::Course);
            s.course = static_cast<u8>((s.course + across + VersusSettings::kCourses) % VersusSettings::kCourses);
            s.weather = is_short(s.course) ? u8{0} : static_cast<u8>(weather_of(s.course, icon_of(r.settings().course, s.weather)));
            if (is_short(s.course)) s.night = 0;
            return r.choose(s);
        case kConditions:
            if (!yes) return refuse();
            done(true);
            return go(State::Options);
        case kMode:
            done(yes);
            if (yes) return go(State::Mode);
            s.mode = static_cast<u8>((s.mode + across + kBattleModes) % kBattleModes);
            if (!battle_mode(s.mode).asks_contact) s.contact = 1;
            return r.choose(s);
        case kContact:
            if (!battle_mode(s.mode).asks_contact) return refuse();
            done(yes);
            s.contact ^= 1;
            return r.choose(s);
        case kCar:
            done(yes);
            if (!yes) return next_car(across);
            if (garage_count() == 0) return next_car(1);
            fe_->pick_for_page = fe_->page;
            fe_->picked_car = garage_at_;
            return leave(kPlayerCarPage);
        case kShift: {
            if (always_assist()) return refuse();
            done(yes);
            const VersusPlayer& me = r.player(r.own());
            return r.choose_car(me.record, !me.automatic);
        }
        case kReady: {
            const bool now = !r.ready(r.own());
            if (now && !r.can_be_ready()) return refuse();
            done(yes);
            return r.set_ready(now);
        }
        default: return;
        }
    }
    void handle_entry(MenuCode code, int across, int down)
    {
        if (code == MenuCode::None) return;
        if (across != 0 || down != 0) {
            by_keyboard_ = false;
            if (down != 0) {
                const int to = key_row_ + down;
                play_menu_sound(to < 0 || to > kEndRow ? kMenuSoundRefused : kMenuSoundCursor);
                key_row_ = std::clamp(to, 0, kEndRow);
            } else if (key_row_ != kEndRow) {
                play_menu_sound(kMenuSoundCursor);
                key_col_ = (key_col_ + across + kKeyColumns) % kKeyColumns;
            }
        } else if (code == MenuCode::Start) {
            key_row_ = kEndRow;
        } else if (code == MenuCode::Back) {
            play_menu_sound(kMenuSoundBack);
            if (typed_.empty()) return leave(kMainMenuPage);
            typed_.pop_back();
        } else if (code == MenuCode::Confirm) {
            if (key_row_ == kEndRow) return end_typing();
            play_menu_sound(kMenuSoundConfirm);
            if (const char c = key_char(key_row_, key_col_)) type(c);
            else if (!typed_.empty()) typed_.pop_back();
        }
        keys_.set(key_row_ == kEndRow ? kEndRow * kKeyColumns : key_row_ * kKeyColumns + key_col_, pulse());
    }
    void end_typing()
    {
        if (phase_ != Phase::Steady) return;
        if (typed_.empty()) return play_menu_sound(kMenuSoundRefused);
        play_menu_sound(kMenuSoundConfirm);
        std::string error;
        ctx_->versus = VersusLobby::join(typed_, disc(), &error);
        if (!ctx_->versus) {
            TXRD2R_LOG_ERROR("versus: %s", error.c_str());
            tell("That is no room code or address.", static_cast<int>(State::Entry));
            return;
        }
        settle_in();
        go(State::Calling);
    }

    // --- What the screens show ---
    static void set_picture(ScreenView& v, i32 id, int picture) { v.set_property(v.item_by_id(id), kPictureProperty, static_cast<float>(picture)); }
    void pulse_arrows()
    {
        ScreenView& v = screens_[kCourses];
        v.play(kLoopSlot, anim(584), true, v.item_by_id(8));
        screens_[kMap].play(kLoopSlot, anim(211), true);
    }
    int option_value() const { return option_ == 0 ? choice_.direction : option_ == 1 ? icon_of(choice_.course, choice_.weather) : choice_.night; }
    void select_option()
    {
        ScreenView& v = screens_[kOptions];
        for (const i32 id : {28, 29, 30})
            for (const std::size_t c : v.children(v.item_by_id(id))) v.set_visible(c, false);
        for (const i32 id : {59, 60, 61}) v.set_visible(v.item_by_id(id), id == 59 + option_);
        v.play(kPulseSlot, anim(202), true, v.item_by_id(59 + option_));
        options_.attach(&v, 28 + option_);
        options_.restart(option_value(), pulse());
    }
    void fill()
    {
        switch (shown_state()) {
        case State::Course: return fill_courses();
        case State::Options: return fill_options();
        case State::Mode: return fill_modes();
        case State::Entry: return fill_typed();
        default: return fill_lines();
        }
    }
    void fill_courses()
    {
        ScreenView& v = screens_[kCourses];
        const std::array<int, 2> pair{sliding_ ? shown_course_ : choice_.course, choice_.course};
        for (i32 k = 0; k < 2; ++k) {
            const int c = pair[static_cast<std::size_t>(k)];
            set_picture(v, 4 + k, c);
            set_picture(v, 2 + k, 19 + c);
            v.set_visible(v.item_by_id(6 + k), !is_short(c));
            if (!is_short(c)) set_picture(v, 6 + k, 40 + c);
        }
        const bool still = phase_ == Phase::Steady && !sliding_;
        v.set_visible(v.item_by_id(8), still);
        ScreenView& map = screens_[kMap];
        map.set_visible(map.item_by_id(21), still);
        for (i32 i = 0; i < VersusSettings::kCourses; ++i) map.set_visible(map.item_by_id(i), still && i == choice_.course);
    }
    void fill_options()
    {
        ScreenView& v = screens_[kOptions];
        const bool steady = phase_ == Phase::Steady;
        for (const i32 group : {76, 78}) v.set_visible(v.item_by_id(group), steady);
        const auto mark = [&](i32 first, int count, int chosen) {
            for (int i = 0; i < count; ++i) v.set_visible(v.item_by_id(first + i), i == chosen);
        };
        mark(31, 2, choice_.direction);
        mark(33, 4, icon_of(choice_.course, choice_.weather));
        mark(37, 2, choice_.night);
        for (const i32 group : {18, 19}) {
            const auto items = v.children(v.item_by_id(group));
            for (std::size_t i = 0; i < items.size(); ++i) v.set_property(items[i], kOpacityProperty, i == 0 || !is_short(choice_.course) ? 1.0f : kDimmed);
        }
        const auto text = [&](i32 id, u32 string, u32 palette) { v.set_text(v.item_by_id(id), steady ? str(string) : std::vector<u16>{}, palette); };
        text(0, kWayLabel, kLabelPalette);
        text(2, kWeatherLabel, kLabelPalette);
        text(4, kTimeLabel, kLabelPalette);
        text(1, kSlope + choice_.direction, 0);
        text(3, kWeatherName[choice_.weather], 0);
        text(5, kTime + choice_.night, 0);
    }
    static std::vector<u16> name_of(const BattleMode& m, const std::function<std::vector<u16>(u32)>& string)
    {
        return m.name ? ascii_to_glyphs(m.name) : string(m.name_id);
    }
    std::vector<u16> mode_name(int mode) const
    {
        return name_of(battle_mode(mode), [&](u32 id) { return str(id); });
    }
    void fill_modes()
    {
        ScreenView& v = screens_[kModes];
        for (int i = 0; i < 3; ++i) set_picture(v, 2 + i, 7 + battle_mode(top_ + i).icon);
        const auto lights = v.children(v.item_by_id(17));
        for (std::size_t i = 0; i < lights.size(); ++i) v.set_visible(lights[i], phase_ == Phase::Steady && static_cast<int>(i) == choice_.mode - top_);
        v.set_text(v.item_by_id(12), phase_ == Phase::Steady ? mode_name(choice_.mode) : std::vector<u16>{});
    }
    void draw_more_modes() // the original has three, which need no arrows
    {
        if (!fe_->text) return;
        if (top_ > 0) fe_->text->draw({136, 280, 156, 296, 0, 0x14}, ascii_to_glyphs("<"));
        if (top_ + 3 < kBattleModes) fe_->text->draw({612, 280, 632, 296, 0, 0x11}, ascii_to_glyphs(">"));
    }

    std::vector<u16> car_name(const VersusPlayer& p) const
    {
        if (p.record.size() != VersusPlayer::kRecordSize) return ascii_to_glyphs("NO CAR");
        return str(kCarNameFirstString + static_cast<u32>(p.record[8] | p.record[9] << 8));
    }
    std::vector<Line> lines() const
    {
        std::vector<Line> out;
        const State s = shown_state();
        if (s == State::Calling) {
            out.push_back({"ROOM", ascii_to_glyphs(typed_)});
            out.push_back({"", ascii_to_glyphs(ctx_->versus && ctx_->versus->looking_up() ? "Looking it up..." : "Calling...")});
            return out;
        }
        if (!ctx_->versus) return out;
        const VersusLobby& r = room();
        if (s == State::Result) return result_lines(*r.outcome());
        const VersusSettings& c = r.settings();
        const bool host = r.hosting();
        if (host) {
            const auto& a = r.addresses();
            const std::string code = a.empty() ? "NO NETWORK" : net::room_code(a[static_cast<std::size_t>(address_) % a.size()]);
            out.push_back({"ROOM CODE", ascii_to_glyphs(code), a.size() > 1});
        } else {
            const int ping = r.link().ping();
            out.push_back({"CONNECTION", ascii_to_glyphs(ping < 0 ? "OK" : std::to_string(ping) + " ms")});
        }
        out.push_back({"COURSE", str(kCourseName[c.course]), host});
        std::vector<u16> conditions = str(kSlope + c.direction);
        for (const u32 id : {kWeatherName[c.weather], kTime + c.night}) {
            const auto space = ascii_to_glyphs(" "), word = str(id);
            conditions.insert(conditions.end(), space.begin(), space.end());
            conditions.insert(conditions.end(), word.begin(), word.end());
        }
        out.push_back({"CONDITIONS", conditions});
        out.push_back({"BATTLE MODE", mode_name(c.mode), host});
        out.push_back({"COLLISION", ascii_to_glyphs(c.contact != 0 ? "ON" : "OFF"), host && battle_mode(c.mode).asks_contact});
        const VersusPlayer& me = r.player(r.own());
        out.push_back({"CAR", car_name(me), true});
        out.push_back({"SHIFT", ascii_to_glyphs(me.automatic ? "AT" : "MT"), !always_assist()});
        out.push_back({"READY", ascii_to_glyphs(r.ready(r.own()) ? "YES" : "NO"), r.can_be_ready(), r.ready(r.own())});
        return out;
    }
    std::vector<Line> result_lines(const VersusOutcome& o) const
    {
        const VersusLobby& r = room();
        std::vector<Line> out;
        const auto name = [&](std::size_t i) { return r.racer(i).name; };
        out.push_back({"BATTLE MODE", mode_name(r.race_settings().mode)});
        out.push_back({"WINNER", ascii_to_glyphs(o.winner == 1 || o.winner == 2 ? name(static_cast<std::size_t>(o.winner - 1)) : "DRAW"), false, true});
        if (o.reason == VersusRace::kRetired) out.push_back({"", ascii_to_glyphs(o.winner == 3 ? "Both retired" : name(o.winner == 1 ? 1 : 0) + " retired")});
        out.push_back({"TIME", ascii_to_glyphs(clock_text(o.time[r.own()]))});
        for (std::size_t i = 0; i < 2; ++i) {
            const int kind = o.mode.kind;
            const std::string label = (i == 0 ? "1P " : "2P ") + name(i);
            if (kind == 1 || kind == 6) out.push_back({label, ascii_to_glyphs(std::to_string(o.score[i]) + " pts")});
            else if (kind == 0 || kind == 5) out.push_back({label, ascii_to_glyphs("SP " + std::to_string(std::max(o.life[i], 0) * 100 / kFullSpirit) + "%")});
        }
        const auto wins = r.wins();
        out.push_back({"WINS", ascii_to_glyphs(name(0) + " " + std::to_string(wins[0]) + " - " + std::to_string(wins[1]) + " " + name(1))});
        return out;
    }
    void fill_lines()
    {
        ScreenView& v = rows_view();
        const auto all = lines();
        const bool steady = phase_ == Phase::Steady || asks(state_);
        for (int i = 0; i < kMostLines; ++i) {
            const auto at = static_cast<std::size_t>(i);
            const bool there = at < all.size();
            const auto y = static_cast<float>(strip_shown() ? kRoomDrop + kRoomPitch * i : kLinePitch * i);
            for (const i32 group : {31, 111, 151}) v.set_property(v.item_by_id(group + i), kYProperty, y);
            v.set_visible(v.item_by_id(151 + i), there);
            v.set_visible(v.item_by_id(111 + i), there && steady && shown_state() == State::Room && i == row_);
            v.set_text(v.item_by_id(i == 9 ? 30 : 3 * i + 2), there && steady ? ascii_to_glyphs(all[at].label) : std::vector<u16>{});
        }
    }
    void draw_lines() const
    {
        if (!fe_->text || (phase_ != Phase::Steady && !asks(state_))) return;
        constexpr int kLeft = 256, kRight = 560, kFirst = 73, kArrow = 16; // px, of GAME CONFIG's page
        constexpr u32 kCentred = 0x12, kAtLeft = 0x11, kAtRight = 0x14;
        const auto all = lines();
        for (std::size_t i = 0; i < all.size(); ++i) {
            const Line& l = all[i];
            const int at = static_cast<int>(i), y = kFirst + (strip_shown() ? kRoomDrop + kRoomPitch * at : kLinePitch * at);
            fe_->text->draw({kLeft, y, kRight, y + 16, 0, kCentred, 1, l.lit ? kChosenPalette : 0}, l.value);
            if (!l.arrows || shown_state() != State::Room || static_cast<int>(i) != row_) continue;
            fe_->text->draw({kLeft, y, kLeft + kArrow, y + 16, 0, kAtLeft, 1, 0}, ascii_to_glyphs("<"));
            fe_->text->draw({kRight - kArrow, y, kRight, y + 16, 0, kAtRight, 1, 0}, ascii_to_glyphs(">"));
        }
    }

    // --- The room's pictures ---
    void show_cars(GameContext& ctx)
    {
        for (std::size_t i = 0; i < 2; ++i) {
            const VersusPlayer& p = room().player(i);
            const auto car = room().here(i) ? SaveState::record_car(p.record) : SaveState::GarageCar{};
            const bool there = db_ && car.car >= 0 && db_->car(car.car);
            if (db_) cars_[i].show(ctx, *db_, there ? car.car : -1, there && car.colour >= 0 ? car.colour : -1, there ? car_tuning(p.record) : CarTuning{});
            cars_[i].turn();
        }
    }
    void draw_strip(GameContext& ctx)
    {
        if (phase_ != Phase::Steady && !asks(state_)) return;
        draw_player(ctx, 0, kPanelLeft);
        draw_course(ctx.renderer, kPanelLeft + kPanelStep);
        draw_player(ctx, 1, kPanelLeft + 2 * kPanelStep);
    }
    void draw_player(GameContext& ctx, std::size_t i, int x)
    {
        constexpr int kEdge = 4;
        constexpr float kCarWidth = 216, kCarHeight = kCarWidth * kScreenHeight / kScreenWidth; // the showroom's picture has much air
        Renderer2D& r = ctx.renderer;
        const VersusPlayer& p = room().player(i);
        const bool here = room().here(i);
        r.fill(static_cast<float>(x), kStripTop, kPanelWidth, kStripHeight, kPanel);
        r.set_clip(x, kStripTop, x + kPanelWidth, kStripTop + kStripHeight);
        if (here) cars_[i].draw(ctx, static_cast<float>(x) + (kPanelWidth - kCarWidth) / 2, kStripTop + (kStripHeight - kCarHeight) / 2, kCarWidth, kCarHeight);
        r.clear_clip();
        if (!fe_->text) return;
        const auto line = [&](int y, u32 align, const std::vector<u16>& text, u32 palette) {
            fe_->text->draw({x + kEdge, y, x + kPanelWidth - kEdge, y + kTextHeight, 0, align, 1, palette, true}, text);
        };
        line(kStripTop + 2, 0x11, ascii_to_glyphs(std::string(i == 0 ? "1P " : "2P ") + (here ? p.name : "")), 0);
        if (!here) return line(kStripTop + (kStripHeight - kTextHeight) / 2, 0x12, ascii_to_glyphs("Waiting..."), 0);
        const int name_at = kStripTop + kStripHeight - kTextHeight - 2;
        line(name_at, 0x12, car_name(p), 0);
        if (room().ready(i)) line(name_at - kTextHeight, 0x12, ascii_to_glyphs("READY"), kChosenPalette);
    }
    void draw_course(Renderer2D& r, int x) const
    {
        constexpr float kTile = 30, kGap = 4, kNameHeight = 17.6f;
        const VersusSettings& s = room().settings();
        const ScreenView& page = screens_[kOptions];
        const auto picture = [&](u32 number) {
            return r.texture({page.entry(), static_cast<u32>(page.file().tim2_offset), number, 0}, false);
        };
        picture_.draw_in(r, x, kStripTop, kPanelWidth, kStripHeight);
        const auto left = static_cast<float>(x);
        r.fill(left, kStripTop, kPanelWidth, kNameHeight + 8, kBand); // the name is white, and so is snow
        if (const Texture* name = picture(s.course)) r.draw_scaled(*name, left - 4, kStripTop + 4, kPanelWidth, kNameHeight);
        float at = left + kGap;
        const float y = kStripTop + kStripHeight - kGap - kTile;
        for (const u32 icon : {kWayPicture[s.direction], kWeatherPicture[s.weather], kTimePicture[s.night]}) {
            if (const Texture* tile = picture(kTilePicture)) r.draw_scaled(*tile, at, y, kTile * 80 / 64, kTile * 80 / 64); // of 80 units under icons of 64
            if (const Texture* t = picture(icon)) r.draw_scaled(*t, at, y, kTile, kTile);
            at += kTile + kGap;
        }
    }

    // What the keyboard has pictures of is shown as the name entry does; an address in the menu's letters.
    bool in_pictures() const
    {
        return typed_.size() <= static_cast<std::size_t>(kMostSprites) && std::all_of(typed_.begin(), typed_.end(), [](char c) { return key_of(c) >= 0; });
    }
    void fill_typed()
    {
        ScreenView& kb = screens_[kKeyboard];
        const bool pictures = in_pictures();
        const float width = letters_.empty() ? 40 : kb.property(letters_[0], kWidthProperty);
        const float across = kb.property(kb.item_by_id(105), kWidthProperty), half = across / 2;
        const auto n = static_cast<float>(typed_.size());
        for (std::size_t i = 0; i < letters_.size(); ++i) {
            const bool on = pictures && i < typed_.size();
            const float x = half + (static_cast<float>(i) - (n - 1) / 2) * width - across / 20; // 0x322340
            const float picture = on ? static_cast<float>(key_of(typed_[i])) : 0;
            const auto put = [&](std::size_t item, float which) {
                kb.set_visible(item, on);
                if (!on) return;
                kb.set_property(item, kPictureProperty, which);
                kb.set_property(item, kXProperty, x);
            };
            put(letters_[i], picture);
            if (i < reflections_.size()) put(reflections_[i], picture + 64);
        }
    }
    void draw_typed() const
    {
        if (!fe_->text) return;
        fe_->text->draw({40, 30, 600, 46, 0, 0x12}, ascii_to_glyphs("ROOM CODE"));
        if (!in_pictures()) fe_->text->draw({40, 88, 600, 104, 0, 0x12}, ascii_to_glyphs(typed_));
    }

    std::vector<u16> help() const
    {
        const auto own = [](const char* s) { return ascii_to_glyphs(s); };
        switch (state_) {
        case State::Course: return str(kCourseHelp);
        case State::Options: return str(option_ == 0 ? kWayHelp : option_ == 1 ? kWeatherHelp : kTimeHelp);
        case State::Mode: return mode_help(choice_.mode);
        case State::Shift: return str(answer_ == 0 ? 846 : 847);
        case State::Entry: return own("Enter the code of the room, or type its address.");
        case State::Result: return own("Confirm to go back to the room.");
        case State::Room: break;
        default: return {};
        }
        const VersusLobby& r = room();
        const bool host = r.hosting();
        if (!host && row_ >= kCourse && row_ <= kContact) return row_ == kMode ? mode_help(r.settings().mode) : own("1PLAYER chooses this.");
        switch (row_) {
        case kRoom: {
            if (!host) return own("The time to the other player and back.");
            const auto& a = r.addresses();
            if (a.empty()) return own("This machine is in no network.");
            return ascii_to_glyphs("Tell your friend this code, or " + net::to_text(a[static_cast<std::size_t>(address_) % a.size()]));
        }
        case kCourse: return str(kCourseHelp);
        case kConditions: return own("Select the start, the weather and the time.");
        case kMode: return mode_help(r.settings().mode);
        case kContact: return own(battle_mode(r.settings().mode).asks_contact ? "Turn collisions between the cars on or off." : "An SP Battle needs collisions.");
        case kCar: return garage_count() > 0 ? own("Select a car from your garage.") : own("Your garage is empty: select any car.");
        case kShift: return str(r.player(r.own()).automatic ? 846 : 847);
        case kReady: return own(!r.here(1 - r.own()) ? "The other player isn't here yet." : r.ready(r.own()) ? "Waiting for the other player." : "The race starts once both are ready.");
        default: return {};
        }
    }
    std::vector<u16> mode_help(int mode) const
    {
        const BattleMode& m = battle_mode(mode);
        return m.help ? ascii_to_glyphs(m.help) : str(m.help_id);
    }

    static constexpr int kMostLines = 10;   // GAME CONFIG's
    static constexpr int kDealerCars = 300; // no id is as high

    FrontEnd* fe_ = nullptr;
    GameContext* ctx_ = nullptr;
    SaveState* save_ = nullptr;
    std::shared_ptr<const CarDatabase> db_;
    std::vector<ScreenView> screens_;
    Dialog question_, message_;
    MenuCodeReader reader_;
    State state_ = State::Room, next_ = State::Room, behind_ = State::Room;
    Phase phase_ = Phase::Opening;
    struct {
        ScreenIndex screen = kRows;
        u32 anim = 477;
    } exit_;
    bool opened_ = false, leaving_ = false;

    int row_ = kCourse, address_ = 0;
    int garage_at_ = 0, dealer_car_ = 0;
    bool always_assist_ = false;

    VersusSettings choice_; // on the pages of the original, until it is confirmed
    int shown_course_ = 0, option_ = 0, top_ = 0, answer_ = 0;
    bool sliding_ = false;
    std::size_t slide_slot_ = kSlideRightSlot;
    FrameCursor options_, icons_, keys_;
    CoursePicture picture_;
    std::array<CarView, 2> cars_{CarView{"versus-car-1", kGarageStudioEntry}, CarView{"versus-car-2", kGarageStudioEntry}};

    std::string told_;
    int after_message_ = 0;
    bool message_closing_ = false;

    std::string typed_;
    int key_row_ = 0, key_col_ = 0;
    bool by_keyboard_ = false, key_down_ = false;
    std::vector<std::size_t> letters_, reflections_;
};

} // namespace

std::unique_ptr<FrontEndPage> make_versus_page() { return std::make_unique<VersusPage>(); }

} // namespace txrd2r
