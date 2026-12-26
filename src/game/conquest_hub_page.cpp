// Pages 12 and 13: the Conquest hub, "Kaido World", by day and by night (docs/specs/frontend.md §10, §27).
//
// Screens 81 (status panel, 19,620), 82 or 83 (the HOME bar with 7 or 8 icons, 19,618 / 19,619) and 86 (the message
// window, 19,623), plus the shared YES/NO window; at night also 84 and 85 (TODAY'S BATTLE, 19,621 and 19,622). In the
// morning the news show comes before the menu (news_show.hpp).
#include "audio/menu_sound.hpp"
#include "base/ee_float.hpp"
#include "base/log.hpp"
#include "formats/car_db.hpp"
#include "formats/race_table.hpp"
#include "formats/text.hpp"
#include "game/car_record.hpp"
#include "game/car_view.hpp"
#include "game/front_end.hpp"
#include "game/new_day.hpp"
#include "game/news_show.hpp"
#include "game/progress.hpp"
#include "game/save_editor.hpp"
#include "input/menu_code.hpp"
#include "menu/cursor.hpp"
#include "menu/dialog.hpp"
#include "menu/frame_cursor.hpp"
#include "menu/help_bar.hpp"
#include "menu/screen_view.hpp"
#include "menu/text_draw.hpp"
#include "save/autosave.hpp"
#include "save/system_data.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <vector>

