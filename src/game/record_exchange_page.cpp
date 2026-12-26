// RECORD CHALLENGE's RP EXCHANGE (front-end page 32, docs/specs/record_challenge.md §7): cars and courses for record points.
#include "formats/car_db.hpp"
#include "game/car_panels.hpp"
#include "game/car_record.hpp"
#include "game/car_view.hpp"
#include "game/maker_strip.hpp"
#include "game/net_page.hpp"
#include "game/race_records.hpp"
#include "game/record_lists.hpp"

#include <algorithm>
#include <optional>

namespace txrd2r {

namespace {

enum ScreenIndex : std::size_t { kMakerBack, kShowroom, kCarPrice, kArrows, kCourseBack, kCourses, kMap, kCoursePrice };
enum State { kMaker, kCar, kAskCar, kGotCar, kPoorForCar, kCourse, kAskCourse, kGotCourse, kPoorForCourse }; // the game's numbers

constexpr u32 kSpecRowEntry = 19586;
constexpr u32 kAddCar = 2652, kAddedCar = 2653, kAddCourse = 2654, kAddedCourse = 2655, kTooFew = 2656, kMakerHelp = 2657, kCarHelp = 2658, kCourseHelp = 2659;
constexpr u32 kRecordPoints = 2681, kPriceFormat = 1021;
constexpr i32 kPictureProperty = 0;

class RecordExchangePage final : public NetPage {
public:
    RecordExchangePage() : NetPage({19408, 19426, kCarSelectorEntry, 19412, 19413, 19414, 19425}, 19406) {}

private:
    int home() const override { return kRecordPage; }
    bool with_header() const override { return false; }
    bool timed(int) const override { return true; }
    bool courses() const { return state_ >= kCourse; }

    bool begin(GameContext& ctx, std::string* error) override
    {
        cars_ = CarDatabase::load(ctx.vfs, error);
        tables_ = RecordTables::load(ctx.vfs, error);
        auto row = ScreenView::load(ctx.vfs, kSpecRowEntry, error);
        if (!cars_ || !tables_ || !row) return false;
        spec_row_ = std::move(*row);
        strip_.load(ctx.vfs);
        logo_.load(ctx.vfs);
        book_.emplace(*save_);
        set(kMakerBack, 13, kPictureProperty, 16);
        set(kShowroom, 4, kPictureProperty, 7);
        set(kCourseBack, 9, kPictureProperty, 10);
        course_ = next_course(RecordChoice::kCourses - 1, 1);
        slide_.attach(view(kCourses), 2, 3, anim(207), anim(208), std::max(course_, 0));
        list_makers();
        state_ = fe_->record_line == 1 ? kCourse : kMaker;
        return state_ == kCourse ? course_ >= 0 : !makers_.empty();
    }

    // --- What there is to get ---
    void list_makers()
    {
        makers_.clear();
        for (int id = 0; id < RecordBook::kCars; ++id) {
            const CarSpec* c = book_->offers_car(*tables_, id) ? cars_->car(id) : nullptr;
            if (c && std::find(makers_.begin(), makers_.end(), c->maker) == makers_.end()) makers_.push_back(c->maker);
        }
        std::sort(makers_.begin(), makers_.end());
        maker_ = std::clamp(maker_, 0, std::max(static_cast<int>(makers_.size()) - 1, 0));
    }
    void list_cars(int maker)
    {
        list_.clear();
        for (int id = 0; id < RecordBook::kCars; ++id) {
            const CarSpec* c = book_->offers_car(*tables_, id) ? cars_->car(id) : nullptr;
            if (c && c->maker == maker) list_.push_back(id);
        }
        car_ = std::clamp(car_, 0, std::max(count() - 1, 0));
        first_dot_ = 0;
    }
    int next_course(int from, int by) const // the same one if it is the last, -1 for none
    {
        for (int i = 1; i <= RecordChoice::kCourses; ++i) {
            const int n = (from + i * by + i * RecordChoice::kCourses) % RecordChoice::kCourses;
            if (!book_->owns_course(n)) return n;
        }
        return -1;
    }
    int count() const { return static_cast<int>(list_.size()); }
    int car() const { return list_[static_cast<std::size_t>(car_)]; }
    int price() const { return courses() ? tables_->course(course_, 0).price : tables_->car_prices[static_cast<std::size_t>(car())]; }

