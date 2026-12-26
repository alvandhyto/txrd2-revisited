// DRESS UP SHOP's BODY COLOR CHANGE (front-end page 6, docs/specs/dress_up_shop.md §6): the current car in one of its dealer's
// colours, in MAZIORA, or in a colour of the player's own.
#include "formats/car_db.hpp"
#include "game/car_panels.hpp"
#include "game/car_view.hpp"
#include "game/colour_sliders.hpp"
#include "game/net_page.hpp"

#include <algorithm>
#include <optional>

namespace txrd2r {

namespace {

enum ScreenIndex : std::size_t { kBack, kDealerPlate, kMazioraPlate, kMix, kSwatches, kAsk };
enum State { kDealer = 0, kMaziora = 1, kMixed = 2, kSameColour = 3, kConfirm = 4, kNoFunds = 5 }; // the game's numbers

constexpr u32 kSpecRowEntry = 19585;
constexpr u32 kPrice = 150; // in thousands
constexpr u32 kDealerHelp = 3211, kSameMessage = 3212, kQuestion = 3213, kFundsMessage = 1011, kYesText = 711, kNoText = 712;
constexpr i32 kSwatchFrames = 63, kAnswerFrames = 42, kPriceText = 39, kQuestionText = 40;
constexpr int kMazioraColour = -1, kMixedColour = -2; // the record's +0

class BodyColourPage final : public NetPage {
public:
    BodyColourPage() : NetPage({19561, 19562, 19563, kColourSelectorEntry, 19564}, 19657) {}

private:
    int home() const override { return kDressUpPage; }
    bool timed(int) const override { return true; }

    bool begin(GameContext& ctx, std::string* error) override
    {
        cars_ = CarDatabase::load(ctx.vfs, error);
        auto row = ScreenView::load(ctx.vfs, kSpecRowEntry, error);
        record_ = save_->driven_record();
        if (!cars_ || !row || record_.size() < 8) return false;
        spec_row_ = std::move(*row);
        const CarSpec* car = cars_->car(SaveState::record_car(record_).car);
        if (!car || car->dealer_colours.empty()) return false;
        colours_ = car->dealer_colours;
        swatch_frames_.attach(&view(kSwatches), kSwatchFrames);
        answer_frames_.attach(&view(kAsk), kAnswerFrames);
        sliders_.attach(&view(kMix));
        now_ = record_colour() == kMixedColour ? Hsv8{static_cast<u16>(record_[4] | record_[5] << 8), record_[6], record_[7]} : dealer_colour(std::max(record_colour(), 0));
        sliders_.colour = now_;
        state_ = mode_ = std::clamp(fe_->colour_row, static_cast<int>(kDealer), static_cast<int>(kMixed));
        car_view_.start_view(CarView::View::Arrival);
        return true;
    }

    int record_colour() const { return static_cast<i16>(record_[0] | record_[1] << 8); }
    Hsv8 dealer_colour(int n) const // its first paint
    {
        const PaintColour& c = colours_[static_cast<std::size_t>(std::min(n, count() - 1))][0];
        return {c.hue, c.saturation, c.value};
    }
    int count() const { return static_cast<int>(colours_.size()); }
    static bool same(const Hsv8& a, const Hsv8& b) { return a.hue == b.hue && a.saturation == b.saturation && a.value == b.value; }

    // The record with what is chosen now.
    std::vector<u8> chosen() const
    {
        std::vector<u8> r = record_;
        const auto put = [&r](std::size_t at, int v) { r[at] = static_cast<u8>(v), r[at + 1] = static_cast<u8>(v >> 8); };
        put(0, mode_ == kDealer ? cursor_ : mode_ == kMaziora ? kMazioraColour : kMixedColour);
        if (mode_ == kMixed) {
            put(4, sliders_.colour.hue);
            r[6] = sliders_.colour.saturation;
            r[7] = sliders_.colour.value;
        }
        return r;
    }

    void open(int from) override
    {
        if (from < 0) {
            bring(kBack, 674);
            view(kBack).play(2, anim(675), true);
            if (mode_ == kDealer) bring(kDealerPlate, 444);
            else if (mode_ == kMaziora) bring(kMazioraPlate, 445);
            else bring(kMix, 446);
        }
        switch (state_) {
        case kDealer:
            bring(kSwatches, 596);
            swatch_frames_.restart(cursor_, anim(FrameCursor::kPulseAnim));
            break;
        case kMixed: sliders_.open(sliders_.colour, anim(ColourSliders::kFramePulse), anim(FrameCursor::kPulseAnim)); break;
        case kConfirm:
            answer_ = kYes;
            bring(kAsk, 448);
            answer_frames_.restart(answer_, anim(FrameCursor::kPulseAnim));
            break;
        case kSameColour:
        case kNoFunds: message_.open(fe_->anims); break;
        default: break;
        }
    }
    void close(int) override
    {
        if (state_ == kDealer) {
            swatch_frames_.deactivate();
            take(kSwatches, 597);
        } else if (state_ == kMixed) {
            sliders_.close();
        } else if (state_ == kConfirm) {
            answer_frames_.deactivate();
            take(kAsk, 449);
        }
    }