namespace txrd2r {

namespace {

constexpr u32 kPanelEntry = 19620, kBar7Entry = 19618, kBar8Entry = 19619, kWindowEntry = 19623, kSpecRowEntry = 19585,
              kSheetBackEntry = 19621, kSheetEntry = 19622;

// One layout of the HOME bar (frontend.md §10.1, §10.4).
struct BarLayout {
    u32 entry;
    int count;
    i32 icons, frames, name; // group, group, text box
    u32 enter_anim;          // slot 0 of the bar
    u32 all_mask, no_car_mask;
    std::array<int, 8> page; // or kEndGame, kTodaysBattles
    std::array<int, 8> picture; // of the panel, of the icon under the cursor (0x241160, 0x2410E0, 0x246780, 0x246700)
    std::array<u32, 8> name_text, help_text;
};
constexpr int kEndGame = -1, kTodaysBattles = -2;
constexpr BarLayout kDayBar7{kBar7Entry, 7, 26, 27, 24, 728, 0x7F, 0x62,
                             {10, 39, 11, 43, 13, 22, kEndGame, 0},
                             {2, 3, 4, 5, 6, 7, 8, 0},
                             {974, 975, 976, 977, 978, 997, 982, 0},
                             {2542, 2543, 2544, 2545, 2546, 2547, 2552, 0}};
constexpr BarLayout kDayBar8{kBar8Entry, 8, 29, 30, 27, 729, 0xFF, 0xA2,
                             {10, 39, 11, 43, 13, 22, 14, kEndGame},
                             {2, 3, 4, 5, 6, 7, 9, 8},
                             {974, 975, 976, 977, 978, 997, 981, 982},
                             {2542, 2543, 2544, 2545, 2546, 2547, 2548, 2552}};
constexpr BarLayout kNightBar7{kBar7Entry, 7, 26, 27, 24, 728, 0x77, 0x77,
                               {10, 16, 11, 43, kTodaysBattles, 22, kEndGame, 0},
                               {2, 10, 4, 5, 6, 7, 8, 0},
                               {974, 980, 976, 977, 979, 997, 982, 0},
                               {2542, 2549, 2544, 2545, 2550, 2547, 2552, 0}};
constexpr BarLayout kNightBar8{kBar8Entry, 8, 29, 30, 27, 729, 0xF7, 0xF7,
                               {10, 16, 11, 43, kTodaysBattles, 22, 14, kEndGame},
                               {2, 10, 4, 5, 6, 7, 9, 8},
                               {974, 980, 976, 977, 979, 997, 981, 982},
                               {2542, 2549, 2544, 2545, 2550, 2547, 2548, 2552}};

constexpr u32 kPanelEnterAnim = 725, kPanelLoopAnim = 726;
// The panel: the player's two titles, the fans, and what is waiting to be read
constexpr i32 kTitlesText = 29, kFansText = 30, kStageMark = 28;
constexpr std::array<std::array<u32, 2>, 3> kWaiting{{{31, 2557}, {32, 2558}, {33, 2559}}};
constexpr u32 kTitles = 816, kFirstTitle = 1616, kSecondTitle = 1672, kNumber = 806;
// The picture of the icon under the cursor: another icon fades from the old one to the new one (0x2210F0)
constexpr i32 kOldPicture = 48, kNewPicture = 49;
constexpr u32 kPictureAnim = 727;
constexpr std::size_t kPictureSlot = 13;
// The day's or the night's look: the fifth icon, and the panel's two drawings
constexpr i32 kClockIcon = 6, kPictureProperty = 0, kFrameProperty = 23;
constexpr std::array<i32, 2> kPanelDrawings{43, 44};
constexpr int kSunPicture = 5, kMoonPicture = 9;

// TODAY'S BATTLE (0x2467F0)
constexpr u32 kSheetBackAnim = 730, kSheetLightsAnim = 731, kSheetEnterAnim = 732, kRowsUpAnim = 733, kRowsDownAnim = 734, kArrowPulse = 584;
constexpr std::size_t kArrowSlot = 2, kRowsDownSlot = 11, kRowsUpSlot = 12;
constexpr i32 kSheetTitles = 113, kArrows = 109, kFirstRowText = 2;
constexpr int kRows = 5; // and a sixth that shows while they move
constexpr u32 kToday = 2553, kTotal = 2554, kPercent = 1034, kNothing = 786, kLabelPalette = 4, kDriverName = 1728;
constexpr u32 kWindowOpenAnim = 735, kWindowExitAnim = 736;
constexpr i32 kWindowText = 18;
constexpr std::size_t kEnterSlot = 0, kExitSlot = 1;
constexpr float kDisabledOpacity = 0.3f;
constexpr i32 kOpacityProperty = 15;

// frontend.md §10.5: message kinds -> first string and page count (0x3D9D50, 0x3D9E60).
constexpr std::array<u32, 12> kMessageFirst{2562, 2565, 2569, 2572, 2574, 2577, 2578, 2581, 2582, 2583, 2584, 2585};
constexpr std::array<int, 12> kMessagePages{3, 4, 3, 2, 3, 1, 3, 1, 1, 1, 1, 1};

constexpr u32 kEndQuestion = 2560, kSaveQuestion = 2561;
constexpr int kYes = 0, kNo = 1;

// What the messages name (0x31B030, 0x31B0A0)
constexpr std::array<u32, 21> kCourseName{714, 722, 713, 717, 723, 716, 725, 715, 719, 718, 724, 733, 726, 727, 728, 729, 731, 732, 730, 720, 721};
constexpr std::array<u32, 3> kAbsolute{2586, 2587, 2588}; // the challenges of the last three courses
constexpr u32 kRivalName = 1087;

enum class State { Menu, News, Message, Battles, EndQuestion, SaveQuestion, Editor };

class ConquestHubPage final : public FrontEndPage {
public:
    explicit ConquestHubPage(bool night) : night_(night) {}

    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        fe_ = &fe;
        save_ = ctx.system_data ? &ctx.system_data->state() : nullptr;
        autosave_ = ctx.autosave;
        // frontend.md §10.2: the theater flag picks the bar; 0x237E80 queues the messages due.
        const bool theater = save_ && save_->theater_open();
        bar_ = night_ ? (theater ? &kNightBar8 : &kNightBar7) : (theater ? &kDayBar8 : &kDayBar7);
        std::string missing;
        db_ = CarDatabase::load(ctx.vfs, &missing);
        if (!db_) TXRD2R_LOG_ERROR("Conquest hub: %s", missing.c_str());
        if (save_ && db_) bring_up_to_date(*save_, ctx.vfs, *db_);
        if (const auto progress = save_ ? Progress::load(ctx.vfs, nullptr) : std::nullopt) progress->tell(*save_);
        if (save_) shown_ = *save_;
        for (const u32 e : {kPanelEntry, bar_->entry, kWindowEntry, kSpecRowEntry, kSheetBackEntry, kSheetEntry}) {
            std::string error;
            auto v = ScreenView::load(ctx.vfs, e, &error);
            if (!v) {
                TXRD2R_LOG_ERROR("Conquest hub screen %u: %s", e, error.c_str());
                return;
            }
            screens_.push_back(std::move(*v));
        }
        yes_no_.load(ctx.vfs, Dialog::Kind::YesNo);
        frames_.attach(&bar(), bar_->frames);
        // frontend.md §10.3: the starting cursor by the page entered from.
        switch (fe.previous_page) {
        case 10: cursor_ = 0; break;
        case 39:
        case 16: cursor_ = 1; break;
        case 11: cursor_ = 2; break;
        case 43: cursor_ = 3; break;
        case 22: cursor_ = 5; break;
        case 14: cursor_ = bar_->count == 8 ? 6 : 0; break;
        case kSystemDataPage: cursor_ = bar_->count - 1; break;
        default: cursor_ = 0; break;
        }
        collect_battles();
        apply_clock();
        // §10.6: a new morning, or the first page there is
        if (save_ && !night_ && (fe.previous_page == kNightHubPage || fe.previous_page < 0))
            news_.start(ctx, shown_, db_ ? &*db_ : nullptr);
        open_state(news_.showing() ? State::News : State::Menu, /*from=*/State::Menu, /*first=*/true);
    }

    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.size() != kScreens) return;
        const MenuCode code = reader_.next(ctx.pad);
        const bool no_car = save_ && save_->has_event(SaveState::kEventNoCar);
        mask_ = no_car ? bar_->no_car_mask : bar_->all_mask;

