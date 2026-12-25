// Page 9: the parking areas of a course (docs/specs/parking.md §2 to §5): five lots, who waits in them, what they race for,
// and what a race against one of them left to tell.
//
// PLACEHOLDER, tracked in §6: the words of the rivals who race for a part.
#include "audio/menu_sound.hpp"
#include "base/log.hpp"
#include "formats/car_db.hpp"
#include "formats/car_model.hpp"
#include "formats/race_table.hpp"
#include "formats/text.hpp"
#include "game/car_record.hpp"
#include "game/car_view.hpp"
#include "game/career.hpp"
#include "game/course_map.hpp"
#include "game/front_end.hpp"
#include "game/lot_view.hpp"
#include "game/parking.hpp"
#include "game/parts.hpp"
#include "game/prize_view.hpp"
#include "game/race_calendar.hpp"
#include "game/race_session.hpp"
#include "game/system_config.hpp"
#include "game/tuned_spec.hpp"
#include "input/menu_code.hpp"
#include "menu/dialog.hpp"
#include "menu/frame_cursor.hpp"
#include "menu/help_bar.hpp"
#include "menu/hud_header.hpp"
#include "menu/screen_view.hpp"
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
    kBackdrop, kLots, kCourse, kIcon, kPanel, kLotBar, kSponsor, kCarSheet, kTeam, kTeamPicture, kMenu, kProfile, kPartStake,
    kCarStake, kShort, kFriend, kSpeech, kNews, kStickerNews, kSigned, kNotSigned, kLogo, kScreenCount
};
constexpr std::array<u32, kScreenCount> kEntries{19661, 19662, 19663, 19665, 19664, 19666, 19667, 19668, 19669, 19670, 19671,
                                                 19672, 19673, 19674, 19675, 19677, 19649, 19650, 19652, 19460, 19461, 19459};

// §3: the page's states, by the game's numbers. 2 is 1 come upon from the other side; 7 and 10 aren't reached.
enum class State {
    Lots = 0, Places = 1, Greeting = 3, CarSheet = 4, SponsorsFull = 5, Menu = 6, Short = 8, GarageFull = 9, Profile = 11,
    CarShown = 12, PartQuestion = 13, CarQuestion = 14, Assist = 15,
    PartWon = 18, StickerWon = 19, CarWon = 20, CarTold = 21, SponsorSigned = 22, SponsorLost = 24, Friend = 25
};
enum class Phase { Opening, Steady, Closing };
enum MenuItem { kBattle, kInformation, kCourseInformation, kMenuItems };
enum DriverClass { kRegular = 0, kSponsorDriver = 1, kPartRival = 2, kUnknown = 3 };
enum StakeKind { kPartStaked = 1, kCarStaked = 2, kOtherCarStaked = 3 };

constexpr int kPlaces = ParkingBoard::kPlaces, kNobody = -1, kMostSponsors = 16, kFirstSponsorDriver = 397;
constexpr int kMember = 1, kHead = 2;  // of a team, kinds of drivers
constexpr int kStrangeCar = 182;       // with a drive picture of its own
constexpr int kProfileLines = 4, kLineHeight = 22;

// Strings
constexpr u32 kDriverName = 1087, kNickname = 1728, kSponsorName = 2257, kTeamName = 2297, kFirstWords = 5766, kLaterWords = 6126,
              kUnknownWords = 1031, kLordName = 1032, kLevelName = 1033, kProfileText = 4689, kFunds = 3877, kNotBeaten = 3728, kLotsHelp = 3729,
              kMenuName = 3730, kMenuHelp = 3733, kGamble = 3736, kNoPart = 3737, kNoCar = 3738, kNoRoom = 3739, kSponsorsFull = 3740,
              kNoMoney = 3741, kFriendNow = 3742, kAssistQuestion = 835, kBlank = 814, kNoValue = 786, kNone = 881, kTwoStrings = 863,
              kDownhill = 819, kUphill = 820, kDownhillShort = 821, kUphillShort = 822, kYes = 711, kNo = 712, kWinWord = 3726, kLoseWord = 3727,
              kSheetTally = 3725, kProfileTally = 3685, kWinLoss = 3653, kDisplacement = 3680, kWeight = 3615, kMostPower = 3619,
              kMostTorque = 3620, kCourses = 3681, kStrengths = 3682, kProfileWinLoss = 3683, kCurrentTeam = 3684, kWeightValue = 757,
              kDisplacementValue = 758, kPowerValue = 760, kTorqueValue = 761, kStickerName = 2502, kStickerNumber = 3870,
              kCarAcquired = 3874, kPartAcquired = 3875, kContractAdded = 3883, kContractNotMade = 3884;
constexpr std::array<u32, 21> kCourseName{714, 722, 713, 717, 723, 716, 725, 715, 719, 718, 724, 733, 726, 727, 728, 729, 731, 732, 730, 720, 721};
constexpr u32 kBlue = 1, kRed = 3, kLabel = 4; // text palettes

constexpr i32 kPictureProperty = 0, kTopProperty = 3, kOpacityProperty = 15, kPaletteProperty = 23;
constexpr float kDimmed = 0.3f;
constexpr u32 kPulse = FrameCursor::kPulseAnim, kArrowPulse = 584, kGlow = 696;
constexpr std::size_t kEnterSlot = 0, kExitSlot = 1, kLoopSlot = 2, kFrameSlot = 3, kCourseGlowSlot = 5, kSlideSlot = 6;

class ParkingPage final : public FrontEndPage {
public:
    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        ctx_ = &ctx;
        fe_ = &fe;
        save_ = ctx.system_data ? &ctx.system_data->state() : nullptr;
        course_ = std::clamp(ctx.go_pass_course, 0, static_cast<int>(kCourseName.size()) - 1);
        std::string error;
        db_ = CarDatabase::load(ctx.vfs, &error);
        tables_ = RaceTables::load(ctx.vfs, &error);
        cars_ = PresetCars::load(ctx.vfs, &error);
        prices_ = PartPrices::load(ctx.vfs, &error);
        paints_ = PaintTable::load(ctx.vfs, &error);
        if (!db_ || !tables_ || !cars_ || !prices_ || !save_) {
            TXRD2R_LOG_ERROR("parking areas: %s", save_ ? error.c_str() : "no save");
            leave(kGoPassPage);
            return;
        }
        std::vector<ScreenView> loaded;
        for (const u32 entry : kEntries) {
            auto v = ScreenView::load(ctx.vfs, entry, &error);
            if (!v) {
                TXRD2R_LOG_ERROR("parking areas' screen %u: %s", entry, error.c_str());
                leave(kGoPassPage);
                return;
            }
            loaded.push_back(std::move(*v));
        }
        screens_ = std::move(loaded);
        hud_.load(ctx.vfs);
        message_.load(ctx.vfs, Dialog::Kind::Message);
        question_.load(ctx.vfs, Dialog::Kind::YesNo);
        lot_frames_.attach(&screens_[kLots], 88);
        lot_pictures_.attach(&screens_[kLots], 82, kCourseGlowSlot);
        bar_frames_.attach(&screens_[kLotBar], 9);
        menu_frames_.attach(&screens_[kMenu], 14, kFrameSlot);
        part_frames_.attach(&screens_[kPartStake], 52);
        car_frames_.attach(&screens_[kCarStake], 52);
        profile_top_ = view(kProfile).property(item(kProfile, 50), kTopProperty);