    void handle(MenuCode code) override
    {
        if (code == MenuCode::Confirm) return confirm();
        if (code == MenuCode::Back) return back();
        const int across = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        const int down = code == MenuCode::Up ? -1 : code == MenuCode::Down ? 1 : 0;
        if (state_ == kDealer && across != 0) {
            play_menu_sound(count() < 2 ? kMenuSoundRefused : kMenuSoundCursor);
            cursor_ = (cursor_ + across + count()) % count();
            swatch_frames_.set(cursor_, anim(FrameCursor::kPulseAnim));
        } else if (state_ == kMixed && down != 0) {
            play_menu_sound(kMenuSoundCursor);
            sliders_.step_row(down);
        } else if (state_ == kMixed && across != 0 && sliders_.row() != ColourSliders::kResetRow) {
            play_menu_sound(sliders_.step(across) ? kMenuSoundCursor : kMenuSoundRefused);
        } else if (state_ == kConfirm && down != 0) {
            answer(down < 0 ? kYes : kNo);
        }
    }
    void answer(int to)
    {
        play_menu_sound(to == answer_ ? kMenuSoundRefused : kMenuSoundCursor);
        answer_ = to;
        answer_frames_.set(answer_, anim(FrameCursor::kPulseAnim));
    }
    void confirm() // 0x371FE0
    {
        play_menu_sound(kMenuSoundConfirm);
        const bool maziora = record_colour() == kMazioraColour;
        switch (state_) {
        case kDealer: return go(!maziora && same(dealer_colour(cursor_), now_) ? kSameColour : kConfirm);
        case kMaziora: return go(maziora ? kSameColour : kConfirm);
        case kMixed:
            if (sliders_.row() == ColourSliders::kResetRow) sliders_.colour = now_;
            else go(!maziora && same(sliders_.colour, now_) ? kSameColour : kConfirm);
            return;
        case kConfirm:
            if (answer_ == kNo) return go(mode_);
            if (save_->money() < kPrice) return go(kNoFunds);
            record_ = chosen();
            for (u32 i = 0; i < 8; ++i) save_->set_driven_record_byte(i, record_[i]);
            save_->spend_money(kPrice);
            return leave(kDressUpPage);
        default: return go(mode_);
        }
    }
    void back() // 0x371E50
    {
        play_menu_sound(kMenuSoundBack);
        if (state_ == kConfirm) { // only to the NO
            answer_ = kNo;
            answer_frames_.set(answer_, anim(FrameCursor::kPulseAnim));
        } else if (state_ == kSameColour || state_ == kNoFunds) {
            go(mode_);
        } else {
            leave(kDressUpPage);
        }
    }

    void move() override
    {
        swatch_frames_.advance();
        answer_frames_.advance();
        sliders_.advance();
        car_view_.turn();
    }

    void fill(const TextBank& bank) override
    {
        fill_colour_swatches(view(kSwatches), cars_->car(SaveState::record_car(record_).car));
        sliders_.fill(bank);
        put(kAsk, kQuestionText, bank.string(kQuestion));
        put(kAsk, kPriceText, cp_text(bank, kPrice, 0, 4));
        put(kAsk, 0, bank.string(kYesText));
        put(kAsk, 1, bank.string(kNoText));
    }
    void draw_behind(GameContext& ctx) override
    {
        const std::vector<u8> r = chosen();
        const SaveState::GarageCar g = SaveState::record_car(r);
        car_view_.show(ctx, *cars_, g.car, g.colour, car_tuning(r));
        car_view_.draw(ctx, 0, 0, 640, 448);
        const TextBank* bank = fe_->text ? fe_->text->bank() : nullptr;
        if (const CarSpec* c = cars_->car(g.car); c && bank) draw_car_spec_row(*spec_row_, *c, g.car, *bank, ctx.renderer, fe_->text, r);
    }
    std::vector<u16> words(const TextBank& bank) const override { return bank.string(state_ == kNoFunds ? kFundsMessage : kSameMessage); }
    std::vector<u16> help(const TextBank& bank) const override { return bank.string(state_ == kDealer || state_ == kMixed ? kDealerHelp : kBlank); }
    u32 hints() const override { return kQuestionHints; }

    std::optional<CarDatabase> cars_;
    std::optional<ScreenView> spec_row_;
    std::vector<std::array<PaintColour, 4>> colours_;
    std::vector<u8> record_; // the car's, as it is
    Hsv8 now_;               // the colour it has
    CarView car_view_{"body-colour", kDressUpStudioEntry};
    ColourSliders sliders_;
    FrameCursor swatch_frames_, answer_frames_;
    int mode_ = kDealer, cursor_ = 0;
};

} // namespace

std::unique_ptr<FrontEndPage> make_body_colour_page() { return std::make_unique<BodyColourPage>(); }

} // namespace txrd2r