        if (closing_) step_close();
        if (opening_) step_open();
        const bool busy = closing_ || opening_ || yes_no_.busy();

        if (!busy) {
            switch (state_) {
            case State::Menu:
                // frontend.md §10.4: a waiting message takes over the menu.
                if (const auto m = save_ ? save_->first_event(SaveState::kEventMessage) : std::nullopt) {
                    take(*m);
                    switch_to(State::Message);
                } else if (save_ && editor_code_.next(code)) {
                    play_menu_sound(kMenuSoundConfirm);
                    editor_.open(*save_);
                    switch_to(State::Editor);
                } else {
                    handle_menu(ctx, code);
                }
                break;
            case State::Editor: handle_editor(code); break;
            case State::Message:
                if (code == MenuCode::Confirm) {
                    play_menu_sound(kMenuSoundConfirm);
                    ++message_page_;
                    if (message_page_ >= kMessagePages[static_cast<std::size_t>(message_kind_)]) {
                        if (save_) save_->remove_first_event(SaveState::kEventMessage);
                        message_done_ = true;
                    }
                    switch_to(State::Message); // the window closes and opens for each page
                }
                break;
            case State::News:
                if (code == MenuCode::Back) play_menu_sound(kMenuSoundRefused);
                if (code != MenuCode::Confirm) break;
                play_menu_sound(kMenuSoundConfirm);
                if (!news_.next()) switch_to(State::Menu);
                break;
            case State::Battles: handle_battles(ctx, code); break;
            case State::EndQuestion:
            case State::SaveQuestion: handle_question(code); break;
            }
        }

        if (state_ == State::News) {
            if (const TextBank* bank = fe.text ? fe.text->bank() : nullptr) news_.frame(ctx, *bank);
            fe.help_hints = HelpBar::kHintOk;
            return;
        }

