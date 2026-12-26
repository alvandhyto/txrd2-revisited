// DRESS UP SHOP's STICKER TUNE (front-end page 7, docs/specs/dress_up_shop.md §5): the logos of the sponsors with a contract on
// the sixteen places of the current car, and what they pay.
#include "formats/car_db.hpp"
#include "game/car_panels.hpp"
#include "game/car_view.hpp"
#include "game/career.hpp"
#include "game/net_page.hpp"
#include "game/sponsors.hpp"
#include "menu/slide.hpp"

#include <algorithm>
#include <optional>

namespace txrd2r {

namespace {

enum ScreenIndex : std::size_t { kBack, kPlaces, kStickers, kPay };
enum State { kPlace = 0, kSticker = 1, kElsewhere = 2, kRemove = 3 }; // the game's numbers

constexpr int kPlaceCount = 16;
constexpr u32 kLogos = 0x6C; // the record's sixteen
// By place: the logo of the record, and the picture of the car with the place marked.
constexpr u8 kLogoOf[kPlaceCount] = {1, 0, 2, 9, 10, 3, 4, 5, 14, 15, 13, 11, 12, 6, 7, 8};
constexpr u8 kPictureOf[kPlaceCount] = {0, 1, 2, 6, 7, 8, 9, 10, 3, 4, 5, 11, 12, 13, 14, 15};
constexpr int kFirstPlacePicture = 10, kFirstLogoPicture = 5;
constexpr i32 kFirstOfRow = 7, kRowLength = 4, kArrows = 12, kStripHint = 11, kPlaceText = 14, kLeftArrow = 2, kRightArrow = 3;
constexpr u32 kPlaceHelp = 3200, kStickerHelp = 3201, kElsewhereMessage = 3203, kRemoveQuestion = 3204;
constexpr i32 kPictureProperty = 0;
constexpr u32 kPointText = 917, kNumber = 806;
constexpr std::size_t kArrowSlot = 3, kHintSlot = 4;

class SponsorStickersPage final : public NetPage {
public:
    SponsorStickersPage() : NetPage({19557, 19558, 19559}, 19657) {}

private:
    int home() const override { return kDressUpPage; }
    bool timed(int) const override { return true; }

    bool begin(GameContext& ctx, std::string* error) override
    {
        cars_ = CarDatabase::load(ctx.vfs, error);
        tables_ = RaceTables::load(ctx.vfs, error);
        record_ = save_->driven_record();
        owned_ = SponsorBook(*save_).contracts();
        if (!cars_ || !tables_ || record_.size() < kLogos + kPlaceCount || owned_.empty()) return false;
        places_.screen = &view(kPlaces), places_.forward = anim(431), places_.back = anim(432);
        stickers_.screen = &view(kStickers), stickers_.forward = anim(439), stickers_.back = anim(440);
        car_view_.start_view(side());
        return true;
    }

    CarView::View side() const
    {
        const int p = places_.wanted;
        return p < 3 ? CarView::View::Front : p < 8 ? CarView::View::LeftSide : p < 11 ? CarView::View::Rear : CarView::View::RightSide;
    }
    u32 at(int place) const { return kLogos + kLogoOf[place]; }
    int logo(int place) const { return static_cast<std::int8_t>(record_[at(place)]); }
    int count() const { return static_cast<int>(owned_.size()); }
    int chosen() const { return owned_[static_cast<std::size_t>(stickers_.wanted)]; }
    void write(int sticker)
    {
        record_[at(places_.wanted)] = static_cast<u8>(sticker);
        save_->set_driven_record_byte(at(places_.wanted), static_cast<u8>(sticker));
    }
    // What `sticker` would pay on the place, by itself.
    int pay_of(int sticker) const
    {
        if (sticker < 0) return 0;
        std::vector<u8> r = record_;
        std::fill_n(r.begin() + kLogos, kPlaceCount, static_cast<u8>(0xFF));
        r[at(places_.wanted)] = static_cast<u8>(sticker);
        return sponsor_pay(*tables_, r);
    }

    void open(int from) override
    {
        if (from < 0) {
            bring(kBack, 674);
            view(kBack).play(2, anim(675), true);
            run(kPlaces, 7, 430);
            run(kPay, 5, 441);
            appear(kStickers);
        }
        if (state_ == kPlace) {
            if (from < 0 || from == kSticker) {
                run(kPlaces, 5, 429);
                run(kStickers, 5, 435);
            }
            view(kPlaces).play(kArrowSlot, anim(kArrowPulse), true, view(kPlaces).item_by_id(kArrows));
            view(kPlaces).play(kHintSlot, anim(434), true, view(kPlaces).item_by_id(kStripHint));
        } else if (state_ == kSticker) {
            if (from != kElsewhere) run(kStickers, 6, 437);
            view(kStickers).play(kArrowSlot, anim(kArrowPulse), true, view(kStickers).item_by_id(kArrows));
        } else if (state_ == kElsewhere) {
            message_.open(fe_->anims);
        } else {
            answer_ = kYes;
            question_.open(fe_->anims);
        }
    }
    void close(int to) override
    {
        if (state_ == kPlace && to == kSticker) {
            run(kPlaces, 6, 433);
            run(kStickers, 6, 436);
        } else if (state_ == kSticker && to != kElsewhere) {
            run(kStickers, 5, 438);
        }
    }

