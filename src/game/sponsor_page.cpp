// TIE-UP SPONSOR (front-end page 43): the sponsors who want to see the player drive, the test of each, and the contracts
// (docs/specs/sponsors.md).
#include "audio/menu_sound.hpp"
#include "base/log.hpp"
#include "formats/car_db.hpp"
#include "formats/race_table.hpp"
#include "formats/text.hpp"
#include "game/car_record.hpp"
#include "game/car_view.hpp"
#include "game/career.hpp"
#include "game/front_end.hpp"
#include "game/parking.hpp"
#include "game/race_rules.hpp"
#include "game/race_session.hpp"
#include "game/sponsors.hpp"
#include "game/system_config.hpp"
#include "input/menu_code.hpp"
#include "menu/dialog.hpp"
#include "menu/frame_cursor.hpp"
#include "menu/help_bar.hpp"
#include "menu/hud_header.hpp"
#include "menu/screen_view.hpp"
#include "menu/slide.hpp"
#include "menu/text_draw.hpp"
#include "save/system_data.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace txrd2r {

namespace {

// §2 screens
enum ScreenIndex : std::size_t {
    kBackdrop, kPlate, kLogos, kSheetBackdrop, kMenu, kTerms, kLogo, kSigned, kNotSigned, kRule, kDeclined, kFull, kSpec, kScreenCount
};
constexpr std::array<u32, kScreenCount> kEntries{19453, 19454, 19455, 19456, 19457, 19458, 19459,
                                                 19460, 19461, 19462, 19463, 19464, 19585};

// §3: the page's states, by the game's numbers
enum class State {
    Sponsors = 0, NoSponsors = 1, NotClear = 2, AskCancel = 3, Cancelled = 4, Sheet = 5, Assist = 6, Rule = 7, Lost = 8,
    AskReplace = 9, Declined = 10, Contracts = 11, AskReplaceThis = 12, Replaced = 13, Won = 14
};
enum class Phase { Opening, Steady, Closing };
enum Result { kResultWon = 0, kResultLost = 1, kResultFull = 2 }; // of CareerNews::Invited

constexpr int kGoBattle = 0, kCourseData = 1, kMenuItems = 2;
constexpr int kFirstShortCourse = 11, kCourses = 21;
constexpr int kYes = 0, kNo = 1;
constexpr int kBendsKind = 1, kSectionsKind = 6; // race_rules.md §2

// §4: what a kind of race shows
struct KindLook {
    int name;       // picture 0 of the terms
    int wanted;     // picture 5, what has to be reached; −1 none
    u32 title;      // of the rule
    int rule_icon;
    u32 rule;
};
constexpr std::array<KindLook, 8> kKindLook{{{9, -1, 926, 4, 3895},
                                             {5, 3, 873, 0, 3896},
                                             {10, 4, 931, 5, 3901},
                                             {7, -1, 894, 2, 3899},
                                             {8, -1, 906, 3, 3900},
                                             {11, 4, 932, 6, 3897},
                                             {6, 3, 875, 1, 3898},
                                             {10, 4, 897, 5, 3901}}};

// Strings
constexpr u32 kSponsorName = 2257, kNumberOfSponsors = 3876, kFunds = 3877, kOutOf = 3878, kNoneAvailable = 3879, kListFull = 3880,
              kWillEnd = 3881, kHasEnded = 3882, kAdded = 3883, kNotMade = 3884, kWasNotMade = 3885, kMenuName = 3886, kMenuHelp = 3888,
              kFreeHelp = 3890, kSignedHelp = 3891, kEndHelp = 3892, kBattle = 3893, kNeedsClear = 3894, kAssistQuestion = 835,
              kBlank = 814, kNoWay = 881, kDownhill = 819, kUphill = 820, kYesText = 711, kNoText = 712, kTime = 951, kPoints = 1021;
constexpr std::array<u32, kCourses> kCourseName{735, 743, 734, 738, 744, 737, 746, 736, 740, 739, 745,
                                                754, 747, 748, 749, 750, 752, 753, 751, 741, 742};
constexpr u32 kFigures = 3, kLabel = 4; // text palettes

constexpr i32 kPictureProperty = 0;
constexpr u32 kPulse = FrameCursor::kPulseAnim, kArrowPulse = 584;
constexpr std::size_t kEnterSlot = 0, kExitSlot = 1, kLoopSlot = 2;
constexpr i32 kArrows = 21; // on the plate

class SponsorPage final : public FrontEndPage {
public:
    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        ctx_ = &ctx;
        fe_ = &fe;
        save_ = ctx.system_data ? &ctx.system_data->state() : nullptr;
        const bool from_page = fe.previous_page == kConquestHubPage || fe.previous_page == kNightHubPage || fe.previous_page == kParkingPage;
        if (from_page) fe.sponsors_from = fe.previous_page;
        std::string error;
        db_ = CarDatabase::load(ctx.vfs, &error);
        tables_ = RaceTables::load(ctx.vfs, &error);
        cars_ = PresetCars::load(ctx.vfs, &error);
        if (!db_ || !tables_ || !cars_ || !save_) {
            TXRD2R_LOG_ERROR("sponsors: %s", save_ ? error.c_str() : "no save");
            leave_for_hub();
            return;
        }
        std::vector<ScreenView> loaded;
        for (const u32 entry : kEntries) {
            auto v = ScreenView::load(ctx.vfs, entry, &error);
            if (!v) {
                TXRD2R_LOG_ERROR("sponsors' screen %u: %s", entry, error.c_str());
                leave_for_hub();
                return;
            }
            loaded.push_back(std::move(*v));
        }
        screens_ = std::move(loaded);
        hud_.load(ctx.vfs);
        message_.load(ctx.vfs, Dialog::Kind::Message);
        question_.load(ctx.vfs, Dialog::Kind::YesNo);
        menu_frames_.attach(&view(kMenu), 11);
        full_frames_.attach(&view(kFull), 36);
        names_ = {&view(kPlate), anim(282), anim(283)};
        logos_ = {&view(kLogos), anim(286), anim(287)};
        sponsors_ = SponsorBook(*save_).known();
        contracts_ = SponsorBook(*save_).contracts();
        open(first_state());
    }

    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.empty() || leaving_) return;
        const MenuCode code = reader_.next(ctx.pad);
        if (phase_ == Phase::Steady && !names_.moving() && !message_.busy() && !question_.busy()) handle(code);
        if (leaving_) return;
        advance();
        if (const TextBank* bank = fe.text ? fe.text->bank() : nullptr) {
            fill(*bank);
            if (message_.shown()) message_.frame(fe.text, 0, message(*bank));
            if (question_.shown()) question_.frame(fe.text, state_ == State::Assist ? (assist_ ? kYes : kNo) : answer_, message(*bank));
        }
        if (on_sheet()) {
            const SaveState::GarageCar car = SaveState::record_car(test_car_);
            car_view_.show(ctx, *db_, car.car, car.colour, car_tuning(test_car_));
            car_view_.turn();
        }
        fe.help_hints = HelpBar::kHintOk | HelpBar::kHintCancel;
    }

    void draw(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.empty()) return;
        Renderer2D& r = ctx.renderer;
        const TextBank* bank = fe.text ? fe.text->bank() : nullptr;
        const auto show = [&](ScreenIndex s) { screens_[s].draw(r, fe.text); };
        switch (state_) {
        case State::Sheet:
        case State::Assist:
        case State::Rule:
            show(kSheetBackdrop);
            car_view_.draw(ctx, 0, 0, 640, 448);
            show(kTerms);
            show(kMenu);
            if (const int id = SaveState::record_car(test_car_).car; bank && !arriving())
                if (const CarSpec* spec = db_->car(id)) draw_car_spec_row(view(kSpec), *spec, id, *bank, r, fe.text, test_car_);
            if (state_ == State::Rule) show(kRule);
            break;
        default:
            show(kBackdrop);
            if (list()) {
                show(kPlate);
                show(kLogos);
            }
            if (state_ == State::AskReplace) show(kFull);
            if (state_ == State::Won || state_ == State::Lost || state_ == State::Declined) {
                show(state_ == State::Won ? kSigned : state_ == State::Lost ? kNotSigned : kDeclined);
                show(kLogo); // its items' layer is nearer than the window's
            }
            break;
        }
        hud_.set(*save_, bank);
        hud_.draw(r, fe.text);
        if (message_.shown()) message_.draw(r, fe.text);
        if (question_.shown()) question_.draw(r, fe.text);
        if (fe.help_bar) fe.help_bar->draw(r, fe.text, static_cast<int>(help()), fe.help_hints);
    }

