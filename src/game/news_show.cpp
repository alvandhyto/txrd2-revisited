#include "game/news_show.hpp"

#include "audio/menu_sound.hpp"
#include "base/c_random.hpp"
#include "base/log.hpp"
#include "formats/car_db.hpp"
#include "formats/text.hpp"
#include "game/front_end.hpp"
#include "game/parts.hpp"
#include "game/race_calendar.hpp"
#include "menu/text_draw.hpp"

#include <algorithm>

namespace txrd2r {

namespace {

constexpr int kFirstScreen = 87, kLastScreen = 104;
constexpr u32 kFirstEntry = 19537; // of screen number 0
constexpr i32 kPictureProperty = 0;
constexpr int kNewsSound = 7;

// The adverts: the band behind, the texts and the pictures on them
struct Advert {
    int band, texts, pictures;
    PriceMode price;
    bool with_parts;
};
constexpr int kCarKinds = 8, kRaceRanks = 3;
constexpr std::array<std::optional<Advert>, kCarKinds> kAdverts{{
    std::nullopt,
    Advert{87, 90, 93, PriceMode::Used, false},
    Advert{89, 92, 95, PriceMode::UsedLess, true},
    Advert{87, 90, 93, PriceMode::UsedLess, false},
    Advert{87, 90, 93, PriceMode::Used, true},
    Advert{87, 90, 93, PriceMode::Used, false},
    std::nullopt,
    Advert{88, 91, 94, PriceMode::Used, false},
}};
constexpr i32 kDigits = 11, kThousandsComma = 9, kMakerText = 13, kNameText = 14, kModelText = 15;
constexpr int kDigitPictures = 4, kSloganPictures = 5;
constexpr std::size_t kPriceDigits = 6; // and three zeros after them
constexpr u32 kModelPalette = 4;

// The races' screens, back to front, and those whose picture goes with the race
struct Banner {
    std::array<int, 5> screens;
    std::array<int, 3> pictures; // 0: none
    u32 name, line;              // the first race's strings
};
constexpr int kRaceTexts = 97;
constexpr std::array<Banner, 2> kBanners{{{{100, 97, 101, 102, 104}, {101, 104, 0}, 646, 3826}, {{96, 97, 98, 99, 103}, {98, 99, 103}, 636, 3856}}};
constexpr i32 kPrizeMark = 12;
constexpr u32 kCourseLabel = 1027, kLabelPalette = 1, kNone = 881, kStickerName = 2502, kCpPalette = 4;
constexpr std::array<u32, 21> kCourseName{735, 743, 734, 738, 744, 737, 746, 736, 740, 739, 745, 754, 747, 748, 749, 750, 752, 753, 751, 741, 742};

} // namespace

std::vector<SaveState::Event> NewsShow::to_show(const std::vector<SaveState::Event>& events)
{
    std::vector<SaveState::Event> v;
    const auto take = [&](u8 type, int kinds) {
        for (int kind = 0; kind < kinds; ++kind)
            std::ranges::copy_if(events, std::back_inserter(v), [&](const SaveState::Event& e) { return e.type == type && e.first == kind && e.second; });
    };
    take(SaveState::kEventUsedCar, kCarKinds);
    take(SaveState::kEventRace, kRaceRanks);
    return v;
}

int NewsShow::banner(int race)
{
    constexpr std::array kWithOwn{1, 2, 4, 6, 8, 10, 12, 13, 15, 16, 18, 19, 21, 22, 24, 25, 27, 28, 29};
    const auto it = std::ranges::find(kWithOwn, race);
    return it == kWithOwn.end() ? 0 : static_cast<int>(it - kWithOwn.begin());
}

void NewsShow::start(GameContext& ctx, const SaveState& save, const CarDatabase* cars)
{
    save_ = &save;
    cars_ = cars;
    at_ = 0;
    seed_ = static_cast<u32>(ctx.frame);
    events_ = to_show(save.events());
    if (events_.empty()) return;
    std::string error;
    tables_ = RaceTables::load(ctx.vfs, &error);
    prices_ = PartPrices::load(ctx.vfs, &error);
    paints_ = PaintTable::load(ctx.vfs, &error);
    for (int n = kFirstScreen; n <= kLastScreen && tables_ && prices_; ++n) {
        auto v = ScreenView::load(ctx.vfs, kFirstEntry + static_cast<u32>(n), &error);
        if (!v) break;
        screens_.insert_or_assign(n, std::move(*v));
    }
    if (screens_.size() != static_cast<std::size_t>(kLastScreen - kFirstScreen + 1)) {
        TXRD2R_LOG_ERROR("the news show: %s", error.c_str());
        events_.clear();
        return;
    }
    hud_.load(ctx.vfs);
    // ours: nothing to look at for a car that is gone or a race there isn't
    std::erase_if(events_, [&](const SaveState::Event& e) {
        if (e.type == SaveState::kEventRace) return *e.first == 0 || !tables_->race(*e.first, *e.second);
        const std::vector<u8> r = save.used_record(*e.second);
        return !kAdverts[static_cast<std::size_t>(*e.first)] || r.empty() || !cars_ || !cars_->car(SaveState::record_car(r).car);
    });
    if (showing()) show();
}

bool NewsShow::next()
{
    ++at_;
    if (!showing()) return false;
    show();
    return true;
}

void NewsShow::picture(int number, i32 item, int picture)
{
    screen(number).set_property(screen(number).item_by_id(item), kPictureProperty, static_cast<float>(picture));
}

void NewsShow::show()
{
    play_menu_sound(kNewsSound);
    const SaveState::Event& e = events_[at_];
    if (e.type == SaveState::kEventRace) show_race(e);
    else show_car(e);
}

void NewsShow::show_car(const SaveState::Event& e)
{
    const Advert& a = *kAdverts[static_cast<std::size_t>(*e.first)];
    shown_ = {a.band, a.texts, a.pictures};
    const int car = next_random(seed_) % kSloganPictures, slogan = next_random(seed_) % kSloganPictures;
    view_.start_view(CarView::View::Showroom);
    picture(a.pictures, 0, car);
    picture(a.pictures, 1, slogan + kSloganPictures);
    show_price(screen(a.texts), car_price(*cars_, *prices_, save_->used_record(*e.second), a.price, a.with_parts));
}

void NewsShow::show_price(ScreenView& v, u32 thousands)
{
    const std::vector<std::size_t> digits = v.children(v.item_by_id(kDigits));
    for (std::size_t i = 0; i < digits.size(); ++i) {
        const bool zero = i >= kPriceDigits;
        u32 left = thousands;
        for (std::size_t k = i + 1; k < kPriceDigits; ++k) left /= 10;
        v.set_visible(digits[i], zero || left > 0);
        v.set_property(digits[i], kPictureProperty, static_cast<float>(kDigitPictures + (zero ? 0 : static_cast<int>(left % 10))));
    }
    v.set_visible(v.item_by_id(kThousandsComma), thousands >= 1000);
}

void NewsShow::show_race(const SaveState::Event& e)
{
    const bool third = *e.first == 2;
    const Banner& b = kBanners[third ? 1 : 0];
    shown_.assign(b.screens.begin(), b.screens.end());
    for (const int n : b.pictures)
        if (n != 0) picture(n, 0, third ? *e.second : banner(*e.second));
    if (third) picture(kRaceTexts, kPrizeMark, tables_->race(2, *e.second)->reward_kind == 3 ? 1 : 2);
}

void NewsShow::frame(GameContext& ctx, const TextBank& bank)
{
    if (!showing()) return;
    hud_.set(*save_, &bank);
    const SaveState::Event& e = events_[at_];
    if (e.type != SaveState::kEventRace) {
        ScreenView& v = screen(shown_[1]);
        const std::vector<u8> record = save_->used_record(*e.second);
        const SaveState::GarageCar car = SaveState::record_car(record);
        const int id = car.car;
        view_.show(ctx, *cars_, id, car.colour, car_tuning(record));
        view_.turn();
        v.set_text(v.item_by_id(kMakerText), bank.string(cars_->car(id)->maker));
        v.set_text(v.item_by_id(kNameText), bank.string(kCarNameFirstString + static_cast<u32>(id)));
        v.set_text(v.item_by_id(kModelText), bank.string(kCarModelFirstString + static_cast<u32>(id)), kModelPalette);
        return;
    }
    const Banner& b = kBanners[*e.first == 2 ? 1 : 0];
    const RaceEntry& race = *tables_->race(*e.first, *e.second);
    ScreenView& v = screen(kRaceTexts);
    const auto put = [&](i32 item, std::vector<u16> t, u32 palette = 0) { v.set_text(v.item_by_id(item), std::move(t), palette); };
    put(0, bank.string(b.name + static_cast<u32>(*e.second)));
    put(1, bank.string(b.line + static_cast<u32>(*e.second)));
    put(2, bank.string(kCourseLabel), kLabelPalette);
    put(3, bank.string(kCourseName[static_cast<std::size_t>(std::clamp(race.course, 0, 20))]));
    put(4, cp_text(bank, static_cast<u32>(race.prizes[0]), 0, kCpPalette));
    const u32 reward = static_cast<u32>(race.reward);
    put(5, bank.string(race.reward_kind == 1 ? kStickerName + reward : kNone));
    put(6, race.reward_kind == 2   ? part_words(bank, paints_ ? &*paints_ : nullptr, race.reward)
           : race.reward_kind == 3 ? bank.string(kCarNameFirstString + reward)
                                   : bank.string(kNone));
}

void NewsShow::draw(GameContext& ctx, TextRenderer* text)
{
    const bool car = events_[at_].type == SaveState::kEventUsedCar;
    for (const int n : shown_) {
        screens_.at(n).draw(ctx.renderer, text);
        if (car && n == shown_.front()) view_.draw(ctx, 0, 0, 640, 448); // between the band and the words, by their depths
    }
    hud_.draw(ctx.renderer, text);
}

} // namespace txrd2r
