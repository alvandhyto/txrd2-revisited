// RECORD CHALLENGE's CAR SELECT (front-end page 28, docs/specs/record_challenge.md §3): a car of the ones that may be driven
// here, one of the garage's or one of CUSTOM FACTORY's.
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

enum ScreenIndex : std::size_t { kMakerBack, kMakerTitle, kShowroom, kListKey, kArrows, kColours };
enum State { kMaker = 0, kCar = 1, kOwnCar = 2, kCustomCar = 3, kColour = 4, kAssist = 5 }; // the game's numbers

constexpr u32 kSpecRowEntry = 19586;
constexpr u32 kMakerHelp = 958, kCarHelp = 959, kColourHelp = 973, kAssistQuestion = 835;
constexpr i32 kPictureProperty = 0;

class RecordCarPage final : public NetPage {
public:
    RecordCarPage() : NetPage({19407, 19408, 19409, kCarSelectorEntry, kColourSelectorEntry}, 19406) {}

private:
    int home() const override { return kRecordPage; }
    bool with_header() const override { return false; }
    bool timed(int) const override { return true; }
    bool own() const { return category_ != RecordChoice::NormalCar; } // a car with its parts, not one off the makers' lists

    bool begin(GameContext& ctx, std::string* error) override
    {
        cars_ = CarDatabase::load(ctx.vfs, error);
        auto row = ScreenView::load(ctx.vfs, kSpecRowEntry, error);
        if (!cars_ || !row) return false;
        spec_row_ = std::move(*row);
        strip_.load(ctx.vfs);
        logo_.load(ctx.vfs);
        book_.emplace(*save_);
        assist_ = fe_->record.shift_assist;
        frames_.attach(&view(kColours), 63);
        category_ = fe_->record_category;
        const std::size_t attack = static_cast<std::size_t>(std::clamp(fe_->record.attack, 0, 2));
        set(kMakerBack, 13, kPictureProperty, std::array{19, 13, 17}[attack]);
        set(kShowroom, 4, kPictureProperty, std::array{11, 4, 9}[attack]);
        for (int id = 0; id < RecordBook::kCars; ++id) {
            const CarSpec* c = book_->owns_car(id) ? cars_->car(id) : nullptr;
            if (c && std::find(makers_.begin(), makers_.end(), c->maker) == makers_.end()) makers_.push_back(c->maker);
        }
        std::sort(makers_.begin(), makers_.end());
        state_ = kMaker;
        if (category_ == RecordChoice::PlayersCar)
            for (int i = 0; i < static_cast<int>(save_->garage().size()); ++i) own_cars_.push_back(save_->garage_record(i));
        else if (category_ == RecordChoice::CustomCar)
            for (const int slot : book_->custom_cars()) own_cars_.push_back(book_->custom_car(*cars_, slot));
        if (own() && !own_cars_.empty()) {
            state_ = own_state();
            car_ = fe_->previous_page == kPlayerCarPage ? std::clamp(fe_->picked_car, 0, count() - 1) : 0;
        }
        return state_ != kMaker || !makers_.empty();
    }

    // --- The cars ---
    State own_state() const { return category_ == RecordChoice::CustomCar ? kCustomCar : kOwnCar; }
    int count() const { return static_cast<int>(own() ? own_cars_.size() : list_.size()); }
    void list_cars() // of the maker
    {
        list_.clear();
        for (int id = 0; id < RecordBook::kCars; ++id) {
            const CarSpec* c = book_->owns_car(id) ? cars_->car(id) : nullptr;
            if (c && c->maker == makers_[static_cast<std::size_t>(maker_)]) list_.push_back(id);
        }
        car_ = colour_ = 0;
        first_dot_ = 0;
    }
    std::vector<u8> record() const
    {
        if (own()) return own_cars_[static_cast<std::size_t>(car_)];
        std::vector<u8> r = new_car_record(*cars_, list_[static_cast<std::size_t>(car_)]);
        r[0] = static_cast<u8>(colour_);
        r[1] = static_cast<u8>(colour_ >> 8);
        return r;
    }
    const CarSpec* spec() const { return cars_->car(SaveState::record_car(record()).car); }
    int colours() const { return spec() ? std::max(static_cast<int>(spec()->dealer_colours.size()), 1) : 1; }

    // --- States (0x3476F0 comes, 0x347540 goes) ---
    void open(int from) override
    {
        switch (state_) {
        case kMaker:
            appear(kMakerBack);
            bring(kMakerBack, 195);
            view(kMakerBack).play(2, anim(194), true);
            bring(kMakerTitle, 196);
            vanish(kShowroom);
            break;
        case kCar:
        case kOwnCar:
        case kCustomCar:
            if (from == kAssist) break;
            enter_showroom();
            if (own()) appear(kListKey);
            bring(kArrows, 592);
            break;
        case kColour:
            bring(kColours, 596);
            frames_.restart(colour_, anim(FrameCursor::kPulseAnim));
            break;
        case kAssist:
            always_ = spec() && spec()->lowest_ratio > 0.0f; // frontend.md §21.3
            answer_ = assist_ || always_ ? kYes : kNo;
            question_.open(fe_->anims);
            break;
        default: break;
        }
    }
    void enter_showroom()
    {
        for (const std::size_t s : {std::size_t{kMakerBack}, std::size_t{kMakerTitle}}) vanish(s);
        appear(kShowroom);
        view(kShowroom).play(2, anim(197), true);
    }
    void close(int to) override
    {
        if (state_ == kColour) take(kColours, 597);
        if (state_ == kCar && to != kAssist) take(kArrows, 593);
    }