    bool sliding() const override { return places_.moving() || stickers_.moving(); }
    void handle(MenuCode code) override
    {
        if (code == MenuCode::Confirm) return confirm();
        if (code == MenuCode::Back) {
            play_menu_sound(kMenuSoundBack);
            if (state_ == kRemove) answer_ = kNo;
            else if (state_ == kPlace) leave(kDressUpPage);
            else go(state_ == kElsewhere ? kSticker : kPlace);
            return;
        }
        const int across = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        if (state_ == kPlace && across != 0) {
            play_menu_sound(kMenuSoundCursor);
            places_.go((places_.wanted + across + kPlaceCount) % kPlaceCount, across);
            car_view_.glide_to(side());
        } else if (state_ == kPlace && code == MenuCode::R1 && logo(places_.wanted) >= 0) {
            play_menu_sound(kMenuSoundConfirm);
            go(kRemove);
        } else if (state_ == kSticker && across != 0 && count() >= 2) {
            const int to = stickers_.wanted + across;
            const bool past = to < 0 || to >= count();
            if (past && count() < 3) return play_menu_sound(kMenuSoundRefused); // two don't go round
            play_menu_sound(kMenuSoundCursor);
            stickers_.go((to + count()) % count(), across);
        } else if (state_ == kRemove && (code == MenuCode::Up || code == MenuCode::Down)) {
            const int to = code == MenuCode::Up ? kYes : kNo;
            play_menu_sound(to == answer_ ? kMenuSoundRefused : kMenuSoundCursor);
            answer_ = to;
        }
    }
    void confirm() // 0x36F2E0
    {
        play_menu_sound(kMenuSoundConfirm);
        if (state_ == kPlace) return go(kSticker);
        if (state_ == kElsewhere) return go(kSticker);
        if (state_ == kRemove) {
            if (answer_ == kYes) write(-1);
            return go(kPlace);
        }
        const int sticker = chosen();
        for (int p = 0; p < kPlaceCount; ++p)
            if (p != places_.wanted && logo(p) == sticker) return go(kElsewhere); // each only once
        write(sticker);
        go(kPlace);
    }

    void move() override
    {
        places_.advance();
        stickers_.advance();
        car_view_.turn();
    }

    // The four pictures in a row, the second the one shown; on the way back the fourth comes in from the left.
    void fill_row(std::size_t screen, const Slide& slide, int n, int (*picture)(const SponsorStickersPage&, int))
    {
        for (int j = 0; j < kRowLength; ++j) {
            const int off = j == 3 && slide.moving() && !slide.moving_forward() ? -2 : j - 1;
            set(screen, kFirstOfRow + j, kPictureProperty, picture(*this, ((slide.shown + off) % n + n) % n));
        }
    }
    void fill(const TextBank& bank) override
    {
        fill_row(kPlaces, places_, kPlaceCount, [](const SponsorStickersPage&, int p) { return kPictureOf[p] + kFirstPlacePicture; });
        fill_row(kStickers, stickers_, count(), [](const SponsorStickersPage& p, int i) { return p.owned_[static_cast<std::size_t>(i)] + kFirstLogoPicture; });
        const int here = logo(places_.wanted);
        const bool placing = state_ == kPlace && steady(), picking = state_ == kSticker && steady(), few = count() < 3;
        show(kPlaces, kArrows, placing);
        show(kPlaces, kStripHint, placing && here >= 0);
        std::vector<u16> name = bank.string(kPointText);
        for (const std::vector<u16>& part : {bank.string(kBlank), format_text(bank.string(kNumber), {TextArg::num(places_.wanted + 1)})}) name.insert(name.end(), part.begin(), part.end());
        put(kPlaces, kPlaceText, std::move(name));

        show(kStickers, 0, here >= 0);
        if (here >= 0) set(kStickers, 0, kPictureProperty, here + kFirstLogoPicture);
        show(kStickers, kArrows, picking);
        show(kStickers, kLeftArrow, picking && (!few || stickers_.wanted > 0));
        show(kStickers, kRightArrow, picking && (!few || stickers_.wanted < count() - 1));
        show(kStickers, kFirstOfRow, !few || stickers_.shown > 0);
        show(kStickers, kFirstOfRow + 2, !few || stickers_.shown + 1 < count());
        show(kStickers, kFirstOfRow + 3, !few);

        const int total = sponsor_pay(*tables_, record_), old = pay_of(here), with = state_ == kSticker ? pay_of(chosen()) : old;
        put(kPay, 0, cp_text(bank, static_cast<u32>(total - old + with), 0, 4));
        put(kPay, 1, cp_text(bank, static_cast<u32>(with), 0, 4));
    }
    void draw_behind(GameContext& ctx) override
    {
        const SaveState::GarageCar g = SaveState::record_car(record_);
        car_view_.show(ctx, *cars_, g.car, g.colour, car_tuning(record_));
        car_view_.draw(ctx, 0, 0, 640, 448);
    }
    std::vector<u16> words(const TextBank& bank) const override
    {
        return state_ == kRemove ? format_text(bank.string(kRemoveQuestion), {TextArg::num(places_.wanted + 1)}) : bank.string(kElsewhereMessage);
    }
    std::vector<u16> help(const TextBank& bank) const override { return bank.string(state_ == kPlace ? kPlaceHelp : state_ == kSticker ? kStickerHelp : kBlank); }
    u32 hints() const override { return kQuestionHints; }

    std::optional<CarDatabase> cars_;
    std::optional<RaceTables> tables_;
    std::vector<u8> record_; // the car's
    std::vector<int> owned_; // the sponsors with a contract
    Slide places_, stickers_;
    CarView car_view_{"sponsor-stickers", kDressUpStudioEntry};
};

} // namespace

std::unique_ptr<FrontEndPage> make_sponsor_stickers_page() { return std::make_unique<SponsorStickersPage>(); }

} // namespace txrd2r