private:
    const Anim* anim(u32 n) const { return fe_ ? fe_->anim(n) : nullptr; }
    ScreenView& view(ScreenIndex s) { return screens_[s]; }

    // --- The two lists (§3.1) ---
    bool of_contracts() const { return state_ == State::Contracts || state_ == State::AskReplaceThis || state_ == State::Replaced; }
    bool list() const
    {
        return of_contracts() || state_ == State::Sponsors || state_ == State::NotClear || state_ == State::AskCancel || state_ == State::Cancelled;
    }
    bool on_sheet() const { return state_ == State::Sheet || state_ == State::Assist || state_ == State::Rule; }
    // The sheet has nothing written on it yet while it comes in.
    bool arriving() const { return state_ == State::Sheet && phase_ == Phase::Opening && !over_sheet_; }
    const std::vector<int>& all() const { return of_contracts() ? contracts_ : sponsors_; }
    int cursor() const { return of_contracts() ? contract_ : cursor_; }
    int at(int n) const // round the end
    {
        const std::vector<int>& of = all();
        const int count = static_cast<int>(of.size());
        return count == 0 ? 0 : of[static_cast<std::size_t>(((n % count) + count) % count)];
    }
    int sponsor() const { return cursor_ < static_cast<int>(sponsors_.size()) ? sponsors_[static_cast<std::size_t>(cursor_)] : 0; }
    int funds(int sponsor) const { return tables_->sponsors[static_cast<std::size_t>(sponsor)].funds; }
    int driver() const { return SponsorBook::kFirstDriver + tables_->sponsors[static_cast<std::size_t>(sponsor())].driver; }
    const DriverEntry& terms() const { return tables_->drivers[static_cast<std::size_t>(driver())]; }
    const KindLook& look() const { return kKindLook[static_cast<std::size_t>(std::clamp(terms().race_kind, 0, 7))]; }

    void look_for(int sponsor)
    {
        const auto it = std::ranges::find(sponsors_, sponsor);
        if (it != sponsors_.end()) cursor_ = static_cast<int>(it - sponsors_.begin());
    }

    // 0x2FDCA0
    State first_state()
    {
        if (ctx_->race) { // back from a test that was asked for here
            const auto told = std::ranges::find(ctx_->race->news, u8{CareerNews::Invited}, &CareerNews::type);
            const bool is_told = told != ctx_->race->news.end();
            const int result = is_told ? told->first.value_or(-1) : -1, whose = is_told ? told->second.value_or(0) : 0;
            ctx_->race.reset();
            fe_->sponsors_from = home();
            if (result >= 0 && !sponsors_.empty()) {
                look_for(whose);
                if (result == kResultWon) return State::Won;
                if (result == kResultLost) return State::Lost;
                if (result == kResultFull) return State::AskReplace;
            }
        } else if (fe_->previous_page == kCourseDataPage && !sponsors_.empty()) { // as it was left
            cursor_ = std::clamp(fe_->course_visit.number, 0, static_cast<int>(sponsors_.size()) - 1);
            item_ = kCourseData;
            if (!from_parking()) back_ = {State::Sponsors};
            take_car();
            return State::Sheet;
        } else if (from_parking()) { // the one who was talked to
            const int there = ParkingBoard::lot(*save_, ctx_->parking_lot)[static_cast<std::size_t>(ctx_->parking_place)];
            look_for(there - SponsorBook::kFirstDriver);
            if (!sponsors_.empty()) {
                take_car();
                return State::Sheet;
            }
        }
        return sponsors_.empty() ? State::NoSponsors : State::Sponsors;
    }
    void take_car()
    {
        test_car_ = cars_->record(*db_, SponsorBook::kFirstCar + tables_->sponsors[static_cast<std::size_t>(sponsor())].car);
    }

    // --- States (§3) ---
    bool from_parking() const { return fe_->sponsors_from == kParkingPage; }
    int home() const { return save_ && save_->night() ? kNightHubPage : kConquestHubPage; }
    void leave(int page)
    {
        leaving_ = true;
        fe_->request_page(page, true);
    }
    void leave_for_hub() { leave(home()); }
    void go(State s, bool push)
    {
        if (push) back_.push_back(state_);
        next_ = s;
        phase_ = Phase::Closing;
        exit_.clear();
        switch (state_) {
        case State::Sheet: menu_frames_.deactivate(); break;
        case State::Rule: exit_ = {kRule}; break;
        case State::Lost: exit_ = {kNotSigned, kLogo}; break;
        case State::Won: exit_ = {kSigned, kLogo}; break;
        case State::Declined: exit_ = {kDeclined, kLogo}; break;
        case State::AskReplace:
            full_frames_.deactivate();
            exit_ = {kFull};
            break;
        case State::Contracts:
            if (s != State::AskReplaceThis) exit_ = {kPlate, kLogos};
            break;
        default: break;
        }
    }
    void go_back()
    {
        if (back_.empty()) return;
        const State to = back_.back();
        back_.pop_back();
        go(to, false);
    }
    void to_list()
    {
        back_.clear();
        go(State::Sponsors, false);
    }
    void confirm() // 0x2F9920
    {
        play_menu_sound(kMenuSoundConfirm);
        switch (state_) {
        case State::Sponsors:
            answer_ = kNo;
            if (SponsorBook(*save_).contract(sponsor())) {
                go(State::AskCancel, true);
            } else if (save_->weather() != 0 && terms().course >= kFirstShortCourse && terms().course < kFirstShortCourse + 8) {
                go(State::NotClear, true);
            } else {
                take_car();
                go(State::Sheet, true);
            }
            return;
        case State::NoSponsors: leave_for_hub(); return;
        case State::NotClear:
        case State::Rule: go_back(); return;
        case State::AskCancel:
            if (answer_ == kYes) go(State::Cancelled, true);
            else go_back();
            return;
        case State::Sheet:
            if (item_ == kCourseData) show_course();
            else ask_assist();
            return;
        case State::Assist: start_race(); return;
        case State::AskReplace: go(answer_ == kYes ? State::Contracts : State::Declined, true); return;
        case State::Contracts:
            answer_ = kNo;
            go(State::AskReplaceThis, true);
            return;
        case State::AskReplaceThis:
            if (answer_ == kYes) go(State::Replaced, true);
            else go_back();
            return;
        case State::Replaced:
            replace();
            go(State::Won, true);
            return;
        case State::Cancelled:
        case State::Lost:
        case State::Declined:
        case State::Won: to_list(); return;
        }
    }
    void back() // 0x2F9760
    {
        play_menu_sound(kMenuSoundBack);
        switch (state_) {
        case State::Sponsors:
        case State::NoSponsors: leave_for_hub(); return;
        case State::AskCancel:
        case State::AskReplace:
        case State::AskReplaceThis:
            answer_ = kNo;
            if (state_ == State::AskReplace) full_frames_.set(answer_, anim(kPulse));
            return;
        case State::Sheet:
            if (from_parking()) leave(kParkingPage);
            else go_back();
            return;
        case State::NotClear:
        case State::Assist:
        case State::Rule:
        case State::Contracts: go_back(); return;
        case State::Replaced: return;
        case State::Cancelled:
        case State::Lost:
        case State::Declined:
        case State::Won: to_list(); return;
        }
    }
    void replace() // 0x2F9DF0
    {
        SponsorBook book(*save_);
        book.cancel(contracts_[static_cast<std::size_t>(contract_)], *tables_);
        book.sign(sponsor());
    }
    void ask_assist()
    {
        const CarSpec* spec = db_->car(SaveState::record_car(test_car_).car);
        always_assist_ = spec && spec->lowest_ratio > 0.0f;
        assist_ = always_assist_ || !fe_->config || fe_->config->game_switches.back() == 1;
        go(State::Assist, true);
    }
    void show_course()
    {
        const DriverEntry& t = terms();
        FrontEnd::CourseVisit visit{.course = t.course, .from = t.start_gate, .to = t.goal_gate, .number = cursor_};
        visit.corners = t.race_kind == kBendsKind || t.race_kind == kSectionsKind;
        if (t.race_kind == RaceSession::kGymkhanaKind) visit.posts = std::clamp(t.score - 1, 0, RaceTables::kTrials - 1);
        fe_->course_visit = visit;
        leave(kCourseDataPage);
    }
    void start_race() // 0x2FD740
    {
        const RaceSetting day{save_->weather(), 0, save_->night(), assist_};
        ctx_->race = std::make_shared<RaceSession>(sponsor_test(*tables_, *save_, driver(), test_car_, day));
        ctx_->race->back_page = from_parking() ? kParkingPage : kSponsorPage;
        TXRD2R_LOG_INFO("sponsor %d's test: course %d, kind %d", sponsor(), ctx_->race->run.course, ctx_->race->kind);
        leave(kCarRunPage);
    }

    void handle(MenuCode code) // 0x2FA0C0
    {
        if (code == MenuCode::Confirm) return confirm();
        if (code == MenuCode::Back) return back();
        if (code == MenuCode::R1) {
            if (state_ == State::Sheet) {
                play_menu_sound(kMenuSoundConfirm);
                go(State::Rule, true);
            }
            return;
        }
        const int across = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        const int down = code == MenuCode::Up ? -1 : code == MenuCode::Down ? 1 : 0;
        switch (state_) {
        case State::Sponsors:
        case State::Contracts: {
            if (across == 0) return;
            constexpr int kRound = 3; // fewer don't go round
            const int count = static_cast<int>(all().size()), next = cursor() + across;
            const bool past_end = next < 0 || next >= count;
            if (past_end && (count < 2 || (state_ == State::Sponsors && count < kRound))) {
                play_menu_sound(kMenuSoundRefused);
                return;
            }
            play_menu_sound(kMenuSoundCursor);
            const int to = (next + count) % count;
            (state_ == State::Sponsors ? cursor_ : contract_) = to;
            names_.go(to, across);
            logos_.go(to, across);
            view(kPlate).play(kLoopSlot, anim(kArrowPulse), true, view(kPlate).item_by_id(kArrows));
            return;
        }
        case State::Sheet:
            if (across == 0) return;
            item_ = (item_ + kMenuItems + across) % kMenuItems;
            play_menu_sound(kMenuSoundCursor);
            menu_frames_.set(item_, anim(kPulse));
            return;
        case State::AskCancel:
        case State::AskReplace:
        case State::AskReplaceThis:
            if (down == 0) return;
            answer_ = 1 - answer_;
            play_menu_sound(kMenuSoundCursor);
            if (state_ == State::AskReplace) full_frames_.set(answer_, anim(kPulse));
            return;
        case State::Assist:
            if (down == 0) return;
            play_menu_sound(always_assist_ ? kMenuSoundRefused : kMenuSoundCursor);
            if (!always_assist_) assist_ = !assist_;
            return;
        default: return;
        }
    }

    void open(State s) // 0x2FC6E0, 0x2FC200
    {
        const State from = state_;
        const bool first = !std::exchange(opened_, true);
        over_sheet_ = !first && (from == State::Assist || from == State::Rule);
        state_ = s;
        phase_ = Phase::Opening;
        opening_.clear();
        const auto enter = [&](ScreenIndex v, u32 in, u32 out) {
            view(v).play(kEnterSlot, anim(in), false);
            if (out != 0) view(v).play(kExitSlot, anim(out), false);
            opening_.push_back(v);
        };
        const auto enter_list = [&](bool kept) {
            names_.place(cursor());
            logos_.place(cursor());
            view(kPlate).play(kLoopSlot, anim(kArrowPulse), true, view(kPlate).item_by_id(kArrows));
            if (kept) return;
            enter(kBackdrop, 279, 0);
            enter(kPlate, 280, 281);
            enter(kLogos, 284, 285);
        };
        const auto enter_logo = [&](ScreenIndex with, u32 in, u32 out) {
            enter(with, in, out);
            enter(kLogo, 294, 295);
        };
        switch (s) {
        case State::Sponsors:
            enter_list(!first && (from == State::AskCancel || from == State::Cancelled || from == State::NotClear));
            break;
        case State::Contracts:
            if (from == State::AskReplace) contract_ = 0;
            enter_list(!first && from == State::AskReplaceThis);
            break;
        case State::Sheet:
            view(kSheetBackdrop).finish(anim(288));
            view(kSheetBackdrop).play(kLoopSlot, anim(289), true);
            menu_frames_.restart(item_, anim(kPulse));
            if (over_sheet_) break;
            enter(kMenu, 290, 0);
            enter(kTerms, 292, 0);
            break;
        case State::Rule: enter(kRule, 301, 302); break;
        case State::Won:
            enter_logo(kSigned, 296, 297);
            view(kSigned).play(kLoopSlot, anim(298), true);
            break;
        case State::Lost: enter_logo(kNotSigned, 299, 300); break;
        case State::Declined: enter_logo(kDeclined, 869, 870); break;
        case State::AskReplace:
            answer_ = kYes;
            enter(kFull, 303, 304);
            full_frames_.restart(answer_, anim(kPulse));
            break;
        case State::Assist:
            question_.open(fe_->anims);
            if (always_assist_) question_.dim_no();
            break;
        case State::AskCancel:
        case State::AskReplaceThis: question_.open(fe_->anims); break;
        case State::Cancelled: // 0x2FA360
            SponsorBook(*save_).cancel(sponsor(), *tables_);
            message_.open(fe_->anims);
            break;
        case State::NoSponsors:
        case State::NotClear:
        case State::Replaced: message_.open(fe_->anims); break;
        }
    }

    void advance()
    {
        names_.advance();
        logos_.advance();
        menu_frames_.advance();
        full_frames_.advance();
        if (on_sheet()) view(kSheetBackdrop).advance(kLoopSlot);
        if (phase_ == Phase::Steady && list()) view(kPlate).advance(kLoopSlot);
        if (phase_ == Phase::Steady && state_ == State::Won) view(kSigned).advance(kLoopSlot);
        const auto run = [&](const std::vector<ScreenIndex>& screens, std::size_t slot) {
            bool busy = false;
            for (const ScreenIndex v : screens) busy |= view(v).advance(slot);
            return busy;
        };
        if (phase_ == Phase::Opening) {
            const bool busy = run(opening_, kEnterSlot);
            if (!busy && !message_.busy() && !question_.busy()) phase_ = Phase::Steady;
        } else if (phase_ == Phase::Closing) {
            const bool busy = message_.shown() ? message_.close() : question_.shown() ? question_.close() : run(exit_, kExitSlot);
            if (!busy) open(next_);
        }
    }

    // --- What the screens show (§4) ---
    void put(ScreenIndex s, i32 id, std::vector<u16> glyphs, u32 palette = 0) { view(s).set_text(view(s).item_by_id(id), std::move(glyphs), palette); }
    void show(ScreenIndex s, i32 id, bool shown) { view(s).set_visible(view(s).item_by_id(id), shown); }
    void picture(ScreenIndex s, i32 id, int n) { view(s).set_property(view(s).item_by_id(id), kPictureProperty, static_cast<float>(n)); }

    static std::vector<u16> name(const TextBank& bank, int sponsor) { return bank.string(kSponsorName + static_cast<u32>(sponsor)); }
    static std::vector<u16> with_name(const TextBank& bank, int sponsor, u32 words)
    {
        std::vector<u16> text = name(bank, sponsor);
        const std::vector<u16>& rest = bank.string(words);
        text.insert(text.end(), rest.begin(), rest.end());
        return text;
    }
    static std::vector<u16> points_text(const TextBank& bank, int n)
    {
        return format_text(bank.string(kPoints), {TextArg::num(0), TextArg::num(n), TextArg::num(static_cast<int>(kLabel))});
    }

    void fill(const TextBank& bank)
    {
        if (list()) fill_list(bank);
        else if (on_sheet()) fill_sheet(bank);
        else if (phase_ != Phase::Opening) fill_message(bank);
        picture(kLogo, 0, sponsor());
        picture(kLogo, 1, sponsor());
        picture(kLogo, 2, sponsor());
        show(kLogo, 0, state_ == State::Won);
        show(kLogo, 1, state_ == State::Lost);
        show(kLogo, 2, state_ == State::Declined);
    }

    void fill_list(const TextBank& bank) // 0x2FB080, 0x2FAA00
    {
        const std::vector<int>& of = all();
        if (of.empty()) return;
        const int count = static_cast<int>(of.size()), now = at(cursor());
        const SponsorBook book(*save_);
        put(kPlate, 2, name(bank, at(names_.shown)));
        put(kPlate, 3, name(bank, now));
        put(kPlate, 4, format_text(bank.string(kOutOf), {TextArg::num(static_cast<int>(book.contracts().size())), TextArg::num(SponsorBook::kMostContracts)}), kFigures);
        put(kPlate, 5, bank.string(kNumberOfSponsors), 1);
        put(kPlate, 6, bank.string(kFunds), 1);
        put(kPlate, 7, cp_text(bank, static_cast<u32>(funds(now)), kFigures, 0));
        const bool signed_up = of_contracts() || book.contract(now);
        picture(kPlate, 26, signed_up ? 0 : 1);
        picture(kPlate, 9, signed_up ? 6 : 7);
        show(kPlate, kArrows, phase_ == Phase::Steady && (state_ == State::Sponsors || state_ == State::Contracts));

        const int shown = logos_.shown;
        const bool round = of_contracts() || count >= 3;
        const bool before = round || shown > 0, after = round || shown + 1 < count;
        show(kPlate, 1, before);
        show(kPlate, 0, after);
        show(kLogos, 0, before);
        show(kLogos, 2, after);
        show(kLogos, 3, round);
        for (int i = 0; i < 3; ++i) picture(kLogos, i, at(shown + i - 1));
        if (logos_.moving()) picture(kLogos, 3, at(logos_.moving_forward() ? shown + 2 : shown - 2));
    }

    void fill_sheet(const TextBank& bank) // 0x2FA3D0
    {
        if (arriving()) return;
        const DriverEntry& t = terms();
        put(kMenu, 8, bank.string(kMenuName + static_cast<u32>(item_)));
        if (t.race_kind == RaceSession::kGymkhanaKind) {
            put(kTerms, 7, bank.string(kCourseName[RaceSession::kGymkhanaLot]));
            put(kTerms, 8, bank.string(kNoWay), kFigures);
        } else {
            put(kTerms, 7, bank.string(kCourseName[static_cast<std::size_t>(std::clamp(t.course, 0, kCourses - 1))]));
            put(kTerms, 8, bank.string(t.goal_gate < t.start_gate ? kDownhill : kUphill), kFigures);
        }
        picture(kTerms, 0, look().name);
        show(kTerms, 5, look().wanted >= 0);
        if (look().wanted >= 0) picture(kTerms, 5, look().wanted);
        switch (t.race_kind) {
        case kBendsKind: put(kTerms, 4, points_text(bank, t.score)); break;
        case kSectionsKind: put(kTerms, 4, points_text(bank, bend_points_asked(t.limit))); break;
        case 2:
        case 5:
        case 7: {
            const int time = time_of_frames(t.limit);
            put(kTerms, 4, format_text(bank.string(kTime), {TextArg::num(time / 60000), TextArg::num(time / 1000 % 60), TextArg::num(time % 1000)}));
            break;
        }
        default: put(kTerms, 4, {}); break;
        }
        if (state_ != State::Rule) return;
        picture(kRule, 17, look().rule_icon);
        const bool still = phase_ == Phase::Steady;
        put(kRule, 18, still ? format_text(bank.string(kBattle), {TextArg::str(bank.string(look().title))}) : std::vector<u16>{}, kLabel);
        put(kRule, 19, still ? bank.string(look().rule) : std::vector<u16>{});
    }

    void fill_message(const TextBank& bank) // 0x2FB8E0
    {
        switch (state_) {
        case State::Won:
            put(kSigned, 23, with_name(bank, sponsor(), kAdded));
            put(kSigned, 22, bank.string(kFunds), 1);
            put(kSigned, 21, cp_text(bank, static_cast<u32>(funds(sponsor())), kFigures, kLabel));
            break;
        case State::Lost: put(kNotSigned, 20, with_name(bank, sponsor(), kNotMade)); break;
        case State::Declined: put(kDeclined, 17, with_name(bank, sponsor(), kWasNotMade)); break;
        case State::AskReplace:
            put(kFull, 33, bank.string(kListFull));
            put(kFull, 34, bank.string(kYesText));
            put(kFull, 35, bank.string(kNoText));
            break;
        default: break;
        }
    }

    std::vector<u16> message(const TextBank& bank) const
    {
        switch (state_) {
        case State::NoSponsors: return bank.string(kNoneAvailable);
        case State::NotClear: return bank.string(kNeedsClear);
        case State::Assist: return bank.string(kAssistQuestion);
        case State::AskCancel: return with_name(bank, sponsor(), kWillEnd);
        case State::Cancelled: return with_name(bank, sponsor(), kHasEnded);
        case State::AskReplaceThis: return with_name(bank, at(contract_), kWillEnd);
        case State::Replaced: return with_name(bank, at(contract_), kHasEnded);
        default: return {};
        }
    }
    u32 help() const
    {
        if (state_ == State::Sponsors) return SponsorBook(*save_).contract(sponsor()) ? kSignedHelp : kFreeHelp;
        if (of_contracts()) return kEndHelp;
        return state_ == State::Sheet ? kMenuHelp + static_cast<u32>(item_) : kBlank;
    }

    GameContext* ctx_ = nullptr;
    FrontEnd* fe_ = nullptr;
    SaveState* save_ = nullptr;
    std::optional<CarDatabase> db_;
    std::optional<RaceTables> tables_;
    std::optional<PresetCars> cars_;
    std::vector<ScreenView> screens_;
    HudHeader hud_;
    Dialog message_, question_;
    CarView car_view_{"sponsor"};
    FrameCursor menu_frames_, full_frames_;
    Slide names_, logos_;
    MenuCodeReader reader_;
    State state_ = State::Sponsors, next_ = State::Sponsors;
    Phase phase_ = Phase::Opening;
    std::vector<State> back_;
    std::vector<ScreenIndex> opening_, exit_;
    bool opened_ = false, leaving_ = false, over_sheet_ = false;
    std::vector<int> sponsors_, contracts_; // as they were when the page was opened
    int cursor_ = 0, contract_ = 0, item_ = kGoBattle;
    int answer_ = kNo;
    std::vector<u8> test_car_;
    bool assist_ = true, always_assist_ = false;
};

} // namespace

std::unique_ptr<FrontEndPage> make_sponsor_page() { return std::make_unique<SponsorPage>(); }

} // namespace txrd2r