    // --- States (0x355CE0 comes, 0x355820 goes) ---
    void open(int from) override
    {
        switch (state_) {
        case kMaker:
            for (const std::size_t s : {kShowroom, kCarPrice, kArrows}) vanish(s);
            appear(kMakerBack);
            bring(kMakerBack, 195);
            view(kMakerBack).play(2, anim(194), true);
            break;
        case kCar:
            if (from != kMaker) break;
            vanish(kMakerBack);
            appear(kShowroom);
            view(kShowroom).play(2, anim(197), true);
            appear(kCarPrice);
            bring(kArrows, 592);
            break;
        case kCourse:
            vanish(kMakerBack);
            if (from < 0) {
                bring(kCourseBack, 203);
                view(kCourseBack).play(2, anim(204), true);
                appear(kCoursePrice);
            }
            bring(kMap, 209);
            view(kMap).play(2, anim(211), true);
            bring(kCourses, 205);
            blink(kCourses, 8);
            break;
        case kAskCar:
        case kAskCourse:
            answer_ = kYes;
            question_.open(fe_->anims);
            break;
        default: message_.open(fe_->anims); break;
        }
    }
    void close(int to) override
    {
        if (state_ == kCar && to == kMaker) take(kArrows, 593);
    }
    // What was exchanged is the player's once its message is gone. (0x357160)
    void left(int to) override
    {
        if (state_ == kGotCar) {
            book_->exchange_car(car(), price());
            list_makers();
        } else if (state_ == kGotCourse) {
            const int got = course_;
            book_->exchange_course(got, price());
            course_ = std::max(next_course(got, 1), 0);
            slide_.show(course_);
        }
        if (state_ == kGotCar && to == kCar) list_cars(chosen_maker_);
    }

    // --- Keys ---
    void handle(MenuCode code) override
    {
        const int across = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        if (code == MenuCode::Confirm) return confirm();
        if (code == MenuCode::Back) return back();
        if (state_ == kAskCar || state_ == kAskCourse) {
            if (code != MenuCode::Up && code != MenuCode::Down) return;
            answer_ = 1 - answer_;
            return play_menu_sound(kMenuSoundCursor);
        }
        if (across == 0) return;
        if (state_ == kCourse) {
            const int to = next_course(course_, across);
            play_menu_sound(to == course_ ? kMenuSoundRefused : kMenuSoundCursor);
            if (to == course_) return;
            course_ = to;
            slide_.set(to, across > 0);
        } else if (state_ == kMaker || state_ == kCar) {
            int& cursor = state_ == kMaker ? maker_ : car_;
            const int n = state_ == kMaker ? static_cast<int>(makers_.size()) : count();
            play_menu_sound(n < 2 ? kMenuSoundRefused : kMenuSoundCursor);
            cursor = (cursor + across + n) % n;
        }
    }
    void confirm() // 0x3569E0
    {
        play_menu_sound(kMenuSoundConfirm);
        const bool enough = (state_ != kCar && state_ != kCourse) || price() <= book_->points();
        switch (state_) {
        case kMaker:
            chosen_maker_ = makers_[static_cast<std::size_t>(maker_)];
            car_ = 0;
            list_cars(chosen_maker_);
            return go(kCar);
        case kCar: return go(enough ? kAskCar : kPoorForCar);
        case kAskCar: return go(answer_ == kYes ? kGotCar : kCar);
        case kCourse: return go(enough ? kAskCourse : kPoorForCourse);
        case kAskCourse: return go(answer_ == kYes ? kGotCourse : kCourse);
        default: return close_message();
        }
    }
    void back() // 0x356610
    {
        play_menu_sound(kMenuSoundBack);
        switch (state_) {
        case kMaker:
        case kCourse: return leave(kRecordPage);
        case kCar: return go(kMaker);
        case kAskCar: return go(kCar);
        case kAskCourse: return go(kCourse);
        default: return close_message();
        }
    }
    // After an exchange: to the maker's other cars, or the other makers, or back when nothing is left.
    void close_message()
    {
        if (state_ == kPoorForCar) return go(kCar);
        if (state_ == kPoorForCourse) return go(kCourse);
        if (state_ == kGotCourse) {
            if (next_course(course_, 1) == course_) return leave(kRecordPage);
            return go(kCourse);
        }
        if (count() > 1) return go(kCar);
        if (makers_.size() > 1) return go(kMaker);
        leave(kRecordPage);
    }
    bool sliding() const override { return slide_.moving(); }
    void move() override
    {
        slide_.frame();
        car_view_.turn();
    }

