// Page 11: GO PASS, the course selection (docs/specs/frontend.md §23): the course, what to do there (category race,
// parking area, practice, tyres), the kind of race or practice, and changing tyres.
#include "audio/menu_sound.hpp"
#include "base/log.hpp"
#include "formats/car_model.hpp"
#include "formats/race_table.hpp"
#include "formats/text.hpp"
#include "game/course_picture.hpp"
#include "game/front_end.hpp"
#include "game/parts.hpp"
#include "game/parts_list.hpp"
#include "game/race_calendar.hpp"
#include "game/rival_challenge.hpp"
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
#include <vector>

namespace txrd2r {

namespace {

// §23.1 screens
enum ScreenIndex : std::size_t { kBackdrop, kCourses, kMap, kBar, kRaces, kPractice, kAxles, kTyres, kFitted, kScreenCount };
constexpr std::array<u32, kScreenCount> kEntries{19646, 19645, 19647, 19648, 19343, 19687, 19719, 19720, 19721};

// §23.2: the page's states, by the game's numbers.
enum class State { Course = 0, Bar = 1, Race = 2, Practice = 3, Challenge = 4, Question = 5, Axle = 6, Tyre = 7, Switched = 8 };
enum class Phase { Opening, Steady, Closing };
enum BarItem { kCategoryRace, kEnterParking, kPracticeItem, kTireExchange, kBarItems };
constexpr int kGymkhana = 1, kRaceKinds = 4, kPracticeKinds = 2, kAxleKinds = 3;
constexpr u32 kLongMask = 0x7FF;
constexpr int kCourseMovies = 3; // the movies shown on a first visit, by course

// Strings
constexpr u32 kCourseHelp = 3713, kBarName = 3714, kBarHelp = 3718, kRaceName = 3797, kRaceHelp = 3802, kAttackFormat = 863,
              kTimeAttack = 931, kAttackCa = 873, kAttack = 865, kAxleName = 795, kSpace = 814, kSwitchedName = 3722, kSwitched = 3723,
              kTyreKind = 2493, kTireWord = 2497;
constexpr u32 kLabelPalette = 4;
constexpr int kBlankHelp = -1;

constexpr i32 kPictureProperty = 0, kOpacityProperty = 15;
constexpr float kDimmed = 0.3f;
constexpr u32 kPulse = FrameCursor::kPulseAnim, kSlideRight = 558, kSlideLeft = 559;
constexpr std::size_t kEnterSlot = 0, kExitSlot = 1, kLoopSlot = 2, kToTyresSlot = 3, kFromTyresSlot = 4,
                      kSlideLeftSlot = 11, kSlideRightSlot = 12;

// 0x1EE270 / 0x213900: the next index whose bit is set, going round; step 0 keeps an allowed index.
int next_allowed(u32 mask, int index, int step, int count)
{
    mask &= (1u << count) - 1;
    if (mask == 0) return index;
    if (step == 0) {
        if (mask >> index & 1) return index;
        step = 1;
    }
    do index = (index + step + count) % count;
    while (!(mask >> index & 1));
    return index;
}

std::vector<u16> operator+(std::vector<u16> a, const std::vector<u16>& b)
{
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

class GoPassPage final : public FrontEndPage {
public:
    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        ctx_ = &ctx;
        fe_ = &fe;
        save_ = ctx.system_data ? &ctx.system_data->state() : nullptr;
        std::string error;
        std::vector<ScreenView> loaded;
        for (const u32 e : kEntries) {
            auto v = ScreenView::load(ctx.vfs, e, &error);
            if (!v) {
                TXRD2R_LOG_ERROR("course selection screen %u: %s", e, error.c_str());
                return;
            }
            loaded.push_back(std::move(*v));
        }
        if (!list_.load(ctx.vfs, fe.anims)) return;
        paints_ = PaintTable::load(ctx.vfs, &error);
        tables_ = RaceTables::load(ctx.vfs, &error);
        hud_.load(ctx.vfs);
        message_.load(ctx.vfs, Dialog::Kind::Message);
        screens_ = std::move(loaded);

        night_ = save_ && save_->night();
        open_courses_ = save_ ? save_->unlocked_courses() : SaveState::kFirstCourses;
        if (night_ || (save_ && save_->weather() != 0)) open_courses_ &= kLongMask;
        course_ = next_allowed(open_courses_, std::clamp(ctx.go_pass_course, 0, CoursePicture::kCourses - 1), 0, CoursePicture::kCourses);
        shown_course_ = course_;

        // §23.2: where the page starts, with the states before it filled in for Back
        State first = State::Course;
        switch (fe.previous_page) {
        case -1:
            first = State::Bar;
            back_ = {State::Course};
            break;
        case kParkingPage:
            first = State::Bar;
            item_ = kEnterParking;
            back_ = {State::Course};
            break;
        case kPracticePage:
            first = State::Practice;
            item_ = kPracticeItem;
            practice_ = std::clamp(ctx.go_pass_practice, 0, kPracticeKinds - 1);
            back_ = {State::Course, State::Bar};
            break;
        case kRaceEntryPage:
            first = State::Race;
            race_ = std::clamp(ctx.go_pass_race, 0, kRaceKinds - 1);
            back_ = {State::Course, State::Bar};
            break;
        default: break;
        }
        open(first);
    }

    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.empty()) return;
        const MenuCode code = reader_.next(ctx.pad);
        if (phase_ == Phase::Steady && !sliding_ && !message_.busy() && !leaving_) handle(code);
        advance();
        if (save_) challenge_.tick(fe.text, *save_);
        picture_.tick(ctx, course_, night_);
        if (const TextBank* bank = fe.text ? fe.text->bank() : nullptr) {
            fill(*bank);
            if (state_ == State::Switched) message_.frame(fe.text, 0, switched_text(*bank));
        }
        fe.help_hints = HelpBar::kHintOk | HelpBar::kHintCancel;
    }