        // Per frame, like the original's draw (0x242B70): the mask, the frame, the texts.
        apply_mask();
        frames_.advance();
        bar().advance(kEnterSlot);
        panel().advance(kEnterSlot);
        panel().advance(kExitSlot); // 726 loops
        window().advance(kEnterSlot);
        advance_picture();
        if (const TextBank* bank = fe.text ? fe.text->bank() : nullptr) {
            bar().set_text(bar().item_by_id(bar_->name), bank->string(bar_->name_text[static_cast<std::size_t>(cursor_)]));
            fill_panel(*bank, no_car);
            if (state_ == State::Message && !message_done_)
                window().set_text(window().item_by_id(kWindowText), message_text(*bank));
            if (state_ == State::Battles) fill_battles(*bank);
        }
        if (state_ == State::EndQuestion || state_ == State::SaveQuestion)
            yes_no_.frame(fe.text, answer_, static_cast<int>(state_ == State::EndQuestion ? kEndQuestion : kSaveQuestion));
        else
            yes_no_.frame(fe.text, answer_, -1);

        // Help-bar hints (frontend.md §10.4): 7 in the menu (6 before the first car), 2 otherwise.
        if (state_ == State::Menu)
            fe.help_hints = no_car ? (HelpBar::kHintOk | HelpBar::kHintCancel)
                                   : (HelpBar::kHintShortcut | HelpBar::kHintOk | HelpBar::kHintCancel);
        else
            fe.help_hints = HelpBar::kHintOk;
    }

    void draw(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.size() != kScreens) return;
        if (state_ == State::News) {
            news_.draw(ctx, fe.text);
            if (fe.help_bar) fe.help_bar->draw(ctx.renderer, fe.text, -1, fe.help_hints);
            return;
        }
        if (state_ == State::Battles) {
            sheet_back().draw(ctx.renderer, fe.text);
            sheet().draw(ctx.renderer, fe.text);
            if (fe.help_bar) fe.help_bar->draw(ctx.renderer, fe.text, -1, fe.help_hints);
            return;
        }
        panel().draw(ctx.renderer, fe.text);
        draw_car(ctx, fe);
        bar().draw(ctx.renderer, fe.text);
        if (state_ == State::Message && window_shown_) window().draw(ctx.renderer, fe.text);
        if (yes_no_.shown()) yes_no_.draw(ctx.renderer, fe.text);
        if (state_ == State::Editor && !closing_) {
            editor_.draw(ctx.renderer, fe.text);
            if (fe.help_bar) fe.help_bar->draw(ctx.renderer, fe.text, ascii_to_glyphs(editor_.help(ctx.renderer.shown_keys())), HelpBar::kHintOk | HelpBar::kHintCancel);
            return;
        }
        const int help = state_ == State::Menu ? static_cast<int>(bar_->help_text[static_cast<std::size_t>(cursor_)]) : -1;
        if (fe.help_bar) fe.help_bar->draw(ctx.renderer, fe.text, help, fe.help_hints);
    }

