// PRIZE INFO (front-end page 27): the forty prizes, and each of those won in 3D (docs/specs/frontend.md §29).
#include "game/net_page.hpp"
#include "game/parts_motion.hpp"
#include "game/prize_view.hpp"

namespace txrd2r {

namespace {

enum ScreenIndex : std::size_t { kBack, kList, kPrize, kNotWon };
enum State { kChoose = 0, kLook = 1 };
constexpr int kRows = 9; // and a tenth that shows while they move
constexpr u32 kNumber = 1009, kPrizeNumber = 1010, kUnknown = 1008, kPrizeName = 2502, kNickname = 1728, kRaceName = 646;
constexpr u32 kDays = 3692, kNoDays = 3693, kNotWonText = 3691;
constexpr u32 kLabel = 4, kGold = 3;
constexpr i32 kFrames = 118, kPageDown = 113, kPageUp = 114, kArrows = 115;
constexpr std::size_t kSlideSlot = 12;
constexpr int kWait = 20, kChange = 10; // a key starts to count from here down, and here the next prize takes the place

class PrizeInfoPage final : public NetPage {
public:
    PrizeInfoPage() : NetPage({19544, 19545, 19546}, 19543) {}

private:
    static constexpr int kPrizes = SaveState::kPrizes;

    bool begin(GameContext& ctx, std::string*) override
    {
        ctx_ = &ctx;
        frames_.attach(&view(kList), kFrames);
        frames_.deactivate();
        return true;
    }
    void open(int) override // 0x2C6490
    {
        if (state_ == kChoose) {
            at_.top = std::min(at_.top, kPrizes - kRows);
            bring(kList, 392);
            frames_.restart(at_.row, anim(FrameCursor::kPulseAnim));
            blink(kList, kArrows);
            return;
        }
        shown_ = at_.cursor();
        wait_ = 0;
        look();
        bring(kPrize, 396);
        blink(kPrize, 12);
    }
    void close(int to) override
    {
        if (to < 0) return; // at once
        if (state_ == kChoose) {
            frames_.deactivate();
            take(kList, 393);
        } else {
            seen_ = false;
            take(kPrize, 397);
        }
    }
    void left(int) override { vanish(kNotWon); }

    void handle(MenuCode code) override
    {
        const bool list = state_ == kChoose;
        switch (code) {
        case MenuCode::Confirm:
            play_menu_sound(kMenuSoundConfirm);
            return go(list ? kLook : kChoose);
        case MenuCode::Back:
            play_menu_sound(kMenuSoundBack);
            return list ? leave(kGaragePage) : go(kChoose);
        case MenuCode::Up:
        case MenuCode::Down:
            if (list) step(code == MenuCode::Down ? 1 : -1);
            return;
        case MenuCode::Left:
        case MenuCode::Right:
            if (!list) turn_to(code == MenuCode::Right ? 1 : -1);
            return;
        case MenuCode::L2:
        case MenuCode::R2:
            if (list) page(code == MenuCode::R2 ? 1 : -1);
            return;
        default: return;
        }
    }
    void step(int by)
    {
        const int to = at_.cursor() + by;
        if (to < 0 || to >= kPrizes) return play_menu_sound(kMenuSoundRefused);
        play_menu_sound(kMenuSoundCursor);
        if (at_.step(by, kRows)) {
            slide_.start(view(kList), anim(by > 0 ? 394 : 395), by);
            blink(kList, kArrows);
        }
        frames_.set(at_.row, anim(FrameCursor::kPulseAnim));
    }
    void page(int by) // 0x2216D0
    {
        const int was = at_.cursor();
        at_.page(by, kRows, kPrizes);
        play_menu_sound(at_.cursor() != was ? kMenuSoundCursor : kMenuSoundRefused);
        frames_.set(at_.row, anim(FrameCursor::kPulseAnim));
    }
    void turn_to(int by) // the next prize, round the ends
    {
        play_menu_sound(kMenuSoundCursor);
        at_.place((at_.cursor() + kPrizes + by) % kPrizes, kRows, kPrizes);
        view(kPrize).play(kSlideSlot, anim(by > 0 ? 398 : 399), false);
        blink(kPrize, 12);
        seen_ = false;
        wait_ = kWait;
    }
    void look()
    {
        seen_ = save_->prize(shown_).has_value();
        if (seen_) prize_.show(*ctx_, shown_);
    }
    void move() override
    {
        slide_.advance();
        frames_.advance();
        view(kPrize).advance(kSlideSlot);
        if (wait_ > 0 && --wait_ == kChange) {
            shown_ = at_.cursor();
            look();
        }
        if (seen_ && state_ == kLook) prize_.frame();
    }
    bool sliding() const override { return slide_.active(); }