        if (ctx.race && ctx.race->driver >= 0) { // §5: back from a race
            lot_ = std::clamp(ctx.parking_lot, 0, ParkingBoard::kLots - 1);
            place_ = std::clamp(ctx.parking_place, 0, kPlaces - 1);
            news_ = std::move(ctx.race->news);
            ctx.race.reset();
        } else if (fe.previous_page == kCourseDataPage) { // back on the driver it was asked about
            lot_ = std::clamp(ctx.parking_lot, 0, ParkingBoard::kLots - 1);
            place_ = std::clamp(ctx.parking_place, 0, kPlaces - 1);
            if (driver() != kNobody) {
                back_ = {State::Lots, State::Places};
                offer(driver());
                item_ = kCourseInformation;
                open(State::Menu);
                return;
            }
        } else if (fe.previous_page == kSponsorPage) { // from a sponsor's sheet, back before them
            lot_ = std::clamp(ctx.parking_lot, 0, ParkingBoard::kLots - 1);
            place_ = std::clamp(ctx.parking_place, 0, kPlaces - 1);
            back_ = {State::Lots};
            open(State::Places);
            return;
        } else {
            u32 seed = static_cast<u32>(ctx.frame);
            ParkingBoard::fill(*save_, *tables_, course_, seed);
        }
        open(next_news().value_or(State::Lots));
    }

    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.empty() || leaving_) return;
        const MenuCode code = reader_.next(ctx.pad);
        if (phase_ == Phase::Steady && !sliding() && !message_.busy() && !question_.busy()) handle(code);
        if (leaving_) return;
        advance();
        if (const TextBank* bank = fe.text ? fe.text->bank() : nullptr) {
            fill(*bank);
            if (message_.shown()) message_.frame(fe.text, 0, message(*bank));
        }
        if (question_.shown()) question_.frame(fe.text, assist_ ? 0 : 1, static_cast<int>(kAssistQuestion));
        show_scene();
        const bool ok = state_ != State::Places || driver() != kNobody;
        fe.help_hints = (ok ? HelpBar::kHintOk : 0u) | (state_ >= State::PartWon ? 0u : HelpBar::kHintCancel);
    }

    void draw(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.empty()) return;
        Renderer2D& r = ctx.renderer;
        const auto show = [&](ScreenIndex s) { screens_[s].draw(r, fe.text); };
        const State s = state_ == State::Assist ? before_assist_ : state_;
        if (s == State::Lots) {
            for (const ScreenIndex v : {kBackdrop, kLots, kCourse}) show(v);
        } else if (s >= State::PartWon || s == State::CarShown || s == State::CarQuestion) {
            show(kNews);
            if (s == State::CarShown || s == State::CarQuestion || s == State::CarWon || s == State::CarTold) car_view_.draw(ctx, 0, 0, 640, 448);
            if (s == State::CarQuestion) show(kCarStake);
            if (s == State::StickerWon) {
                prize_view_.draw(ctx);
                show(kStickerNews);
            }
            if (s == State::Friend) show(kFriend);
            if (s == State::SponsorSigned || s == State::SponsorLost) {
                show(s == State::SponsorSigned ? kSigned : kNotSigned);
                show(kLogo);
            }
        } else {
            if (!lot_view_.draw(ctx)) show(kBackdrop);
            draw_place(s, show);
        }
        const TextBank* bank = fe.text ? fe.text->bank() : nullptr;
        hud_.set(*save_, bank, course_);
        hud_.draw(r, fe.text);
        if (message_.shown()) message_.draw(r, fe.text);
        if (question_.shown()) question_.draw(r, fe.text);
        if (fe.help_bar) fe.help_bar->draw(r, fe.text, help(), fe.help_hints);
    }