    // --- Keys ---
    void handle(MenuCode code) override
    {
        const int across = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        const int down = code == MenuCode::Up ? -1 : code == MenuCode::Down ? 1 : 0;
        if (code == MenuCode::Confirm) return confirm();
        if (code == MenuCode::Back) return back();
        if (own() && state_ != kAssist && code == MenuCode::R1) { // the list of PLAYER'S CAR (0x3487D0)
            play_menu_sound(kMenuSoundConfirm);
            fe_->pick_for_page = fe_->page;
            fe_->picked_car = car_;
            fe_->pick_custom = category_ == RecordChoice::CustomCar;
            return leave(kPlayerCarPage);
        }
        if (state_ == kAssist) {
            if (down == 0) return;
            if (always_) return play_menu_sound(kMenuSoundRefused);
            answer_ = 1 - answer_;
            return play_menu_sound(kMenuSoundCursor);
        }
        if (across == 0) return;
        int& cursor = state_ == kMaker ? maker_ : state_ == kColour ? colour_ : car_;
        const int n = state_ == kMaker ? static_cast<int>(makers_.size()) : state_ == kColour ? colours() : count();
        play_menu_sound(n < 2 ? kMenuSoundRefused : kMenuSoundCursor);
        cursor = (cursor + across + n) % n;
        if (state_ == kColour) frames_.set(colour_, anim(FrameCursor::kPulseAnim));
    }
    bool one_colour() const { return spec() && spec()->maker == kNoColourMaker; }
    static constexpr int kNoColourMaker = 17; // 0x3482C0
    void confirm() // 0x3482C0
    {
        play_menu_sound(kMenuSoundConfirm);
        switch (state_) {
        case kMaker: list_cars(); return go(kCar);
        case kCar: colour_ = 0; return go(one_colour() ? kAssist : kColour);
        case kOwnCar:
        case kCustomCar:
        case kColour: return go(kAssist);
        case kAssist:
            assist_ = answer_ == kYes;
            fe_->record.category = category_;
            fe_->record.car = record();
            fe_->record.shift_assist = assist_;
            return leave(kRecordPage);
        default: return;
        }
    }
    void back() // 0x3483B0
    {
        play_menu_sound(kMenuSoundBack);
        switch (state_) {
        case kCar: return go(kMaker);
        case kColour: return go(kCar);
        case kAssist: return go(own() ? own_state() : one_colour() ? kCar : kColour);
        default: return leave(kRecordPage);
        }
    }

    void move() override
    {
        frames_.advance();
        car_view_.turn();
    }

    // --- What it shows ---
    void fill(const TextBank& bank) override
    {
        const auto points = format_text(bank.string(kRecordNumber), {TextArg::num(book_->points())});
        put(kMakerBack, 14, points);
        put(kShowroom, 2, points);
        if (state_ == kMaker) return;
        fill_car_selector(view(kArrows), car_, count(), first_dot_);
        fill_colour_swatches(view(kColours), spec());
    }
    std::size_t behind() const override { return kShowroom; }
    void draw_behind(GameContext& ctx) override
    {
        if (state_ == kMaker) return;
        const std::vector<u8> r = record();
        const SaveState::GarageCar g = SaveState::record_car(r);
        car_view_.show(ctx, *cars_, g.car, g.colour, own() ? car_tuning(r) : CarTuning{});
        car_view_.draw(ctx, 0, 0, 640, 448);
    }
    void draw_over(GameContext& ctx) override
    {
        const TextBank* bank = fe_->text ? fe_->text->bank() : nullptr;
        if (!bank) return;
        if (state_ == kMaker) return strip_.draw(ctx.renderer, fe_->text, makers_, maker_);
        const std::vector<u8> r = record();
        const int id = SaveState::record_car(r).car;
        if (const CarSpec* c = cars_->car(id)) draw_car_spec_row(*spec_row_, *c, id, *bank, ctx.renderer, fe_->text, own() ? r : std::vector<u8>{});
        logo_.draw(ctx.renderer, id);
    }
    std::vector<u16> words(const TextBank& bank) const override { return bank.string(kAssistQuestion); }
    std::vector<u16> help(const TextBank& bank) const override
    {
        switch (state_) {
        case kMaker: return bank.string(kMakerHelp);
        case kColour: return bank.string(kColourHelp);
        case kAssist: return bank.string(kBlank);
        default: return bank.string(kCarHelp);
        }
    }
    u32 hints() const override { return state_ == kAssist ? kQuestionHints : kPlainHints; }

    std::optional<CarDatabase> cars_;
    std::optional<ScreenView> spec_row_;
    std::optional<RecordBook> book_;
    MakerStrip strip_;
    CarLogo logo_;
    CarView car_view_{"record-car"};
    FrameCursor frames_;
    std::vector<int> makers_, list_; // the makers' strings, and the cars of one
    std::vector<std::vector<u8>> own_cars_; // the records of the garage's cars, or of CUSTOM FACTORY's
    int category_ = RecordChoice::NormalCar;
    int maker_ = 0, car_ = 0, colour_ = 0, first_dot_ = 0;
    bool assist_ = true, always_ = false;
};

} // namespace

std::unique_ptr<FrontEndPage> make_record_car_page() { return std::make_unique<RecordCarPage>(); }

} // namespace txrd2r