private:
    ScreenView& panel() { return screens_[0]; }
    ScreenView& bar() { return screens_[1]; }
    ScreenView& window() { return screens_[2]; }
    ScreenView& spec_row() { return screens_[3]; }
    ScreenView& sheet_back() { return screens_[4]; }
    ScreenView& sheet() { return screens_[5]; }
    const Anim* anim(u32 n) const { return fe_ ? fe_->anim(n) : nullptr; }

    void apply_mask()
    {
        const auto kids = bar().children(bar().item_by_id(bar_->icons));
        for (std::size_t i = 0; i < kids.size() && i < 32; ++i)
            bar().set_property(kids[i], kOpacityProperty, ((mask_ >> i) & 1u) ? 1.0f : kDisabledOpacity);
    }

    void handle_menu(GameContext& ctx, MenuCode code)
    {
        const int step = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        if (step != 0) {
            const CursorMove m = move_cursor(mask_, cursor_, step);
            play_menu_sound(m.kind == MoveKind::Stayed ? kMenuSoundRefused : kMenuSoundCursor);
            if (m.index != cursor_) {
                cursor_ = m.index;
                frames_.set(cursor_, anim(FrameCursor::kPulseAnim));
            }
            return;
        }
        if (code == MenuCode::Back) {
            // 0x240100: Back doesn't leave the page, it moves the cursor to END GAME.
            play_menu_sound(kMenuSoundBack);
            cursor_ = bar_->count - 1;
            frames_.set(cursor_, anim(FrameCursor::kPulseAnim));
            return;
        }
        if (code == MenuCode::Confirm) {
            if (!((mask_ >> cursor_) & 1u)) {
                play_menu_sound(kMenuSoundRefused);
                return;
            }
            play_menu_sound(kMenuSoundConfirm);
            const int page = bar_->page[static_cast<std::size_t>(cursor_)];
            if (page == kTodaysBattles) {
                switch_to(State::Battles);
            } else if (page >= 0) {
                if (page == kNightHubPage) pass_time(ctx); // 0x2409E0
                fe_->request_page(page, true); // 0x240220: every request uses the timer
            } else {
                answer_ = kNo; // "End Conquest Mode?" starts on NO
                switch_to(State::EndQuestion);
            }
        }
    }

    void handle_editor(MenuCode code)
    {
        const SaveEditor::Result result = editor_.handle(code);
        if (result == SaveEditor::Result::Open) return;
        if (result == SaveEditor::Result::Save) {
            editor_.apply(*save_); // Autosave sees the change
            shown_ = *save_;
        }
        switch_to(State::Menu);
    }

    // 0x23A700, on the way from the day's page to the night's and back
    void pass_time(GameContext& ctx)
    {
        std::string error;
        u32 seed = static_cast<u32>(ctx.frame);
        if (save_ && db_ && !step_clock(*save_, ctx.vfs, *db_, seed, &error)) TXRD2R_LOG_ERROR("day and night: %s", error.c_str());
    }

    // The sheet can't be left the way it came: Confirm ends the day (0x245860), Back does nothing.
    void handle_battles(GameContext& ctx, MenuCode code)
    {
        const int step = code == MenuCode::Up ? -1 : code == MenuCode::Down ? 1 : 0;
        if (step != 0) {
            const int to = std::clamp(top_ + step, 0, top_most());
            play_menu_sound(to == top_ ? kMenuSoundRefused : kMenuSoundCursor);
            if (to == top_) return;
            rows_from_ = top_;
            top_ = to;
            rows_slot_ = step > 0 ? kRowsUpSlot : kRowsDownSlot;
            sheet().play(rows_slot_, anim(step > 0 ? kRowsUpAnim : kRowsDownAnim), false);
            pulse_arrows();
        } else if (code == MenuCode::Back) {
            play_menu_sound(kMenuSoundBack);
        } else if (code == MenuCode::Confirm && !leaving_) {
            play_menu_sound(kMenuSoundConfirm);
            leaving_ = true;
            pass_time(ctx);
            fe_->request_page(kConquestHubPage, true);
        }
    }

    // Who was raced today, in the order they were met
    void collect_battles()
    {
        for (const int driver : shown_.drivers_met_today()) met_.push_back(driver);
    }
    int top_most() const { return std::max(0, static_cast<int>(met_.size()) - kRows); }
    void pulse_arrows() { sheet().play(kArrowSlot, anim(kArrowPulse), true, sheet().item_by_id(kArrows)); }

    void fill_battles(const TextBank& bank)
    {
        ScreenView& v = sheet();
        sheet_back().advance(kEnterSlot);
        sheet_back().advance(kExitSlot);
        v.advance(kEnterSlot);
        v.advance(kArrowSlot);
        if (rows_from_ != top_ && !v.advance(rows_slot_)) rows_from_ = top_;
        const bool scrolls = top_most() > 0;
        v.set_visible(v.item_by_id(kArrows), scrolls && !opening_ && !closing_);
        v.set_visible(v.item_by_id(0), top_ > 0);
        v.set_visible(v.item_by_id(1), top_ < top_most());
        if (opening_) return;

        const auto number = [&](i32 item, int n) { v.set_text(v.item_by_id(item), format_text(bank.string(kNumber), {TextArg::num(n)})); };
        const auto share = [&](i32 item, SaveState::Tally t) {
            const int all = t.won + t.lost;
            const ee::Real percent = all == 0 ? ee::Real(0.0f)
                                              : ee::Real(100.0f) * ee::Real(static_cast<float>(t.won)) / ee::Real(static_cast<float>(all));
            v.set_text(v.item_by_id(item), all == 0 ? bank.string(kNothing) : format_text(bank.string(kPercent), {TextArg::real(percent.v)}));
        };
        v.set_text(v.item_by_id(kSheetTitles), titles(bank));
        v.set_text(v.item_by_id(72), bank.string(kToday), kLabelPalette);
        v.set_text(v.item_by_id(73), bank.string(kTotal), kLabelPalette);
        const SaveState::Tally today = shown_.battles_today(), ever = shown_.battles();
        number(74, today.won);
        number(76, today.lost);
        share(78, today);
        number(75, ever.won);
        number(77, ever.lost);
        share(79, ever);
        for (int r = 0; r <= kRows; ++r) {
            // while the rows go down, the sixth is the one that comes in above them
            const bool above = r == kRows && rows_from_ > top_;
            const std::size_t i = static_cast<std::size_t>(above ? top_ : rows_from_ + r);
            const i32 item = kFirstRowText + 3 * r;
            if (i >= met_.size() || (r == kRows && !scrolls)) {
                for (i32 k = 0; k < 3; ++k) v.set_text(v.item_by_id(item + k), {});
                continue;
            }
            const SaveState::Tally t = shown_.battles_today(met_[i]);
            v.set_text(v.item_by_id(item), bank.string(kDriverName + static_cast<u32>(met_[i])));
            number(item + 1, t.won);
            number(item + 2, t.lost);
        }
    }

    // The sun or the moon on the fifth icon and the drawings of the panel, once and for all
    void apply_clock()
    {
        bar().set_property(bar().item_by_id(kClockIcon), kPictureProperty, static_cast<float>(night_ ? kMoonPicture : kSunPicture));
        for (const i32 item : kPanelDrawings) panel().set_property(panel().item_by_id(item), kFrameProperty, night_ ? 1.0f : 0.0f);
    }

    int picture_wanted() const { return bar_->picture[static_cast<std::size_t>(cursor_)]; }
    void advance_picture()
    {
        if (picture_wanted() != picture_) {
            old_picture_ = picture_;
            picture_ = picture_wanted();
            panel().play(kPictureSlot, anim(kPictureAnim), false);
        }
        if (old_picture_ != picture_ && !panel().advance(kPictureSlot)) old_picture_ = picture_;
        panel().set_property(panel().item_by_id(kOldPicture), kPictureProperty, static_cast<float>(old_picture_));
        panel().set_property(panel().item_by_id(kNewPicture), kPictureProperty, static_cast<float>(picture_));
    }

    std::vector<u16> titles(const TextBank& bank) const
    {
        const auto [first, second] = shown_.titles();
        return format_text(bank.string(kTitles), {TextArg::str(bank.string(kFirstTitle + static_cast<u32>(first))),
                                                  TextArg::str(bank.string(kSecondTitle + static_cast<u32>(second)))});
    }

    // Everything on the panel comes when the menu stands
    void fill_panel(const TextBank& bank, bool no_car)
    {
        ScreenView& v = panel();
        const bool standing = state_ != State::Menu || !opening_;
        v.set_visible(v.item_by_id(kStageMark), standing && shown_.stage_marked(tuned_car_tier(shown_.unlocked_courses()) + 1));
        const auto put = [&](i32 item, std::vector<u16> t) { v.set_text(v.item_by_id(item), standing ? std::move(t) : std::vector<u16>{}); };
        put(kTitlesText, titles(bank));
        put(kFansText, no_car ? std::vector<u16>{} : format_text(bank.string(kNumber), {TextArg::num(shown_.fans())}));
        const Progress::Unread waiting = Progress::unread(shown_);
        const std::array<int, 3> counts{waiting.news, waiting.letters, waiting.posts};
        for (std::size_t i = 0; i < counts.size(); ++i)
            put(static_cast<i32>(kWaiting[i][0]),
                counts[i] == 0 ? std::vector<u16>{} : format_text(bank.string(kWaiting[i][1]), {TextArg::num(counts[i])}));
    }

    // The player's car in the row of the dealers (0x2238B0)
    void draw_car(GameContext& ctx, FrontEnd& fe)
    {
        const TextBank* bank = fe.text ? fe.text->bank() : nullptr;
        if (!bank || !db_ || !save_ || (state_ == State::Menu && opening_)) return;
        const std::vector<u8> record = shown_.driven_record();
        const int id = SaveState::record_car(record).car;
        if (const CarSpec* c = db_->car(id)) draw_car_spec_row(spec_row(), *c, id, *bank, ctx.renderer, fe.text, record, {});
    }

    void take(const SaveState::Event& m)
    {
        message_kind_ = std::clamp(m.first.value_or(0), 0, 11);
        message_number_ = m.second.value_or(0);
        message_page_ = 0;
    }

    // What a message leaves open (0x246F80, 0x242B70): a course, an amount or a rival.
    std::vector<u16> message_text(const TextBank& bank) const
    {
        const u32 id = kMessageFirst[static_cast<std::size_t>(message_kind_)] + static_cast<u32>(message_page_);
        const auto course = [&](int n) {
            return TextArg::str(bank.string(kCourseName[static_cast<std::size_t>(std::clamp(n, 0, 20))]));
        };
        switch (message_kind_) {
        case 4:
            if (message_page_ != 1) break;
            return format_text(bank.string(id), {course(message_number_), course(message_number_), course(message_number_)});
        case 5:
            if (message_number_ >= 8 && message_number_ <= 10) return bank.string(kAbsolute[static_cast<std::size_t>(message_number_ - 8)]);
            return format_text(bank.string(id), {course(message_number_), course(message_number_)});
        case 7: return format_text(bank.string(id), {TextArg::num(shown_.stage_bonus(message_number_ + 1))});
        case 8: return format_text(bank.string(id), {course(message_number_ + 11), course(message_number_ + 11)});
        case 10: return format_text(bank.string(id), {TextArg::str(bank.string(kRivalName + static_cast<u32>(shown_.challenger())))});
        case 11: return format_text(bank.string(id), {TextArg::num(message_number_)});
        default: break;
        }
        return bank.string(id);
    }

    void handle_question(MenuCode code)
    {
        // frontend.md §10.7: the answers stand one above the other; up and down go round them, left and right do nothing.
        if (code == MenuCode::Up || code == MenuCode::Down) {
            play_menu_sound(kMenuSoundCursor);
            answer_ = answer_ == kYes ? kNo : kYes;
            return;
        }
        if (code == MenuCode::Back) {
            // 0x240100: back pops the page's state stack (+0xBC): "Save?" -> "End Conquest Mode?" -> the menu.
            play_menu_sound(kMenuSoundBack);
            if (state_ == State::SaveQuestion) answer_ = kYes;
            switch_to(state_ == State::SaveQuestion ? State::EndQuestion : State::Menu);
            return;
        }
        if (code != MenuCode::Confirm) return;
        play_menu_sound(kMenuSoundConfirm);
        if (state_ == State::EndQuestion) {
            if (answer_ == kYes && autosave_ && autosave_->keeps_up()) { // nothing left to ask
                fe_->request_page(kMainMenuPage, true);
            } else if (answer_ == kYes) {
                answer_ = kYes; // "Save?" starts on YES
                switch_to(State::SaveQuestion);
            } else {
                switch_to(State::Menu);
            }
            return;
        }
        // frontend.md §10.7: YES saves through page 1, NO goes back to the main menu.
        if (answer_ == kYes) {
            fe_->system_data_job = 2;
            fe_->request_page(kSystemDataPage, true);
        } else {
            fe_->request_page(kMainMenuPage, true);
        }
    }

    // The generic state switch (frontend.md §4.7): close the current state, then open the next.
    void switch_to(State s)
    {
        target_ = s;
        closing_ = true;
        if (state_ == State::Menu) frames_.deactivate(); // 0x221AA0 with 0
        if (state_ == State::EndQuestion || state_ == State::SaveQuestion) yes_no_.close();
    }

    void step_close()
    {
        bool busy = false;
        if (state_ == State::Message) busy = window().advance(kExitSlot); // 736 to its end
        if (state_ == State::EndQuestion || state_ == State::SaveQuestion) busy = yes_no_.close();
        if (busy) return;
        closing_ = false;
        const State from = state_;
        if (target_ == State::Message && message_done_) {
            message_done_ = false;
            window_shown_ = false;
            // The next waiting message, or back to the menu.
            if (const auto m = save_ ? save_->first_event(SaveState::kEventMessage) : std::nullopt) {
                take(*m);
                open_state(State::Message, from, false);
            } else {
                open_state(State::Menu, from, false);
            }
            return;
        }
        open_state(target_, from, false);
    }

    void open_state(State s, State from, bool first)
    {
        state_ = s;
        opening_ = true;
        switch (s) {
        case State::Menu:
            // frontend.md §10.4: the bar and the panel animate in, unless coming back from a message or a question.
            if (first || (from != State::Message && from != State::EndQuestion && from != State::Editor)) {
                picture_ = old_picture_ = picture_wanted();
                bar().play(kEnterSlot, anim(bar_->enter_anim), false);
            }
            if (first || (from != State::Message && from != State::Editor && (!night_ || from != State::EndQuestion))) {
                panel().play(kEnterSlot, anim(kPanelEnterAnim), false);
                panel().play(kExitSlot, anim(kPanelLoopAnim), true);
            }
            frames_.restart(cursor_, anim(FrameCursor::kPulseAnim));
            break;
        case State::Message:
            window_shown_ = true;
            window().play(kEnterSlot, anim(kWindowOpenAnim), false);
            window().play(kExitSlot, anim(kWindowExitAnim), false); // held at frame 0 until the state closes
            break;
        case State::News:
        case State::Editor: break; // they have no animations
        case State::Battles:
            sheet_back().play(kEnterSlot, anim(kSheetBackAnim), false);
            sheet_back().play(kExitSlot, anim(kSheetLightsAnim), false);
            sheet().play(kEnterSlot, anim(kSheetEnterAnim), false);
            pulse_arrows();
            break;
        case State::EndQuestion:
        case State::SaveQuestion: yes_no_.open(fe_->anims); break;
        }
    }

    void step_open()
    {
        bool busy = false;
        if (state_ == State::Menu) busy = bar().playing(kEnterSlot) || panel().playing(kEnterSlot);
        if (state_ == State::Message) busy = window().playing(kEnterSlot);
        if (state_ == State::Battles) busy = sheet_back().playing(kEnterSlot) || sheet().playing(kEnterSlot);
        if (state_ == State::EndQuestion || state_ == State::SaveQuestion) busy = yes_no_.busy();
        if (!busy) opening_ = false;
    }

    FrontEnd* fe_ = nullptr;
    SaveState* save_ = nullptr;
    const Autosave* autosave_ = nullptr;
    static constexpr std::size_t kScreens = 6;
    const bool night_;
    const BarLayout* bar_ = &kDayBar7;
    std::optional<CarDatabase> db_;
    SaveState shown_; // the save as it was on entering: the night's sheet stands while the next day has begun
    std::vector<ScreenView> screens_;
    FrameCursor frames_;
    Dialog yes_no_;
    MenuCodeReader reader_;
    State state_ = State::Menu, target_ = State::Menu;
    bool opening_ = false, closing_ = false;
    bool window_shown_ = false, message_done_ = false;
    int cursor_ = 0;
    u32 mask_ = 0x7F;
    int message_kind_ = 0, message_number_ = 0, message_page_ = 0;
    int picture_ = 2, old_picture_ = 2;
    std::vector<int> met_;
    NewsShow news_;
    SaveEditCode editor_code_;
    SaveEditor editor_;
    int top_ = 0, rows_from_ = 0;
    std::size_t rows_slot_ = kRowsUpSlot;
    bool leaving_ = false;
    int answer_ = kNo;
};

} // namespace

std::unique_ptr<FrontEndPage> make_conquest_hub_page() { return std::make_unique<ConquestHubPage>(false); }
std::unique_ptr<FrontEndPage> make_night_hub_page() { return std::make_unique<ConquestHubPage>(true); }

} // namespace txrd2r