    void draw(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.empty()) return;
        Renderer2D& r = ctx.renderer;
        if (state_ == State::Challenge || state_ == State::Question) {
            challenge_.draw(r, fe.text);
            if (save_) hud_.set(*save_, fe.text ? fe.text->bank() : nullptr, course_);
            hud_.draw(r, fe.text);
            if (fe.help_bar) fe.help_bar->draw(r, fe.text, -1, fe.help_hints);
            return;
        }
        const auto show = [&](ScreenIndex s) { screens_[s].draw(r, fe.text); };
        const bool tyres = state_ == State::Tyre || state_ == State::Switched;
        show(tyres ? kTyres : kBackdrop);
        picture_.draw(r);
        switch (state_) {
        case State::Course: show(kMap); break;
        case State::Bar: show(kBar); break;
        case State::Race: show(kRaces); break;
        case State::Practice:
            show(kBar);
            show(kPractice);
            break;
        case State::Axle: show(kAxles); break;
        case State::Tyre:
        case State::Switched:
            show(kFitted);
            list_.draw(r, fe.text);
            break;
        case State::Challenge:
        case State::Question: break;
        }
        if (!tyres) show(kCourses);
        if (save_) hud_.set(*save_, fe.text ? fe.text->bank() : nullptr, course_);
        hud_.draw(r, fe.text);
        if (message_.shown()) message_.draw(r, fe.text);
        if (fe.help_bar) fe.help_bar->draw(r, fe.text, help(), fe.help_hints);
    }