private:
    // By the items' layers, from the back (screen.md §2.2). (0x26BCA0)
    template <typename Show> void draw_place(State s, const Show& show)
    {
        constexpr i32 kFaceLayer = 10;
        const bool speech = s != State::Places && s != State::CarSheet;
        const int d = driver();
        if (team_shown(d)) show(kTeam);
        if (speech) screens_[kSpeech].draw_layers(ctx_->renderer, kFaceLayer, 15);
        if (team_shown(d)) show(kTeamPicture);
        show(kLotBar);
        show(kPanel);
        if (Career::driver_class(d) == kSponsorDriver) show(kSponsor);
        if (s == State::CarSheet) show(kCarSheet);
        if (s == State::Menu) show(kMenu);
        if (speech) screens_[kSpeech].draw_layers(ctx_->renderer, 0, kFaceLayer - 1, fe_->text);
        show(kIcon);
        if (s == State::Profile) show(kProfile);
        if (s == State::Short) show(kShort);
        if (s == State::PartQuestion) show(kPartStake);
    }

    const Anim* anim(u32 n) const { return fe_ ? fe_->anim(n) : nullptr; }
    ScreenView& view(ScreenIndex s) { return screens_[s]; }
    std::size_t item(ScreenIndex s, i32 id) { return view(s).item_by_id(id); }

    // --- Who is there ---
    int driver_at(int place) const { return ParkingBoard::lot(*save_, lot_)[static_cast<std::size_t>(place)]; }
    int driver() const { return driver_at(place_); }
    const DriverEntry& row(int driver) const { return tables_->drivers[static_cast<std::size_t>(driver)]; }
    ParkingBoard::Past past(int driver) const { return ParkingBoard::past(*save_, driver); }
    bool head_beaten(int driver) const { return past(tables_->leader(row(driver).team)).won > 0; }
    bool team_shown(int driver) const // while the team comes together
    {
        return driver != kNobody && Career::driver_class(driver) == kRegular && (row(driver).kind == kMember || row(driver).kind == kHead) && !head_beaten(driver);
    }
    std::vector<int> team_of(int driver) const
    {
        std::vector<int> all;
        for (int d = 0; d < RaceTables::kDrivers; ++d)
            if (row(d).team == row(driver).team) all.push_back(d);
        return all;
    }
    std::vector<u8> record_of(int driver) const
    {
        if (driver == kNobody) return {};
        return Career::driver_class(driver) == kUnknown ? ParkingBoard::unknown(*save_).record : cars_->record(*db_, driver);
    }
    static int car_id(const std::vector<u8>& record) { return record.size() > 9 ? record[8] | record[9] << 8 : -1; }
    Career::Stake stake(int driver) const
    {
        u32 seed = 0; // it draws nothing
        return Career(*save_, *db_, *prices_, *tables_, seed).stake(driver);
    }
    int first_place(int otherwise) const
    {
        const auto lot = ParkingBoard::lot(*save_, lot_);
        const auto it = std::ranges::find_if(lot, [](int d) { return d != kNobody; });
        return it == lot.end() ? otherwise : static_cast<int>(it - lot.begin());
    }

    void show_scene()
    {
        const State s = state_ == State::Assist ? before_assist_ : state_;
        if (s == State::CarShown || s == State::CarQuestion) {
            car_view_.show(*ctx_, *db_, stake_.value, 0);
        } else if (s == State::CarWon || s == State::CarTold) {
            car_view_.show(*ctx_, *db_, *told_.second, 0);
        } else {
            if (s == State::StickerWon) prize_view_.frame();
            else if (s != State::Lots && s < State::PartWon) show_lot();
            return;
        }
        car_view_.turn();
    }

    void show_lot() // 0x26DEC0
    {
        LotView::Records cars;
        for (int i = 0; i < kPlaces; ++i) cars[static_cast<std::size_t>(i)] = record_of(driver_at(i));
        lot_view_.show(*ctx_, *db_, LotSetting::of_course(course_, save_->night(), race_weather(save_->weather(), course_), lot_), cars);
        lot_view_.look_at(place_, looked_at_ != lot_);
        looked_at_ = lot_;
        lot_view_.frame();
    }

    void start_race()
    {
        ctx_->parking_lot = lot_;
        ctx_->parking_place = place_;
        RaceSetting day{save_->weather(), 0, save_->night(), assist_};
        day.course = course_;
        ctx_->race = std::make_shared<RaceSession>(rival_race(*tables_, *save_, driver(), day));
        TXRD2R_LOG_INFO("parking areas: course %d, driver %d, kind %d, %zu more", course_, driver(), ctx_->race->kind, ctx_->race->after.size());
        leave(kCarRunPage);
    }

    // --- What a race left to tell (§5) ---
    std::optional<State> next_news()
    {
        const auto take = [&](u8 type) {
            const auto it = std::ranges::find(news_, type, &CareerNews::type);
            if (it == news_.end()) return false;
            told_ = *it;
            news_.erase(it);
            return true;
        };
        if (take(CareerNews::Invited)) return told_.first == 0 ? State::SponsorSigned : State::SponsorLost;
        while (take(CareerNews::Prize)) {
            if (!told_.second) continue;
            if (told_.first == CareerNews::StickerWon) return State::StickerWon;
            if (told_.first == CareerNews::CarWon) return State::CarWon;
            if (told_.first == CareerNews::PartWon) return State::PartWon;
        }
        if (take(CareerNews::Impressed)) return State::Friend;
        return std::nullopt;
    }

    // --- States (§3) ---
    bool sliding() const { return state_ == State::Places && shown_place_ != place_; }
    void leave(int page)
    {
        leaving_ = true;
        fe_->request_page(page, true);
    }
    void go(State s, bool push) // 0x26F400
    {
        if (push) back_.push_back(state_);
        next_ = s;
        phase_ = Phase::Closing;
        exit_.clear();
        if (s == State::Places && state_ != State::Lots) exit_.push_back(kSpeech);
        switch (state_) {
        case State::Lots:
            lot_frames_.deactivate();
            lot_pictures_.deactivate();
            break;
        case State::Places: bar_frames_.deactivate(); break;
        case State::CarSheet: exit_.push_back(kCarSheet); break;
        case State::Menu:
            menu_frames_.deactivate();
            exit_.push_back(kMenu);
            break;
        case State::Profile: exit_.push_back(kProfile); break;
        case State::Short: exit_.push_back(kShort); break;
        case State::PartQuestion:
            part_frames_.deactivate();
            exit_.push_back(kPartStake);
            break;
        case State::CarQuestion:
            car_frames_.deactivate();
            exit_.push_back(kCarStake);
            break;
        default: break;
        }
    }
    void go_back()
    {
        const State to = back_.back();
        back_.pop_back();
        go(to, false);
    }
    void open_menu(int d)
    {
        offer(d);
        go(State::Menu, false);
    }
    void offer(int d)
    {
        // Of a team the head alone takes a challenge while unbeaten; only the regular drivers have a profile.
        const bool regular = Career::driver_class(d) == kRegular;
        const bool follows = regular && row(d).kind == kMember && !head_beaten(d) && past(d).won <= 0;
        open_items_ = {!follows, regular, true};
        item_ = follows ? kInformation : kBattle;
    }
    void show_course(int d)
    {
        play_menu_sound(kMenuSoundConfirm);
        ctx_->parking_lot = lot_;
        ctx_->parking_place = place_;
        FrontEnd::CourseVisit visit{.course = course_, .from = kCoursePlaces - 1, .to = 0}; // rivals for a part, and the unknown one
        if (const int of = Career::driver_class(d); of == kRegular || of == kSponsorDriver) {
            const DriverEntry& r = row(d);
            visit.from = r.start_gate;
            visit.to = r.goal_gate;
            visit.corners = r.race_kind == 1 || r.race_kind == 6;
            if (r.course == RaceSession::kGymkhanaLot) visit.posts = std::clamp(r.score - 1, 0, RaceTables::kTrials - 1);
        }
        fe_->course_visit = visit;
        leave(kCourseDataPage);
    }
    void ask_assist(bool push)
    {
        const CarSpec* spec = db_->car(car_id(save_->garage_record(save_->current_car())));
        always_assist_ = spec && spec->lowest_ratio > 0.0f;
        assist_ = always_assist_ || !fe_->config || fe_->config->game_switches.back() == 1;
        before_assist_ = state_;
        go(State::Assist, push);
    }
    void challenge() // 0x267FA8
    {
        stake_ = stake(driver());
        if (static_cast<int>(save_->money()) < stake_.loss) go(State::Short, true);
        else if (stake_.kind == kPartStaked) go(State::PartQuestion, true);
        else if (stake_.kind == kCarStaked || stake_.kind == kOtherCarStaked) go(save_->garage_full() ? State::GarageFull : State::CarShown, true);
        else ask_assist(true);
        answer_ = 0;
    }
    void confirm() // 0x267B30
    {
        if (state_ == State::Menu && item_ == kCourseInformation) {
            show_course(driver());
            return;
        }
        const int d = driver();
        if (state_ == State::Places) {
            if (d == kNobody) return;
            if (Career::driver_class(d) == kSponsorDriver && ParkingBoard::sponsors(*save_) < kMostSponsors) {
                play_menu_sound(kMenuSoundConfirm);
                ctx_->parking_lot = lot_;
                ctx_->parking_place = place_;
                leave(kSponsorPage);
                return;
            }
        }
        play_menu_sound(kMenuSoundConfirm);
        switch (state_) {
        case State::Lots:
            place_ = first_place(place_);
            go(State::Places, true);
            return;
        case State::Places: go(Career::driver_class(d) == kSponsorDriver ? State::SponsorsFull : State::Greeting, true); return;
        case State::Greeting: open_menu(d); return;
        case State::Menu:
            if (item_ == kBattle) challenge();
            else go(State::Profile, true);
            return;
        case State::CarShown: go(State::CarQuestion, false); return;
        case State::PartQuestion:
        case State::CarQuestion:
            if (answer_ != 0) go_back();
            else ask_assist(state_ == State::CarQuestion);
            return;
        case State::Assist: start_race(); return;
        case State::CarSheet:
        case State::SponsorsFull:
        case State::Short:
        case State::GarageFull:
        case State::Profile: go_back(); return;
        case State::CarWon: go(State::CarTold, false); return;
        case State::PartWon:
        case State::StickerWon:
        case State::CarTold:
        case State::SponsorSigned:
        case State::SponsorLost:
        case State::Friend: go(next_news().value_or(State::Lots), false); return;
        }
    }
    void handle(MenuCode code)
    {
        if (code == MenuCode::Confirm) {
            confirm();
            return;
        }
        if (code == MenuCode::Back) {
            if (state_ >= State::PartWon) {
                play_menu_sound(kMenuSoundRefused);
                return;
            }
            play_menu_sound(kMenuSoundBack);
            if (state_ == State::Lots) leave(kGoPassPage);
            else go_back();
            return;
        }
        if (code == MenuCode::R1) {
            if (state_ == State::Places && driver() != kNobody && Career::driver_class(driver()) == kRegular) go(State::CarSheet, true);
            else if (state_ == State::CarSheet) go_back();
            return;
        }
        if ((code == MenuCode::L2 || code == MenuCode::R2) && state_ == State::Places) { // 0x267610, 0x267750
            const int to = std::clamp(lot_ + (code == MenuCode::L2 ? -1 : 1), 0, ParkingBoard::kLots - 1);
            if (to == lot_) return;
            lot_ = to;
            place_ = first_place(kPlaces - 1);
            go(State::Places, false);
            return;
        }
        const int across = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        const int down = code == MenuCode::Up ? -1 : code == MenuCode::Down ? 1 : 0;
        switch (state_) {
        case State::Lots:
            if (across == 0) return;
            lot_ = (lot_ + across + ParkingBoard::kLots) % ParkingBoard::kLots;
            play_menu_sound(kMenuSoundCursor);
            lot_frames_.set(lot_, anim(kPulse));
            lot_pictures_.set(lot_, anim(kGlow));
            return;
        case State::Places: {
            const int to = std::clamp(place_ + across, 0, kPlaces - 1);
            if (to == place_) return; // no sound at an end
            play_menu_sound(kMenuSoundCursor);
            const int before = driver();
            place_ = to;
            view(kPanel).play(kSlideSlot, anim(across > 0 ? 699 : 700), false);
            if (driver() != kNobody && driver() != before) introduce();
            return;
        }
        case State::Menu: {
            if (across == 0) return;
            int to = item_;
            do to = (to + across + kMenuItems) % kMenuItems;
            while (!open_items_[static_cast<std::size_t>(to)]);
            if (to == item_) return;
            item_ = to;
            play_menu_sound(kMenuSoundCursor);
            menu_frames_.set(item_, anim(kPulse));
            return;
        }
        case State::Profile: {
            if (down == 0) return;
            const int to = std::clamp(line_ + down, 0, std::max(0, lines_ - kProfileLines));
            play_menu_sound(to == line_ ? kMenuSoundRefused : kMenuSoundCursor);
            if (to != line_) view(kProfile).play(kLoopSlot, anim(kArrowPulse), true, item(kProfile, 51));
            line_ = to;
            return;
        }
        case State::PartQuestion:
        case State::CarQuestion:
            if (down == 0) return;
            answer_ = 1 - answer_;
            play_menu_sound(kMenuSoundCursor);
            (state_ == State::PartQuestion ? part_frames_ : car_frames_).set(answer_, anim(kPulse));
            return;
        case State::Assist:
            if (down == 0) return;
            play_menu_sound(always_assist_ ? kMenuSoundRefused : kMenuSoundCursor);
            if (!always_assist_) assist_ = !assist_;
            return;
        default: return;
        }
    }

    // The windows beside the panel go and come in again for each driver. (0x26A3F8)
    void introduce()
    {
        const int d = driver();
        if (d == kNobody) return;
        const auto start = [&](ScreenIndex v, u32 enter, u32 leave) {
            view(v).play(kEnterSlot, anim(enter), false);
            view(v).play(kExitSlot, anim(leave), false);
        };
        if (team_shown(d)) {
            start(kTeamPicture, 707, 708);
            start(kTeam, 705, 706);
        }
        if (Career::driver_class(d) == kSponsorDriver) start(kSponsor, 701, 702);
    }

    void open(State s) // 0x270560
    {
        const State from = state_;
        const bool anew = !opened_ || from >= State::PartWon, from_course = !opened_ && s == State::Menu;
        opened_ = true;
        state_ = s;
        phase_ = Phase::Opening;
        opening_.clear();
        const auto enter = [&](ScreenIndex v, u32 n) {
            view(v).play(kEnterSlot, anim(n), false);
            opening_.push_back(v);
        };
        const auto enter_and_leave = [&](ScreenIndex v, u32 n) {
            enter(v, n);
            view(v).play(kExitSlot, anim(n + 1), false);
        };
        switch (s) {
        case State::Lots:
            looked_at_ = -1;
            back_.clear();
            if (anew) {
                enter(kBackdrop, 693);
                view(kBackdrop).play(kExitSlot, anim(694), true);
            }
            enter(kLots, 695);
            enter(kCourse, 697);
            lot_frames_.restart(lot_, anim(kPulse));
            lot_pictures_.restart(lot_, anim(kGlow));
            break;
        case State::Places:
            if (from == State::Lots) {
                enter(kPanel, 698);
                introduce();
                view(kTeamPicture).stop(kExitSlot); // 0x270C38
                view(kIcon).play(kEnterSlot, anim(707), false);
            } else if (from == State::Places) {
                introduce();
            }
            shown_place_ = place_;
            view(kPanel).finish(anim(700));
            bar_frames_.restart(lot_, anim(kPulse));
            break;
        case State::Greeting: enter_and_leave(kSpeech, 571); break;
        case State::CarSheet: enter_and_leave(kCarSheet, 703); break;
        case State::Menu:
            if (from_course) { // 0x2705BC: as it was left, but for the panel
                enter(kPanel, 698);
                introduce();
                view(kSpeech).finish(anim(571));
                view(kSpeech).play(kExitSlot, anim(572), false);
                shown_place_ = place_;
                view(kPanel).finish(anim(700));
                bar_frames_.restart(lot_, anim(kPulse));
            }
            enter_and_leave(kMenu, 709);
            menu_frames_.restart(item_, anim(kPulse));
            break;
        case State::Profile:
            enter_and_leave(kProfile, 711);
            view(kProfile).play(kLoopSlot, anim(kArrowPulse), true, item(kProfile, 51));
            line_ = 0;
            break;
        case State::Short: enter_and_leave(kShort, 719); break;
        case State::PartQuestion:
            enter_and_leave(kPartStake, 713);
            part_frames_.restart(answer_, anim(kPulse));
            break;
        case State::CarShown: enter(kNews, 573); break;
        case State::CarQuestion:
            enter_and_leave(kCarStake, 715);
            car_frames_.restart(answer_, anim(kPulse));
            break;
        case State::Assist: question_.open(fe_->anims); break;
        case State::SponsorsFull:
        case State::GarageFull:
        case State::CarTold: message_.open(fe_->anims); break;
        case State::PartWon:
            enter(kNews, 573);
            message_.open(fe_->anims);
            break;
        case State::StickerWon:
            enter(kNews, 573);
            enter(kStickerNews, 575);
            prize_view_.show(*ctx_, *told_.second);
            break;
        case State::CarWon: enter(kNews, 573); break;
        case State::SponsorSigned:
            enter(kNews, 573);
            enter(kSigned, 296);
            enter(kLogo, 294);
            view(kSigned).play(kExitSlot, anim(298), true);
            break;
        case State::SponsorLost:
            enter(kNews, 573);
            enter(kNotSigned, 299);
            enter(kLogo, 294);
            break;
        case State::Friend:
            enter(kNews, 573);
            enter(kFriend, 721);
            view(kFriend).play(kExitSlot, anim(722), true);
            break;
        }
    }

    void advance()
    {
        view(kBackdrop).advance(kExitSlot);
        for (FrameCursor* f : {&lot_frames_, &lot_pictures_, &bar_frames_, &menu_frames_, &part_frames_, &car_frames_}) f->advance();
        for (const ScreenIndex v : {kTeamPicture, kTeam, kSponsor})
            if (!view(v).advance(kExitSlot)) view(v).advance(kEnterSlot);
        view(kIcon).advance(kEnterSlot);
        if (shown_place_ != place_ && !view(kPanel).advance(kSlideSlot)) shown_place_ = place_;
        if (state_ == State::Places && !sliding() && driver() != kNobody) ParkingBoard::look(*save_, driver());
        if (phase_ == Phase::Steady && state_ == State::Profile) view(kProfile).advance(kLoopSlot);
        if (state_ == State::Friend) view(kFriend).advance(kExitSlot);
        if (state_ == State::SponsorSigned) view(kSigned).advance(kExitSlot);
        const auto run = [&](const std::vector<ScreenIndex>& all, std::size_t slot) {
            bool busy = false;
            for (const ScreenIndex v : all) busy |= view(v).advance(slot);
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
    void put(ScreenIndex s, i32 id, std::vector<u16> glyphs, u32 palette = 0) { view(s).set_text(item(s, id), std::move(glyphs), palette); }
    void show(ScreenIndex s, i32 id, bool shown) { view(s).set_visible(item(s, id), shown); }
    void picture(ScreenIndex s, i32 id, int n) { view(s).set_property(item(s, id), kPictureProperty, static_cast<float>(n)); }

    static std::vector<u16> car_name(const TextBank& bank, int id) { return bank.string(kCarNameFirstString + static_cast<u32>(id)); }
    std::vector<u16> part_text(const TextBank& bank, int id) const
    {
        return part_words(bank, paints_ ? &*paints_ : nullptr, id);
    }
    std::vector<u16> stake_text(const TextBank& bank, const Career::Stake& s) const
    {
        if (s.kind == kPartStaked) { // on two lines (0x26AC4C)
            std::vector<u16> words = part_name(bank, s.value);
            words.push_back(kTextNewLine);
            const std::vector<u16> value = part_value(bank, paints_ ? &*paints_ : nullptr, s.value);
            words.insert(words.end(), value.begin(), value.end());
            return words;
        }
        if (s.kind == kCarStaked || s.kind == kOtherCarStaked) return car_name(bank, s.value);
        return cp_text(bank, static_cast<u32>(std::max(s.loss, 0)), 0, 0);
    }

    void fill(const TextBank& bank)
    {
        const State s = state_ == State::Assist ? before_assist_ : state_;
        if (s == State::Lots) fill_lots(bank);
        else if (s < State::PartWon) fill_place(bank, s);
        else fill_news(bank);
        if (s == State::CarQuestion) fill_question(bank, kCarStake, car_name(bank, stake_.value));
    }

    void fill_lots(const TextBank& bank) // 0x26E6A0
    {
        constexpr int kLotName = 19, kUnbeaten = 1, kMarkItem = 5, kIconItem = 11, kLotItems = 12;
        constexpr int kPlainMark = 20, kStrongMark = 21, kHeadMark = 22;
        picture(kCourse, 0, course_ + kLotName);
        picture(kCourse, 1, course_);
        int left = 0;
        for (int l = 0; l < ParkingBoard::kLots; ++l) {
            const auto lot = ParkingBoard::lot(*save_, l);
            for (int p = 0; p < kPlaces; ++p) {
                const i32 mark = kMarkItem + kLotItems * l + p, icon = kIconItem + kLotItems * l + p;
                const int d = lot[static_cast<std::size_t>(p)];
                show(kLots, icon, d != kNobody);
                show(kLots, mark, false);
                if (d == kNobody) continue;
                const int of = Career::driver_class(d);
                int look = of == kSponsorDriver || of == kPartRival ? 7 : 0, badge = kPlainMark;
                bool beaten = false, marked = false;
                if (of == kRegular) {
                    beaten = marked = past(d).won > 0;
                    left += beaten ? 0 : kUnbeaten;
                    switch (row(d).kind) {
                    case 0: break;
                    case 1: look = head_beaten(d) ? 0 : 1; break;
                    case 2:
                        look = beaten ? 0 : 1;
                        if (!beaten) badge = kHeadMark, marked = true;
                        break;
                    case 3: look = 5, badge = kStrongMark; break;
                    case 4: look = 4; break;
                    case 5: look = 2; break;
                    case 8: look = 3; break;
                    case 9: look = 6, badge = kStrongMark; break;
                    default: look = 7, badge = kStrongMark; break;
                    }
                }
                picture(kLots, icon, look);
                view(kLots).set_property(item(kLots, icon), kPaletteProperty, beaten ? 1.0f : 0.0f);
                show(kLots, mark, marked);
                picture(kLots, mark, badge);
            }
        }
        put(kLots, 85, left > 0 ? format_text(bank.string(kNotBeaten), {TextArg::num(static_cast<int>(kRed)), TextArg::num(left), TextArg::num(0)}) : std::vector<u16>{});
    }

    void fill_place(const TextBank& bank, State s)
    {
        const int d = driver();
        const bool still = shown_place_ == place_;
        show(kPanel, 24, still && d != kNobody && s == State::Places && Career::driver_class(d) == kRegular);
        show(kIcon, 0, still && d != kNobody);
        fill_panel(bank, 0, driver_at(shown_place_));
        fill_panel(bank, 1, d);
        if (team_shown(d)) fill_team(bank, d);
        if (Career::driver_class(d) == kSponsorDriver) picture(kSponsor, 0, d - kFirstSponsorDriver);

        constexpr int kLotPicture = 4;
        picture(kLotBar, 5, course_ + kLotPicture);
        for (const i32 key : {6, 7, 8}) show(kLotBar, key, s == State::Places);
        if (d == kNobody) return;
        fill_speech(bank, d, s);
        if (s == State::CarSheet) fill_car_sheet(bank, d);
        if (s == State::Menu) {
            put(kMenu, 11, phase_ == Phase::Steady ? bank.string(kMenuName + static_cast<u32>(item_)) : std::vector<u16>{});
            for (i32 i = 0; i < kMenuItems; ++i)
                view(kMenu).set_property(item(kMenu, 2 + i), kOpacityProperty, open_items_[static_cast<std::size_t>(i)] ? 1.0f : kDimmed);
        }
        if (s == State::Profile) fill_profile(bank, d);
        if (s == State::Short) {
            put(kShort, 22, bank.string(stake_.kind == kPartStaked ? kNoPart : stake_.kind == kCarStaked || stake_.kind == kOtherCarStaked ? kNoCar : kNoMoney));
            put(kShort, 21, cp_text(bank, static_cast<u32>(std::max(stake_.loss, 0)), 0, kLabel));
        }
        if (s == State::PartQuestion) fill_question(bank, kPartStake, part_text(bank, stake_.value));
    }

    void fill_panel(const TextBank& bank, int slot, int d) // 0x269C70
    {
        const i32 at = 5 * slot;
        for (i32 id = at; id < at + 5; ++id) put(kPanel, id, {});
        show(kPanel, 22 + slot, d != kNobody);
        show(kPanel, 10 + slot, d != kNobody);
        if (d == kNobody) return;
        const int of = Career::driver_class(d);
        const DriverEntry& r = row(d);
        constexpr std::array<int, 8> kRacePictures{8, 4, 9, 6, 7, 10, 5, 11}; // by the kind of race
        const auto race_picture = [&](int kind) { return kind >= 0 && kind < static_cast<int>(kRacePictures.size()) ? kRacePictures[static_cast<std::size_t>(kind)] : kRacePictures[0]; };
        const auto signs = [&](bool sponsor, bool beaten, bool race) {
            show(kPanel, 12 + at, sponsor);
            show(kPanel, 13 + at, beaten);
            show(kPanel, 14 + at, race);
            show(kPanel, 15 + at, race);
        };
        const auto icon = [&](int n) {
            if (slot == 0) picture(kIcon, 0, n);
        };
        const u32 id = static_cast<u32>(d);
        switch (of) {
        case kRegular: {
            constexpr std::array<int, 16> kIcons{-1, -1, 13, 0, 8, 12, 9, 10, 11, 1, 5, 6, 7, 4, 3, 2}; // by the kind of driver
            const int n = r.kind < static_cast<int>(kIcons.size()) ? kIcons[static_cast<std::size_t>(r.kind)] : -1;
            if (n < 0 && slot == 0) show(kIcon, 0, false);
            icon(std::max(n, 0));
            signs(false, past(d).won > 0, true);
            picture(kPanel, 14 + at, race_picture(r.race_kind));
            put(kPanel, at + 2, bank.string(kDriverName + id));
            put(kPanel, at + 3, bank.string(kNickname + id));
            break;
        }
        case kSponsorDriver: {
            if (slot == 0) show(kIcon, 0, false);
            signs(true, false, false);
            const int sponsor = d - kFirstSponsorDriver;
            put(kPanel, at + 2, bank.string(kSponsorName + static_cast<u32>(sponsor)));
            put(kPanel, at, bank.string(kFunds), kLabel);
            if (sponsor >= 0 && sponsor < static_cast<int>(tables_->sponsors.size()))
                put(kPanel, at + 1, cp_text(bank, static_cast<u32>(tables_->sponsors[static_cast<std::size_t>(sponsor)].funds), 0, kLabel));
            return;
        }
        case kPartRival:
            if (slot == 0) show(kIcon, 0, false);
            signs(false, false, true);
            picture(kPanel, 14 + at, race_picture(4));
            put(kPanel, at + 2, bank.string(kDriverName + id));
            put(kPanel, at + 3, bank.string(kNickname + id));
            break;
        case kUnknown: {
            constexpr int kKinds = 21, kMostShown = 9999;
            const ParkingBoard::Unknown who = ParkingBoard::unknown(*save_);
            const bool lord = who.number % kKinds == kKinds - 1;
            signs(false, false, true);
            picture(kPanel, 14 + at, race_picture(who.race_kind));
            icon(lord ? 10 : 9);
            put(kPanel, at + 2, lord ? bank.string(kLordName) : format_text(bank.string(kLevelName), {TextArg::num(std::min(who.number - who.number / kKinds + 1, kMostShown))}));
            break;
        }
        default: return;
        }
        put(kPanel, at + 4, stake_text(bank, stake(d)));
    }

    void fill_team(const TextBank& bank, int d)
    {
        constexpr i32 kNames = 4;
        const std::vector<int> team = team_of(d);
        for (i32 i = 0; i < kNames; ++i) {
            const bool there = i < static_cast<i32>(team.size());
            const int member = there ? team[static_cast<std::size_t>(i)] : kNobody;
            put(kTeam, i, there ? bank.string(kDriverName + static_cast<u32>(member)) : std::vector<u16>{});
            show(kTeam, 7 + i, there && past(member).won > 0);
        }
        put(kTeam, 34, bank.string(kTeamName + static_cast<u32>(row(d).team)), kBlue);
        picture(kTeamPicture, 0, row(d).team);
    }

    void fill_speech(const TextBank& bank, int d, State s)
    {
        const bool greeting = s == State::Greeting && (phase_ == Phase::Steady || (phase_ == Phase::Closing && next_ != State::Places));
        const bool speaks = greeting || s == State::Menu || s == State::PartQuestion;
        const int of = Career::driver_class(d);
        const u32 id = static_cast<u32>(d);
        // PLACEHOLDER: those who race for a part have words put together from several strings (0x2699A0)
        std::vector<u16> words;
        if (speaks && of == kRegular) words = bank.string((past(d).won > 0 ? kLaterWords : kFirstWords) + id);
        if (speaks && of == kUnknown) words = bank.string(kUnknownWords);
        put(kSpeech, 0, std::move(words));
        constexpr int kUnknownFaces = 11;
        picture(kSpeech, 2, 1 + (of == kUnknown ? ParkingBoard::unknown(*save_).number % kUnknownFaces : row(d).portrait));
    }

    struct Figures { std::vector<u16> displacement, weight, power, torque; };
    // As the row under a car in the garage: a value the database has none of isn't told.
    Figures figures(const TextBank& bank, const CarSpec& car, const std::vector<u8>& record) const // 0x26CD7C
    {
        constexpr int kSecretState = 2;
        const bool secret = record.size() > 0xC4 && record[0xC4] == kSecretState;
        const TunedSpec now = tuned_spec(car, record);
        const auto whole = [](float v) { return TextArg::num(static_cast<int>(v)); };
        const TextArg black = TextArg::num(0);
        const auto told = [&](float stock, u32 format, const std::vector<TextArg>& args) {
            return stock >= 1.0f && !secret ? format_text(bank.string(format), args) : bank.string(kNoValue);
        };
        const int tenths = static_cast<int>(now.torque_tenths);
        return {told(car.displacement, kDisplacementValue, {whole(car.displacement), black}),
                told(car.weight, kWeightValue, {whole(now.weight), black}),
                told(car.power, kPowerValue, {whole(now.power), black, black, whole(now.power_rpm), black}),
                told(10.0f * car.torque, kTorqueValue, {TextArg::num(tenths / 10), TextArg::num(tenths % 10), black, black, whole(now.torque_rpm), black})};
    }
    static bool blown(const CarSpec& car, const std::vector<u8>& record) { return car.aspiration != 0 || (record.size() > 0x11 && record[0x11] != 0); }

    void fill_car_sheet(const TextBank& bank, int d) // state 4
    {
        const std::vector<u8> record = record_of(d);
        const int id = car_id(record);
        const CarSpec* car = db_->car(id);
        if (!car) return;
        constexpr std::array<int, 5> kDrive{2, 3, 4, 5, 0};
        picture(kCarSheet, 17, id == kStrangeCar ? 1 : kDrive[std::min<std::size_t>(car->drive, 4)]);
        picture(kCarSheet, 18, blown(*car, record) ? 7 : 6);
        put(kCarSheet, 0, bank.string(car->maker));
        put(kCarSheet, 1, car_name(bank, id));
        put(kCarSheet, 2, bank.string(kCarModelFirstString + static_cast<u32>(id)), kLabel);
        i32 label = 3;
        for (const u32 text : {kWinLoss, kDisplacement, kWeight, kMostPower, kMostTorque}) put(kCarSheet, label++, bank.string(text), kLabel);
        const ParkingBoard::Past p = past(d);
        put(kCarSheet, 8, format_text(bank.string(kSheetTally), {TextArg::num(static_cast<int>(kRed)), TextArg::str(bank.string(kWinWord)), TextArg::num(0), TextArg::num(p.won), TextArg::num(static_cast<int>(kBlue)),
                                                                 TextArg::num(static_cast<int>(kLabel)), TextArg::str(bank.string(kLoseWord)), TextArg::num(0), TextArg::num(p.lost)}));
        Figures f = figures(bank, *car, record);
        put(kCarSheet, 9, std::move(f.displacement));
        put(kCarSheet, 10, std::move(f.weight));
        put(kCarSheet, 11, std::move(f.power));
        put(kCarSheet, 12, std::move(f.torque));
        put(kCarSheet, 13, bank.string(race_direction(row(d)) == 1 ? kUphill : kDownhill));
    }

    void fill_profile(const TextBank& bank, int d) // state 11
    {
        const std::vector<u8> record = record_of(d);
        const int id = car_id(record);
        const CarSpec* car = db_->car(id);
        if (!car) return;
        constexpr std::array<int, 5> kDrive{5, 6, 7, 8, 3};
        constexpr int kMostShown = 999, kTalkedTo = 3;
        picture(kProfile, 23, id == kStrangeCar ? 4 : kDrive[std::min<std::size_t>(car->drive, 4)]);
        picture(kProfile, 22, blown(*car, record) ? 10 : 9);
        const ParkingBoard::Past p = past(d);
        show(kProfile, 44, p.known >= kTalkedTo);
        const bool steady = phase_ == Phase::Steady;
        show(kProfile, 51, steady);
        const std::vector<u16>& words = bank.string(kProfileText + static_cast<u32>(d));
        lines_ = 1 + static_cast<int>(std::ranges::count(words, u16{kTextNewLine}));
        show(kProfile, 1, line_ > 0);
        show(kProfile, 0, line_ < lines_ - kProfileLines);
        view(kProfile).set_property(item(kProfile, 50), kTopProperty, profile_top_ - static_cast<float>(kLineHeight * line_));
        if (!steady) {
            for (i32 text = 2; text <= 20; ++text) put(kProfile, text, {});
            put(kProfile, 50, {});
            return;
        }
        put(kProfile, 50, words);
        const auto way = bank.string(race_direction(row(d)) == 1 ? kUphillShort : kDownhillShort);
        put(kProfile, 2, bank.string(kCourses), kLabel);
        put(kProfile, 4, format_text(bank.string(kTwoStrings), {TextArg::str(bank.string(kCourseName[static_cast<std::size_t>(course_)])), TextArg::str(way)}));
        put(kProfile, 3, bank.string(kStrengths), kLabel);
        put(kProfile, 5, way);
        put(kProfile, 6, bank.string(kProfileWinLoss), kLabel);
        put(kProfile, 8, format_text(bank.string(kProfileTally), {TextArg::num(static_cast<int>(kRed)), TextArg::num(0), TextArg::num(std::min(p.won, kMostShown)), TextArg::num(5),
                                                                  TextArg::num(static_cast<int>(kLabel)), TextArg::num(0), TextArg::num(std::min(p.lost, kMostShown))}));
        put(kProfile, 7, bank.string(kCurrentTeam), kLabel);
        put(kProfile, 9, bank.string(row(d).team >= 0 ? kTeamName + static_cast<u32>(row(d).team) : kNone));
        put(kProfile, 18, bank.string(car->maker));
        put(kProfile, 19, bank.string(kCarModelFirstString + static_cast<u32>(id)), kLabel);
        put(kProfile, 20, car_name(bank, id));
        i32 label = 14;
        for (const u32 text : {kDisplacement, kWeight, kMostPower, kMostTorque}) put(kProfile, label++, bank.string(text), kLabel);
        Figures f = figures(bank, *car, record);
        put(kProfile, 10, std::move(f.displacement));
        put(kProfile, 11, std::move(f.weight));
        put(kProfile, 12, std::move(f.power));
        put(kProfile, 13, std::move(f.torque));
    }

    void fill_question(const TextBank& bank, ScreenIndex v, std::vector<u16> thing) // 0x26B700, 0x26B8B0
    {
        put(v, 2, std::move(thing));
        put(v, 3, cp_text(bank, static_cast<u32>(std::max(stake_.loss, 0)), 0, 0));
        put(v, 4, bank.string(kYes));
        put(v, 5, bank.string(kNo));
        put(v, 49, bank.string(kGamble));
    }

    void fill_news(const TextBank& bank)
    {
        if (state_ == State::StickerWon) {
            constexpr int kNumberPalette = 5;
            const int sticker = *told_.second;
            put(kStickerNews, 0, format_text(bank.string(kStickerNumber), {TextArg::num(kNumberPalette), TextArg::num(static_cast<int>(kLabel)), TextArg::num(sticker + 1)}));
            put(kStickerNews, 1, bank.string(kStickerName + static_cast<u32>(sticker)));
        }
        if (state_ == State::Friend) {
            const u32 id = static_cast<u32>(told_.first.value_or(0));
            put(kFriend, 18, format_text(bank.string(kFriendNow), {TextArg::num(static_cast<int>(kLabel)), TextArg::str(bank.string(kNickname + id)), TextArg::num(0), TextArg::str(bank.string(kDriverName + id))}));
        }
        if (state_ == State::SponsorSigned || state_ == State::SponsorLost) { // as on the sponsors' own page
            const bool added = state_ == State::SponsorSigned;
            const int sponsor = std::clamp(told_.second.value_or(0), 0, static_cast<int>(tables_->sponsors.size()) - 1);
            std::vector<u16> words = bank.string(kSponsorName + static_cast<u32>(sponsor));
            const std::vector<u16>& rest = bank.string(added ? kContractAdded : kContractNotMade);
            words.insert(words.end(), rest.begin(), rest.end());
            for (i32 i = 0; i < 3; ++i) show(kLogo, i, i == (added ? 0 : 1));
            picture(kLogo, added ? 0 : 1, sponsor);
            put(added ? kSigned : kNotSigned, added ? 23 : 20, std::move(words));
            if (added) {
                put(kSigned, 22, bank.string(kFunds), kBlue);
                put(kSigned, 21, cp_text(bank, static_cast<u32>(tables_->sponsors[static_cast<std::size_t>(sponsor)].funds), kRed, kLabel));
            }
        }
    }

    std::vector<u16> message(const TextBank& bank) const
    {
        switch (state_) {
        case State::SponsorsFull: return bank.string(kSponsorsFull);
        case State::GarageFull: return bank.string(kNoRoom);
        case State::PartWon: {
            std::vector<u16> text = part_text(bank, told_.second.value_or(0));
            const std::vector<u16>& rest = bank.string(kPartAcquired);
            text.insert(text.end(), rest.begin(), rest.end());
            return text;
        }
        case State::CarTold: {
            const int id = told_.second.value_or(0);
            const CarSpec* c = db_->car(id);
            return format_text(bank.string(kCarAcquired), {TextArg::str(c ? bank.string(c->maker) : std::vector<u16>{}), TextArg::str(car_name(bank, id)),
                                                           TextArg::str(bank.string(kCarModelFirstString + static_cast<u32>(id)))});
        }
        default: return {};
        }
    }
    int help() const
    {
        const State s = state_ == State::Assist ? before_assist_ : state_;
        if (s == State::Lots) return static_cast<int>(kLotsHelp);
        if (s == State::Menu) return static_cast<int>(kMenuHelp) + item_;
        return s >= State::PartWon ? static_cast<int>(kBlank) : -1;
    }

    GameContext* ctx_ = nullptr;
    FrontEnd* fe_ = nullptr;
    SaveState* save_ = nullptr;
    std::optional<CarDatabase> db_;
    std::optional<RaceTables> tables_;
    std::optional<PresetCars> cars_;
    std::optional<PartPrices> prices_;
    std::optional<PaintTable> paints_;
    std::vector<ScreenView> screens_;
    HudHeader hud_;
    Dialog message_, question_;
    CarView car_view_{"parking"};
    FrameCursor lot_frames_, lot_pictures_, bar_frames_, menu_frames_, part_frames_, car_frames_;
    MenuCodeReader reader_;
    State state_ = State::Lots, next_ = State::Lots, before_assist_ = State::Menu;
    Phase phase_ = Phase::Opening;
    std::vector<State> back_;
    std::vector<ScreenIndex> opening_, exit_;
    std::vector<CareerNews> news_;
    CareerNews told_;
    bool opened_ = false, leaving_ = false;
    int course_ = 0, lot_ = 0, place_ = 0;
    LotView lot_view_;
    PrizeView prize_view_;
    int looked_at_ = -1;                 // the lot it shows; none yet, or once the overview was opened
    int shown_place_ = 0;                // what the panel shows until it has slid
    int item_ = 0;                       // the menu's cursor
    std::array<bool, kMenuItems> open_items_{};
    int line_ = 0, lines_ = 0;           // of the profile
    float profile_top_ = 0;
    Career::Stake stake_;
    int answer_ = 0;                     // of the stakes' questions, 0 yes
    bool assist_ = true, always_assist_ = false;
};

} // namespace

std::unique_ptr<FrontEndPage> make_parking_page() { return std::make_unique<ParkingPage>(); }

} // namespace txrd2r
