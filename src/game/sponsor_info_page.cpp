// SPONSOR INFO (front-end page 40): the player's contracts, and ending one (docs/specs/sponsors.md §6).
#include "formats/race_table.hpp"
#include "game/net_page.hpp"
#include "game/sponsors.hpp"
#include "menu/slide.hpp"

#include <optional>

namespace txrd2r {

namespace {

enum ScreenIndex : std::size_t { kBack, kLogos, kPlate };
enum State { kList = 0, kAsk = 1, kEnded = 2, kNobody = 3 };
constexpr u32 kSponsorName = 2257, kNumberOfSponsors = 3876, kFunds = 3877, kOutOf = 3878;
constexpr u32 kEndedText = 3687, kAskText = 3688, kListHelp = 3689, kNobodyText = 3690;
constexpr u32 kFigures = 3;
constexpr i32 kArrows = 21, kEndHint = 25, kSign = 26;
constexpr int kGoesRound = 3; // with fewer the list stops at its ends

class SponsorInfoPage final : public NetPage {
public:
    SponsorInfoPage() : NetPage({19455, 19552}, 19453) {}

private:
    bool begin(GameContext& ctx, std::string* error) override
    {
        tables_ = RaceTables::load(ctx.vfs, error);
        if (!tables_) return false;
        contracts_ = SponsorBook(*save_).contracts();
        names_ = {&view(kPlate), anim(282), anim(283)};
        logos_ = {&view(kLogos), anim(286), anim(287)};
        state_ = contracts_.empty() ? kNobody : kList;
        appear(kBack);
        return true;
    }
    int count() const { return static_cast<int>(contracts_.size()); }
    int at(int n) const { return contracts_[static_cast<std::size_t>((n % count() + count()) % count())]; }

    void open(int from) override
    {
        switch (state_) {
        case kList: // 0x2F6620
            show(kPlate, kEndHint, true);
            set(kPlate, kSign, 0, 0);
            blink(kPlate, kArrows);
            if (from == kAsk) return;
            names_.place(cursor_);
            logos_.place(cursor_);
            if (from < 0) bring(kBack, 279);
            bring(kLogos, 284);
            bring(kPlate, 417);
            return;
        case kAsk:
            question_.open(fe_->anims);
            show(kPlate, kEndHint, false);
            return;
        case kEnded:
            message_.open(fe_->anims);
            set(kPlate, kSign, 0, 1);
            return;
        default: message_.open(fe_->anims); return;
        }
    }
    void close(int to) override
    {
        if (state_ != kEnded || to < 0) return;
        take(kLogos, 285);
        take(kPlate, 418);
    }
    void left(int) override // 0x2F5520
    {
        if (state_ != kEnded) return;
        SponsorBook book(*save_);
        book.cancel(contracts_[static_cast<std::size_t>(cursor_)], *tables_);
        contracts_ = book.contracts();
        cursor_ = std::max(std::min(cursor_, count() - 1), 0);
    }

    void handle(MenuCode code) override
    {
        if (code == MenuCode::Confirm || code == MenuCode::Back) {
            const bool ok = code == MenuCode::Confirm;
            play_menu_sound(ok ? kMenuSoundConfirm : kMenuSoundBack);
            switch (state_) {
            case kList: return ok ? go(kAsk) : leave(kGaragePage);
            case kAsk:
                if (ok) go(answer_ == kYes ? kEnded : kList);
                else answer_ = kNo;
                return;
            case kEnded: return go(count() < 2 ? kNobody : kList);
            default: return leave(kGaragePage);
            }
        }
        if (state_ == kAsk && (code == MenuCode::Up || code == MenuCode::Down)) {
            answer_ = 1 - answer_;
            play_menu_sound(kMenuSoundCursor);
        } else if (state_ == kList && (code == MenuCode::Left || code == MenuCode::Right) && count() > 1) {
            const int step = code == MenuCode::Right ? 1 : -1, next = cursor_ + step;
            if ((next < 0 || next >= count()) && count() < kGoesRound) return play_menu_sound(kMenuSoundRefused);
            play_menu_sound(kMenuSoundCursor);
            cursor_ = (next + count()) % count();
            names_.go(cursor_, step);
            logos_.go(cursor_, step);
            blink(kPlate, kArrows);
        }
    }
    void move() override
    {
        names_.advance();
        logos_.advance();
    }
    bool sliding() const override { return names_.moving() || logos_.moving(); }

    void fill(const TextBank& bank) override
    {
        if (contracts_.empty()) return;
        const auto name = [&](int n) { return bank.string(kSponsorName + static_cast<u32>(at(n))); };
        const int there = names_.shown;
        put(kPlate, 2, name(there));
        put(kPlate, 3, name(names_.wanted));
        put(kPlate, 4, bank.string(kFunds), 1);
        put(kPlate, 5, cp_text(bank, static_cast<u32>(tables_->sponsors[static_cast<std::size_t>(at(there))].funds), kFigures, 4));
        put(kPlate, 6, format_text(bank.string(kOutOf), {TextArg::num(count()), TextArg::num(SponsorBook::kMostContracts)}), kFigures);
        put(kPlate, 7, bank.string(kNumberOfSponsors), 1);

        const bool round = count() >= kGoesRound;
        show(kPlate, kArrows, state_ == kList && steady());
        show(kPlate, 1, round || cursor_ > 0);
        show(kPlate, 0, round || cursor_ + 1 < count());
        const int shown = logos_.shown;
        show(kLogos, 0, round || shown > 0);
        show(kLogos, 2, round || shown + 1 < count());
        show(kLogos, 3, round);
        for (int i = 0; i < 3; ++i) set(kLogos, i, 0, at(shown + i - 1));
        if (logos_.moving()) set(kLogos, 3, 0, at(logos_.moving_forward() ? shown + 2 : shown - 2));
    }
    std::vector<u16> words(const TextBank& bank) const override
    {
        return bank.string(state_ == kAsk ? kAskText : state_ == kEnded ? kEndedText : kNobodyText);
    }
    std::vector<u16> help(const TextBank& bank) const override { return bank.string(state_ == kList ? kListHelp : kBlank); }
    u32 hints() const override { return kQuestionHints; }

    std::optional<RaceTables> tables_;
    std::vector<int> contracts_;
    Slide names_, logos_;
    int cursor_ = 0;
};

} // namespace

std::unique_ptr<FrontEndPage> make_sponsor_info_page() { return std::make_unique<SponsorInfoPage>(); }

} // namespace txrd2r