    void draw_behind(GameContext& ctx) override
    {
        if (seen_ && state_ == kLook) prize_.draw(ctx);
    }

    void fill(const TextBank& bank) override
    {
        if (state_ == kChoose) fill_list(bank);
        else fill_prize(bank);
    }
    void fill_list(const TextBank& bank) // 0x2C5B00, 0x2C5F40
    {
        for (int r = 0; r <= kRows; ++r) {
            const int n = slide_.entry(at_.top, r, kRows);
            const bool there = n >= 0 && n < kPrizes;
            put(kList, 7 + 2 * r, !there ? std::vector<u16>{} : bank.string(save_->prize(n) ? kPrizeName + static_cast<u32>(n) : kUnknown));
            put(kList, 8 + 2 * r, !there ? std::vector<u16>{} : format_text(bank.string(kNumber), {TextArg::num(n + 1)}), kLabel);
        }
        place_thumb(kList, 2, 3, 5, static_cast<float>(at_.top) - (slide_.active() ? slide_.behind() : 0.0f), kRows, kPrizes);
        const bool still = steady();
        show(kList, kArrows, still);
        show(kList, 0, at_.top > 0);
        show(kList, 1, at_.top + kRows < kPrizes);
        show(kList, kPageUp, still && at_.cursor() > 0);
        show(kList, kPageDown, still && at_.cursor() + 1 < kPrizes);
    }
    void fill_prize(const TextBank& bank) // 0x2C5860
    {
        const std::optional<SaveState::Prize> won = save_->prize(shown_);
        if (won) vanish(kNotWon);
        else appear(kNotWon);
        if (!steady()) return;
        put(kPrize, 7, format_text(bank.string(kPrizeNumber), {TextArg::num(static_cast<int>(kLabel)), TextArg::num(shown_ + 1)}));
        put(kPrize, 6, bank.string(won ? kPrizeName + static_cast<u32>(shown_) : kUnknown));
        put(kPrize, 2, bank.string(kBlank));
        put(kPrize, 3, {});
        put(kPrize, 4, {});
        if (!won) {
            put(kPrize, 4, bank.string(kUnknown));
            put(kPrize, 5, format_text(bank.string(kNoDays), {TextArg::num(static_cast<int>(kLabel))}));
            put(kNotWon, 1, bank.string(kNotWonText));
            return;
        }
        put(kPrize, 5, format_text(bank.string(kDays), {TextArg::num(won->day), TextArg::num(static_cast<int>(kLabel))}));
        if (won->from_race) put(kPrize, 4, bank.string(kRaceName + static_cast<u32>(won->from)), kGold);
        else put(kPrize, 3, bank.string(kNickname + static_cast<u32>(won->from)), kGold);
    }
    std::vector<u16> help(const TextBank&) const override { return {}; }
    u32 hints() const override { return kQuestionHints; }

    GameContext* ctx_ = nullptr;
    PrizeView prize_;
    FrameCursor frames_;
    RowSlide slide_;
    ListPlace at_;
    int shown_ = 0, wait_ = 0;
    bool seen_ = false;
};

} // namespace

std::unique_ptr<FrontEndPage> make_prize_info_page() { return std::make_unique<PrizeInfoPage>(); }

} // namespace txrd2r