private:
    const Anim* anim(u32 n) const { return fe_ ? fe_->anim(n) : nullptr; }

    // --- Choices (§23.3) ---
    u32 bar_mask() const
    {
        u32 m = 1u << kEnterParking | 1u << kPracticeItem;
        if (course_ < CoursePicture::kLongCourses && !night_) m |= 1u << kCategoryRace;
        if (!car().empty() && SaveState::record_car(car()).state == 0) m |= 1u << kTireExchange;
        return m;
    }
    u32 race_mask() const
    {
        u32 m = 1u << kGymkhana;
        if (!save_ || !tables_) return m;
        const RaceCalendar calendar(*save_, *tables_);
        constexpr std::array<int, 3> kKindOf{0, 2, 3}; // the ranks' places among the kinds
        for (int rank = 0; rank < 3; ++rank)
            if (!calendar.held_on(course_, rank).empty()) m |= 1u << kKindOf[static_cast<std::size_t>(rank)];
        return m;
    }

    std::vector<u8> car() const { return save_ ? save_->driven_record() : std::vector<u8>{}; }
    // The tyres the player owns for the axle; one for both must be there twice, one on the car counting too.
    std::vector<int> tyres() const
    {
        std::vector<int> out;
        const std::vector<u8> rec = car();
        if (rec.empty()) return out;
        const std::vector<int> cats = slot_categories(kTireSection, axle_);
        for (int id = 0; id < kPartCount; ++id) {
            const PartCode p = decode_part(id);
            if (p.d <= 0 || std::find(cats.begin(), cats.end(), p.category) == cats.end() || !save_->part_owned(id)) continue;
            const bool worn = slot_part(rec, kTireSection, 1) == id || slot_part(rec, kTireSection, 2) == id;
            if (axle_ == 0 && save_->part_count(id) + (worn ? 1 : 0) < 2) continue;
            out.push_back(id);
        }
        return out;
    }
    void change_tyres()
    {
        const std::vector<u8> before = car();
        std::vector<u8> after = before;
        fit_part(after, kTireSection, axle_, tyre_, fit_part_bytes(kTireSection, axle_, tyre_));
        for (std::size_t o = 0; o < after.size(); ++o)
            if (after[o] != before[o]) save_->set_garage_record_byte(save_->current_car(), static_cast<u32>(o), after[o]);
        swap_inventory(*save_, before, after);
    }

    // --- States (§23.2) ---
    void go(State s, bool push)
    {
        if (push) back_.push_back(state_);
        next_ = s;
        phase_ = Phase::Closing;
        // 0x276E40: what plays on the way out
        exit_.clear();
        const auto exit = [&](ScreenIndex v, std::size_t slot) { exit_.push_back({v, slot}); };
        switch (state_) {
        case State::Course:
            if (s == State::Bar) exit(kMap, kExitSlot);
            break;
        case State::Bar:
            frames_.deactivate();
            exit(kBar, kExitSlot);
            if (s == State::Axle) exit(kBar, kToTyresSlot);
            break;
        case State::Race:
            frames_.deactivate();
            exit(kRaces, kExitSlot);
            break;
        case State::Practice:
            frames_.deactivate();
            if (s == State::Bar) exit(kPractice, kExitSlot);
            break;
        case State::Axle:
            frames_.deactivate();
            if (s == State::Bar) exit(kAxles, kExitSlot);
            break;
        case State::Tyre:
        case State::Challenge:
        case State::Question: break;
        case State::Switched: message_.close(); break;
        }
    }
    void leave(int page)
    {
        ctx_->go_pass_course = course_;
        ctx_->go_pass_race = race_;
        ctx_->go_pass_practice = practice_;
        leaving_ = true;
        fe_->request_page(page, true);
    }
    void confirm()
    {
        const auto to = [&](State s) {
            play_menu_sound(kMenuSoundConfirm);
            go(s, true);
        };
        switch (state_) {
        case State::Course:
            // the first visit to a long course shows its movie and comes back to the bar
            if (save_ && course_ < CoursePicture::kLongCourses && !save_->course_shown(course_)) {
                play_menu_sound(kMenuSoundConfirm);
                save_->set_course_shown(course_);
                fe_->movie_after_page = kCourseMovies + course_;
                fe_->return_page = kGoPassPage;
                leave(kMoviePage);
                return;
            }
            to(State::Bar);
            return;
        case State::Bar:
            if (item_ == kCategoryRace) {
                const bool met = save_ && challenge_.open(ctx_->vfs, fe_->anims, *save_, SaveState::kMetAtGoPass);
                to(met ? State::Challenge : State::Race);
            }
            else if (item_ == kPracticeItem) to(State::Practice);
            else if (item_ == kTireExchange) to(State::Axle);
            else {
                play_menu_sound(kMenuSoundConfirm);
                leave(kParkingPage);
            }
            return;
        case State::Race:
            play_menu_sound(kMenuSoundConfirm);
            leave(kRaceEntryPage);
            return;
        case State::Practice:
            play_menu_sound(kMenuSoundConfirm);
            leave(kPracticePage);
            return;
        case State::Challenge: to(State::Question); return;
        case State::Question:
            play_menu_sound(kMenuSoundConfirm);
            challenge_.settle(*save_);
            back_ = {State::Course, State::Bar};
            go(State::Race, false);
            return;
        case State::Axle: to(State::Tyre); return;
        case State::Tyre:
            tyre_ = list_.current();
            if (tyre_ < 0) { // ours: the game's list has no such check that we found
                play_menu_sound(kMenuSoundRefused);
                return;
            }
            change_tyres();
            to(State::Switched);
            return;
        case State::Switched:
            play_menu_sound(kMenuSoundConfirm);
            back_ = {State::Course};
            go(State::Bar, false);
            return;
        }
    }
    void back()
    {
        if (state_ == State::Switched || state_ == State::Challenge || state_ == State::Question) {
            play_menu_sound(kMenuSoundRefused);
            return;
        }
        play_menu_sound(kMenuSoundBack);
        if (back_.empty()) {
            leave(night_ ? kNightHubPage : kConquestHubPage);
            return;
        }
        const State to = back_.back();
        back_.pop_back();
        go(to, false);
    }

    // 0x277820 and 0x2772A0: a state's entrance
    void open(State s)
    {
        const State from = state_;
        const bool first = !opened_;
        opened_ = true;
        state_ = s;
        phase_ = Phase::Opening;
        opening_.clear();
        const auto start = [&](ScreenIndex v, std::size_t slot, u32 n) {
            screens_[v].play(slot, anim(n), false);
            opening_.push_back({v, slot});
        };
        const auto courses_in = [&] {
            start(kBackdrop, kEnterSlot, 560);
            screens_[kBackdrop].play(kLoopSlot, anim(561), true);
            start(kCourses, kEnterSlot, 556);
        };
        const auto map_in = [&] {
            start(kMap, kEnterSlot, 562);
            screens_[kMap].play(kExitSlot, anim(563), false);
            screens_[kMap].play(kLoopSlot, anim(564), true);
        };
        sliding_ = false;
        shown_course_ = course_;
        switch (s) {
        case State::Course:
            map_in();
            if (first || from != State::Bar) courses_in();
            pulse_arrows();
            break;
        case State::Bar:
            if (first) {
                courses_in();
                map_in();
            }
            start(kBar, kEnterSlot, 565);
            screens_[kBar].play(kExitSlot, anim(567), false);
            screens_[kBar].play(kToTyresSlot, anim(569), false);
            if (from == State::Axle) start(kBar, kFromTyresSlot, 570);
            item_ = next_allowed(bar_mask(), item_, 0, kBarItems);
            frames_.attach(&screens_[kBar], 18);
            frames_.restart(item_, anim(kPulse));
            break;
        case State::Race:
            if (first) courses_in();
            start(kRaces, kEnterSlot, 93);
            screens_[kRaces].play(kExitSlot, anim(94), false);
            race_ = next_allowed(race_mask(), race_, 0, kRaceKinds);
            frames_.attach(&screens_[kRaces], 18);
            frames_.restart(race_, anim(kPulse));
            break;
        case State::Practice:
            if (first) {
                // coming back from practice: the backdrop and the bar already stand, closed as they were left
                screens_[kBackdrop].play(kEnterSlot, anim(560), false);
                finish(kBackdrop, kEnterSlot);
                screens_[kBackdrop].play(kLoopSlot, anim(561), true);
                screens_[kBar].play(kExitSlot, anim(567), false);
                finish(kBar, kExitSlot);
                frames_.attach(&screens_[kBar], 18);
                frames_.deactivate();
            }
            start(kPractice, kEnterSlot, 783);
            screens_[kPractice].play(kExitSlot, anim(784), false);
            frames_.attach(&screens_[kPractice], 19);
            frames_.restart(practice_, anim(kPulse));
            break;
        case State::Axle:
            start(kAxles, kEnterSlot, 863);
            screens_[kAxles].play(kExitSlot, anim(864), false);
            frames_.attach(&screens_[kAxles], 28);
            frames_.restart(axle_, anim(kPulse));
            break;
        case State::Tyre:
            start(kTyres, kEnterSlot, 865);
            start(kFitted, kEnterSlot, 867);
            list_.build_from(tyres());
            break;
        case State::Challenge: break;
        case State::Question: challenge_.ask(); break;
        case State::Switched: message_.open(fe_->anims); break;
        }
    }
    void finish(ScreenIndex v, std::size_t slot)
    {
        while (screens_[v].advance(slot)) {}
    }
    void pulse_arrows()
    {
        ScreenView& v = screens_[kCourses];
        v.play(kLoopSlot, anim(kPulse), true, v.item_by_id(8));
    }

    void advance()
    {
        if (state_ != State::Tyre && state_ != State::Switched) screens_[kBackdrop].advance(kLoopSlot);
        frames_.advance();
        list_.advance();
        if (state_ == State::Course) {
            if (sliding_ && !screens_[kCourses].advance(slide_slot_)) {
                sliding_ = false;
                shown_course_ = course_;
                pulse_arrows();
                screens_[kMap].play(kLoopSlot, anim(564), true);
            }
            if (!sliding_) {
                screens_[kCourses].advance(kLoopSlot);
                screens_[kMap].advance(kLoopSlot);
            }
        }
        const auto run = [&](const std::vector<std::pair<ScreenIndex, std::size_t>>& all) {
            bool busy = false;
            for (const auto& [v, slot] : all) busy |= screens_[v].advance(slot);
            return busy;
        };
        if (phase_ == Phase::Opening) {
            if (!run(opening_) && !message_.busy() && !(challenge_.shown() && challenge_.busy())) phase_ = Phase::Steady;
        } else if (phase_ == Phase::Closing) {
            const bool busy = state_ == State::Switched ? message_.close() : state_ == State::Question ? challenge_.closing() : run(exit_);
            if (!busy) open(next_);
        }
    }

    // --- Keys (§23.2) ---
    void handle(MenuCode code)
    {
        if (code == MenuCode::Confirm) {
            confirm();
            return;
        }
        if (code == MenuCode::Back) {
            back();
            return;
        }
        const int across = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        const int down = code == MenuCode::Up ? -1 : code == MenuCode::Down ? 1 : 0;
        const auto move = [&](int& value, u32 mask, int step, int count) {
            if (step == 0) return false;
            const int to = next_allowed(mask, value, step, count);
            const bool changed = to != value;
            play_menu_sound(changed ? kMenuSoundCursor : kMenuSoundRefused);
            value = to;
            return changed;
        };
        switch (state_) {
        case State::Course:
            if (!move(course_, open_courses_, across, CoursePicture::kCourses)) return;
            sliding_ = true;
            slide_slot_ = across > 0 ? kSlideRightSlot : kSlideLeftSlot;
            screens_[kCourses].play(slide_slot_, anim(across > 0 ? kSlideRight : kSlideLeft), false);
            return;
        case State::Bar:
            if (move(item_, bar_mask(), across, kBarItems)) frames_.set(item_, anim(kPulse));
            return;
        case State::Race:
            if (move(race_, race_mask(), across, kRaceKinds)) frames_.set(race_, anim(kPulse));
            return;
        case State::Practice:
            if (move(practice_, ~0u, down, kPracticeKinds)) frames_.set(practice_, anim(kPulse));
            return;
        case State::Axle:
            if (move(axle_, ~0u, down, kAxleKinds)) frames_.set(axle_, anim(kPulse));
            return;
        case State::Tyre: list_.handle(code); return;
        case State::Challenge: return;
        case State::Question:
            if (down == 0) return;
            play_menu_sound((down > 0) == (challenge_.answer() == 1) ? kMenuSoundRefused : kMenuSoundCursor);
            challenge_.choose(down > 0 ? 1 : 0);
            return;
        case State::Switched: return;
        }
    }

    // --- What the screens show ---
    static void dim(ScreenView& v, i32 group, u32 mask) // 0x222580
    {
        const auto items = v.children(v.item_by_id(group));
        for (std::size_t i = 0; i < items.size(); ++i)
            v.set_property(items[i], kOpacityProperty, mask >> i & 1 ? 1.0f : kDimmed);
    }
    void fill(const TextBank& bank)
    {
        fill_courses();
        const auto text = [&](ScreenIndex s, i32 id, std::vector<u16> glyphs, u32 palette = 0) {
            screens_[s].set_text(screens_[s].item_by_id(id), std::move(glyphs), palette);
        };
        const bool steady = phase_ == Phase::Steady;
        switch (state_) {
        case State::Course:
        case State::Challenge:
        case State::Question: break;
        case State::Practice:
            text(kPractice, 0, format_text(bank.string(kAttackFormat), {TextArg::str(bank.string(kTimeAttack)), TextArg::str(bank.string(kAttack))}));
            text(kPractice, 1, format_text(bank.string(kAttackFormat), {TextArg::str(bank.string(kAttackCa)), TextArg::str(bank.string(kAttack))}));
            [[fallthrough]];
        case State::Bar:
            dim(screens_[kBar], 17, bar_mask());
            text(kBar, 14, bank.string(kBarName + static_cast<u32>(item_)));
            break;
        case State::Race:
            dim(screens_[kRaces], 17, race_mask());
            text(kRaces, 14, steady ? bank.string(kRaceName + static_cast<u32>(race_)) : std::vector<u16>{});
            break;
        case State::Axle:
            for (i32 i = 0; i < kAxleKinds; ++i) text(kAxles, i, bank.string(kAxleName + static_cast<u32>(i)));
            break;
        case State::Tyre:
        case State::Switched: {
            if (save_) list_.fill(bank, paints_ ? &*paints_ : nullptr, *save_);
            // §17.9: the fitted tyres' kind and level, no kind for NORMAL
            const std::vector<u8> rec = car();
            for (i32 a = 0; a < 2 && !rec.empty(); ++a) {
                const u32 kind = rec[static_cast<std::size_t>(0x29 + 4 * a)], level = rec[static_cast<std::size_t>(0x2A + 4 * a)];
                text(kFitted, 2 * a, level > 0 ? bank.string(kTyreKind + kind) + bank.string(kSpace) + bank.string(kTireWord) : std::vector<u16>{});
                text(kFitted, 2 * a + 1, bank.string(part_state_string(24, static_cast<int>(level))), kLabelPalette);
            }
            break;
        }
        }
    }
    // 0x276A70: the course's name, outline and data, two of each for the slide; the map's spot
    void fill_courses()
    {
        ScreenView& v = screens_[kCourses];
        const auto picture = [&](i32 id, int n) { v.set_property(v.item_by_id(id), kPictureProperty, static_cast<float>(n)); };
        const std::array<int, 2> pair{sliding_ ? shown_course_ : course_, course_};
        for (i32 k = 0; k < 2; ++k) {
            const int c = pair[static_cast<std::size_t>(k)];
            picture(4 + k, c);
            picture(2 + k, 19 + c);
            // only the long courses have a data picture
            v.set_visible(v.item_by_id(6 + k), c < CoursePicture::kLongCourses);
            if (c < CoursePicture::kLongCourses) picture(6 + k, 40 + c);
        }
        const bool still = state_ == State::Course && phase_ == Phase::Steady && !sliding_;
        v.set_visible(v.item_by_id(8), still);
        ScreenView& map = screens_[kMap];
        map.set_visible(map.item_by_id(21), still);
        for (i32 i = 0; i < CoursePicture::kCourses; ++i) map.set_visible(map.item_by_id(i), still && i == course_);
    }
    // "FRONT & REAR (tyre) was switched out."
    std::vector<u16> switched_text(const TextBank& bank) const
    {
        const PaintTable* paints = paints_ ? &*paints_ : nullptr;
        return format_text(bank.string(kSwitchedName), {TextArg::str(bank.string(kAxleName + static_cast<u32>(axle_)))}) +
               part_name(bank, tyre_) + bank.string(kSpace) + part_value(bank, paints, tyre_) + bank.string(kSwitched);
    }
    int help() const
    {
        switch (state_) {
        case State::Course: return static_cast<int>(kCourseHelp);
        case State::Race: return static_cast<int>(kRaceHelp) + race_;
        case State::Bar:
        case State::Practice:
        case State::Axle: return static_cast<int>(kBarHelp) + item_;
        case State::Challenge:
        case State::Question:
        case State::Tyre:
        case State::Switched: break;
        }
        return kBlankHelp;
    }

    GameContext* ctx_ = nullptr;
    FrontEnd* fe_ = nullptr;
    SaveState* save_ = nullptr;
    std::vector<ScreenView> screens_;
    std::optional<PaintTable> paints_;
    std::optional<RaceTables> tables_;
    PartsList list_;
    HudHeader hud_;
    Dialog message_;
    RivalChallenge challenge_;
    FrameCursor frames_;
    MenuCodeReader reader_;
    CoursePicture picture_;
    State state_ = State::Course, next_ = State::Course;
    Phase phase_ = Phase::Opening;
    std::vector<State> back_;
    std::vector<std::pair<ScreenIndex, std::size_t>> opening_, exit_;
    bool opened_ = false, leaving_ = false, sliding_ = false, night_ = false;
    std::size_t slide_slot_ = kSlideRightSlot;
    u32 open_courses_ = SaveState::kFirstCourses;
    int course_ = 0, shown_course_ = 0;
    int item_ = 0, race_ = 0, practice_ = 0, axle_ = 0; // the cursors of states 1, 2, 3 and 6
    int tyre_ = -1;
};

} // namespace

std::unique_ptr<FrontEndPage> make_go_pass_page() { return std::make_unique<GoPassPage>(); }

} // namespace txrd2r