    // --- What it shows ---
    void fill(const TextBank& bank) override
    {
        const auto points = format_text(bank.string(kRecordNumber), {TextArg::num(book_->points())});
        put(kMakerBack, 14, points);
        put(kShowroom, 2, points);
        put(kCourseBack, 10, points);
        if (state_ == kMaker) return;
        for (const std::size_t s : {kCarPrice, kCoursePrice}) {
            put(s, 0, bank.string(kRecordPoints), 3);
            put(s, 1, format_text(bank.string(kPriceFormat), {TextArg::num(0), TextArg::num(price()), TextArg::num(4)}));
        }
        if (courses()) return fill_courses();
        fill_car_selector(view(kArrows), car_, count(), first_dot_);
    }
    void fill_courses() // 0x354E80, as page 29's
    {
        constexpr int kOutlines = 19, kPlaces = 40;
        for (const auto& [item, course] : {std::pair{2, slide_.before()}, std::pair{3, slide_.shown()}}) {
            set(kCourses, item, kPictureProperty, kOutlines + course);
            set(kCourses, item + 2, kPictureProperty, course);
            set(kCourses, item + 4, kPictureProperty, kPlaces + course);
        }
        const bool still = state_ == kCourse && steady() && !slide_.moving();
        show(kCourses, 8, still && next_course(course_, 1) != course_);
        show(kMap, 21, still);
        for (int n = 0; n < RecordChoice::kCourses; ++n) show(kMap, n, n == slide_.shown());
    }
    std::size_t behind() const override { return kShowroom; }
    void draw_behind(GameContext& ctx) override
    {
        if (!shown(kShowroom)) return;
        const std::vector<u8> r = new_car_record(*cars_, car());
        car_view_.show(ctx, *cars_, car(), SaveState::record_car(r).colour, CarTuning{});
        car_view_.draw(ctx, 0, 0, 640, 448);
    }
    void draw_over(GameContext& ctx) override
    {
        const TextBank* bank = fe_->text ? fe_->text->bank() : nullptr;
        if (!bank || courses()) return;
        if (state_ == kMaker) return strip_.draw(ctx.renderer, fe_->text, makers_, maker_);
        if (const CarSpec* c = cars_->car(car())) draw_car_spec_row(*spec_row_, *c, car(), *bank, ctx.renderer, fe_->text, std::vector<u8>{});
        logo_.draw(ctx.renderer, car());
    }
    std::vector<u16> words(const TextBank& bank) const override
    {
        if (state_ == kPoorForCar || state_ == kPoorForCourse) return bank.string(kTooFew);
        if (courses()) return format_text(bank.string(state_ == kAskCourse ? kAddCourse : kAddedCourse), {TextArg::str(course_name(bank, course_))});
        const CarSpec* c = cars_->car(car());
        return format_text(bank.string(state_ == kAskCar ? kAddCar : kAddedCar),
                           {TextArg::str(bank.string(static_cast<u32>(c ? c->maker : 0))), TextArg::str(bank.string(kCarNameFirstString + static_cast<u32>(car()))),
                            TextArg::str(bank.string(kCarModelFirstString + static_cast<u32>(car())))});
    }
    std::vector<u16> help(const TextBank& bank) const override
    {
        switch (state_) {
        case kMaker: return bank.string(kMakerHelp);
        case kCar: return bank.string(kCarHelp);
        case kCourse: return bank.string(kCourseHelp);
        default: return bank.string(kBlank);
        }
    }
    u32 hints() const override { return state_ == kMaker || state_ == kCar || state_ == kCourse ? kPlainHints : kQuestionHints; }

    std::optional<CarDatabase> cars_;
    std::optional<RecordTables> tables_;
    std::optional<ScreenView> spec_row_;
    std::optional<RecordBook> book_;
    MakerStrip strip_;
    CarLogo logo_;
    CarView car_view_{"exchange-car"};
    SlidingPicture slide_;
    std::vector<int> makers_, list_; // the makers' strings, and the cars of one
    int maker_ = 0, chosen_maker_ = 0, car_ = 0, first_dot_ = 0;
    int course_ = 0;
};

} // namespace

std::unique_ptr<FrontEndPage> make_record_exchange_page() { return std::make_unique<RecordExchangePage>(); }

} // namespace txrd2r
