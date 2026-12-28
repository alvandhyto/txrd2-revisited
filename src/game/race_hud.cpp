#include "game/race_hud.hpp"

#include "audio/menu_sound.hpp"
#include "formats/car_db.hpp"
#include "formats/text.hpp"
#include "game/car_setup.hpp"
#include "menu/metric_pictures.hpp"
#include "menu/text_draw.hpp"
#include "menu/touch_pictures.hpp"
#include "render/renderer2d.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <cstdlib>
#include <numeric>

namespace txrd2r {

namespace {

constexpr u32 kMetersEntry = 19077, kStartEntry = 19078, kReverseEntry = 19079, kDriftEntry = 19083, kEndEntry = 19107, kClearedEntry = 19110,
              kAnimsEntry = 19183;
constexpr u32 kSpeedDials = 19187, kRevDials = 19195, kLowRevDials = 19207, kBoostDial = 19185;

// Properties of a screen's item (docs/formats/anim.md §3)
constexpr i32 kPicture = 0, kX = 2, kY = 3, kOriginX = 10, kScaleX = 12, kScaleY = 13, kRotation = 14, kOpacity = 15, kPalette = 23;

// Item ids of the meters: the view from the driver's seat, then the one from behind
constexpr std::array<i32, 2> kMission{4, 13}, kUnits{7, 16}, kGear{8, 17}, kSideBrake{9, 18}, kRevsNeedle{23, 25}, kBoostNeedle{21, 24};
constexpr i32 kSpeedNeedle = 22;
constexpr std::array<i32, 3> kDriversGroups{35, 31, 33}, kBehindGroups{36, 32, 34};
constexpr i32 kMirrorGroup = 30, kBarFrame = 39;
constexpr float kFullBar = 13;
constexpr int kFade = 20, kBeforeDark = 6, kBeforeAgain = 70; // frames
constexpr std::size_t kEndAnim = 27;       // of CONCLUDE and the like, which a run by oneself doesn't show
constexpr int part_dark(int frames) { return std::clamp(frames * 128 / kFade, 0, 128); }

// The course bar, from the start at the bottom to the goal
constexpr i32 kRivalMark = 40, kOwnMark = 41, kBetween = 42, kBehindBoth = 43, kCourseBar = 44;
constexpr float kBarFoot = 408, kBarLength = 195, kBarFill = 12, kMarkUp = 3; // px; the fill in pictures
constexpr std::size_t kReverseAnim = 25;
constexpr int kReverseBeat = 40; // frames from one sound to the next

constexpr float kKmhPerMile = 1.6093423f; // 0x3FCDFEFC
constexpr float kMetresPerYard = 0.9144f;

constexpr std::array<float, 4> kTopSpeeds{180, 210, 230, 250};      // mph
constexpr std::array<float, 5> kTopRevs{7500, 8000, 9000, 10000, 11000}; // by three red ranges each

constexpr int kSpiritKind = 0;            // against a rival, until one's spirit is gone
constexpr int kWantedKind = 6;            // every bend asks for points of its own
constexpr int kClockKind = 2;
constexpr int kDriftKind = 8;             // over a way through the posts, for points
constexpr int kDamageKind = 5;            // of the races in which walls cost life
constexpr float kLifeBar = 68.0f / 12000; // how wide a unit of life is
constexpr float kSpiritBar = 34.0f / 12000;
constexpr u32 kFirstTitle = 1004, kSecondTitle = 1060, kNickname = 1116; // strings of a race's own bank
// What the panels of the RECORD CHALLENGE tell at a gate
constexpr i32 kBonusSign = 69;
constexpr int kToldFor = 60, kMostHits = 999; // frames
constexpr i32 told_group(int kind) { return kind == kClockKind ? 58 : 44; }
constexpr int kGoodBend = 1000;
constexpr int kMostPoints = 999999, kMostInBend = 99999, kLongest = 99 * 60000 + 59999; // thousandths: 99'59"999

} // namespace

// The panels of table 0x3D7860, by the kind of race: the ids of their items, -1 for none. A digit is the picture of 0 and on.
struct RaceHud::Panel {
    u32 entry;
    i32 drive, wheels;          // the item, and its picture for four driven wheels
    i32 name, maker, model;     // texts
    i32 limit, time, digits;    // first of seven digits each
    i32 total, wanted, big;     // points, the units' digit; the picture of 0
    i32 level;                  // two digits, or the bends that are left
};

const RaceHud::Panel& RaceHud::panel_of(const Setup& setup)
{
    static constexpr Panel kOneself{19097, 3, 11, 0, 1, 2, -1, -1, 0, -1, -1, 0, -1};
    static constexpr Panel kBends{19084, -1, 0, -1, -1, -1, 6, 15, 13, 35, 5, 2, 28};
    static constexpr Panel kWanted{19085, -1, 0, -1, -1, -1, -1, -1, 14, -1, 5, 3, 7};
    static constexpr Panel kClock{19088, 26, 12, 20, 21, 22, 0, 7, 0, -1, -1, 0, -1};
    static constexpr Panel kDamage{19089, -1, 0, -1, -1, -1, 4, 17, 1, -1, -1, 0, -1};
    static constexpr Panel kGymkhana{19091, 30, 15, 23, 24, 25, 3, 10, 1, -1, -1, 0, 1};
    static constexpr Panel kDrift{19090, -1, 0, -1, -1, -1, 6, 16, 13, 36, 5, 0, 14};
    static constexpr Panel kSpirits{19087, -1, 0, -1, -1, -1, -1, 20, 17, -1, -1, 0, -1};
    static constexpr Panel kDuel{19086, -1, 0, -1, -1, -1, -1, 7, 15, -1, -1, 0, -1};
    static constexpr Panel kRecordBends{19092, -1, 0, -1, -1, -1, -1, 26, 12, 43, 23, 0, 36};
    static constexpr Panel kRecordClock{19093, 67, 36, 61, 59, 60, 25, 32, 0, -1, -1, 0, -1};
    static constexpr Panel kPracticeBends{19095, -1, 0, -1, -1, -1, -1, 1, 11, 18, -1, 0, 11};
    static constexpr Panel kPracticeClock{19096, 15, 12, 10, 11, 12, -1, 0, 0, -1, -1, 0, -1};
    if (setup.practice) return setup.kind == 1 ? kPracticeBends : kPracticeClock;
    if (setup.attack && setup.kind == 1) return kRecordBends;
    if (setup.attack && setup.kind == kClockKind) return kRecordClock;
    switch (setup.kind) {
    case kSpiritKind: return kSpirits;
    case 1: return kBends;
    case 2: return kClock;
    case 3:
    case 4: return kDuel;
    case kDamageKind: return kDamage;
    case 7: return kGymkhana;
    case 8: return kDrift;
    case kWantedKind: return setup.versus ? kBends : kWanted; // between two players with the clock: the first at the goal wins
    default: return kOneself;
    }
}

// 0x1DB400 counts, 0x1EFCB0 shows.
void DriftBoard::frame(const RaceTally& t, const AnimBank& anims, bool early, Hold hold, int voice, std::optional<int> goal)
{
    before_ = marks_;
    const bool judged = !t.in_section && !t.spoilt;
    mark(kInBend, t.in_section);
    mark(kRising, t.in_section && t.section_score > points_);
    if (t.in_section) falling_ = false;
    mark(kSpoilt, t.spoilt);
    if (!judged) {
        mark(kDone | kWorth | kCombo, false);
    } else {
        mark(kDone, true);
        if (t.section_score >= 100) {
            mark(kWorth, true);
            if (t.streak >= 2) mark(kCombo, true);
        }
    }
    if (!falling_) points_ = std::min(t.section_score, kMostInBend);
    else if (hold == Hold::Over) points_ = 0;
    else if (hold == Hold::None) points_ = std::max(points_ - 20, 0);
    total_ = std::clamp(t.score - (falling_ || judged ? points_ : 0), 0, kMostPoints);

    write();
    const auto picture = [&](i32 id, int n) { screen_.set_property(screen_.item_by_id(id), kPicture, static_cast<float>(n)); };
    const auto begins = [&](u32 bit) { return (marks_ & bit) != 0 && (before_ & bit) == 0; };
    // An animation ends with what it stands for.
    const auto ends = [&](u32 bit, std::size_t slot, std::size_t anim) {
        if ((marks_ & bit) != 0 || (before_ & bit) == 0) return;
        screen_.finish(anims.get(anim));
        screen_.stop(slot);
    };
    if (hold == Hold::GivenUp) return;

    if (begins(kInBend)) {
        screen_.play(kActionSlot, anims.get(6), false);
        play_system_sound(14, static_cast<u8>(kMenuSoundNote + voice));
    }
    screen_.advance(kActionSlot);
    ends(kInBend, kActionSlot, 6);
    if (begins(kRising)) screen_.play(kPointsSlot, anims.get(4), true);
    screen_.advance(kPointsSlot);
    ends(kRising, kPointsSlot, 4);
    if (begins(kSpoilt)) {
        screen_.play(kSpoiltSlot, anims.get(9), false);
        picture(11, 18); // STOP JUDGMENT!
        play_system_sound(13);
    }
    screen_.advance(kSpoiltSlot);
    ends(kSpoilt, kSpoiltSlot, 9);

    if (begins(kDone)) {
        screen_.play(kDoneSlot, anims.get(5), false);
        if (early) screen_.finish(anims.get(5)), screen_.stop(kDoneSlot);
        if ((marks_ & kWorth) != 0) {
            const int word = points_ <= 1000 ? 4 : points_ <= 2500 ? 3 : points_ <= 4000 ? 2 : points_ <= 7500 ? 5 : 6;
            picture(2, word); // NOVICE FIGHTER! to UNCROWNED MONARCH!
            picture(3, word);
            screen_.play(kWorthSlot, anims.get(7), false);
            if (goal ? points_ > 0 && points_ >= *goal : points_ >= kGoodBend) play_system_sound(10);
        }
        if ((marks_ & kCombo) != 0) {
            screen_.play(kComboSlot, anims.get(8), false);
            const int hundreds = t.streak == 2 ? 10 : t.streak == 3 ? 15 : t.streak == 4 ? 20 : 30;
            const auto digit = [](int n) { return n == 5 ? 15 : 11 + n; };
            picture(4, 9); // COMBO BONUS
            picture(10, 10);
            picture(5, digit(hundreds / 10));
            picture(6, digit(hundreds % 10));
            picture(7, digit(0));
            picture(8, digit(0));
        }
    }
    if ((marks_ & kDone) != 0) {
        if (!screen_.advance(kDoneSlot)) falling_ = true;
        const bool worth = (marks_ & kWorth) != 0 && screen_.advance(kWorthSlot);
        if (!worth && (marks_ & kCombo) != 0) screen_.advance(kComboSlot);
    }
    ends(kDone, kDoneSlot, 5);
    ends(kWorth, kWorthSlot, 7);
    ends(kCombo, kComboSlot, 8);
}

void DriftBoard::write()
{
    int rest = points_;
    for (i32 id = 16; id >= 12; --id, rest /= 10) {
        const std::size_t item = screen_.item_by_id(id);
        screen_.set_property(item, kPicture, static_cast<float>(19 + rest % 10));
        screen_.set_property(item, kOpacity, rest > 0 || id == 16 ? 1.0f : 0.0f);
    }
}

void Needle::follow(float value)
{
    const float wanted = start + (end - start) * (value - least) / (most - least);
    angle = std::clamp(wanted, angle - step, angle + step);
    angle = std::clamp(angle, start, end);
}

Countdown::Beep Countdown::frame(ScreenView& screen)
{
    shown_ = false;
    if (!going_) return Beep::None;
    const int left = kFrames + 1 - frame_;
    ++frame_;
    if (left >= kFrames) return Beep::None;

    Beep beep = Beep::None;
    if (left > 0 && left < 180) {
        if ((left + 1) % 60 == 0) beep = Beep::Second;
        if (left == 1) beep = Beep::Go;
        float part = static_cast<float>(left % 60) * 0.16667f; // 0x3E2AAB8A: tenths of a second
        for (const i32 id : {1, 2, 3}) {
            const int digit = static_cast<int>(part);
            screen.set_property(screen.item_by_id(id), kPicture, static_cast<float>(digit + 6));
            part = 10 * (part - static_cast<float>(digit));
        }
    }
    shown_ = screen.advance(0);
    going_ = shown_;
    return beep;
}

RaceHud::RaceHud(ScreenView meters, ScreenView countdown, ScreenView panel, ScreenView end, ScreenView reverse, CornerArrows arrows,
                 const Panel& layout, AnimBank anims)
    : meters_(std::move(meters)), start_(std::move(countdown)), panel_(std::move(panel)), end_(std::move(end)), reverse_(std::move(reverse)),
      arrows_(std::move(arrows)), layout_(&layout), anims_(std::move(anims))
{
}

std::optional<RaceHud> RaceHud::load(const Vfs& vfs, const Setup& setup, std::string* error)
{
    auto meters = ScreenView::load(vfs, kMetersEntry, error);
    auto start = ScreenView::load(vfs, kStartEntry, error);
    auto panel = ScreenView::load(vfs, panel_of(setup).entry, error);
    auto end = ScreenView::load(vfs, kEndEntry, error);
    auto reverse = ScreenView::load(vfs, kReverseEntry, error);
    auto arrows = CornerArrows::load(vfs, error);
    const auto bytes = vfs.load(kAnimsEntry, error);
    if (!meters || !start || !panel || !end || !reverse || !arrows || !bytes) return std::nullopt;
    auto anims = AnimBank::decode(*bytes, error);
    if (!anims) return std::nullopt;
    RaceHud hud(std::move(*meters), std::move(*start), std::move(*panel), std::move(*end), std::move(*reverse), std::move(*arrows),
                panel_of(setup), std::move(*anims));
    hud.kind_ = setup.kind;
    hud.voice_ = setup.voice;
    hud.titles_ = setup.titles;
    hud.driver_ = setup.driver;
    const Panel& layout = *hud.layout_;
    hud.versus_ = setup.versus;
    hud.sample_ = setup.sample;
    hud.players_ = setup.players;
    hud.attack_ = setup.attack;
    hud.best_ = setup.best;
    if (hud.tells_gates()) {
        hud.panel_.set_visible(hud.panel_.item_by_id(told_group(setup.kind)), false);
        if (setup.kind == kClockKind) hud.panel_.set_visible(hud.panel_.item_by_id(kBonusSign), false); // of a loss below nothing
    }
    if (setup.kind == 1 || setup.kind == kWantedKind) {
        auto drift = ScreenView::load(vfs, kDriftEntry, error);
        if (!drift) return std::nullopt;
        for (const std::size_t anim : {6, 7, 8, 9}) drift->finish(hud.anims_.get(anim)); // nothing to tell yet
        hud.drift_.emplace(std::move(*drift));
    }
    if (setup.kind == kWantedKind && !setup.versus) {
        hud.cleared_ = ScreenView::load(vfs, kClearedEntry, error);
        if (!hud.cleared_) return std::nullopt;
    }

    if (setup.versus && layout.limit >= 0) { // no limit between two players: neither its digits nor the points between them
        const i32 points = setup.kind == kClockKind ? 14 : setup.kind == kDamageKind ? 11 : 22;
        for (i32 i = 0; i < 7; ++i) hud.panel_.set_visible(hud.panel_.item_by_id(layout.limit + i), false);
        for (i32 i = 0; i < 6; ++i)
            if (const std::size_t item = hud.panel_.item_by_id(points + i); hud.panel_.property(item, kY) < 20) hud.panel_.set_visible(item, false);
    }

    // The dials, by the engine's level (0x1FF2F0)
    const CarSpec::Engine& engine = *fit_parts(*setup.car, *setup.record).engine;
    const u32 speeds = std::clamp<u32>(engine.speed_dial, 1, 4) - 1, revs = std::min<u32>(engine.rev_dial, 14);
    const u32 night = setup.night ? 1 : 0;
    hud.speed_dial_ = kSpeedDials + speeds + 4 * night;
    hud.revs_dial_ = (revs < 3 ? kLowRevDials + revs : kRevDials + revs - 3) + 15 * night;
    hud.speed_ = {-181, 40, 5, 0, setup.metric ? kMetricTopSpeeds[speeds] : kTopSpeeds[speeds]};
    hud.metric_ = setup.metric;
    hud.revs_ = {-114, 127, 10, 0, kTopRevs[revs / 3]};
    hud.boost_ = {-180, 90, 10, -1, 2};
    if (setup.car->aspiration != 0 || (*setup.record)[0x11] == 1)
        hud.boost_dial_ = kBoostDial + night;
    else
        for (const i32 id : {10, 21, 27, 19, 24, 29}) hud.show(id, false);

    for (const i32 id : kMission) hud.picture(hud.meters_, id, setup.automatic ? 19 : 20);
    hud.one_gear_ = setup.car->gears == 1;
    hud.with_meters_ = setup.meters;
    hud.with_bars_ = setup.caution_bars;
    hud.with_mirror_ = setup.mirror;
    hud.with_course_bar_ = setup.course_bar;
    hud.with_arrows_ = setup.arrows;
    hud.rival_ = setup.rival;
    for (const i32 id : {kCourseBar, kOwnMark, kBehindBoth}) hud.show(id, setup.course_bar);
    for (const i32 id : {kRivalMark, kBetween}) hud.show(id, setup.course_bar && setup.rival);
    for (const i32 id : {static_cast<i32>(37), static_cast<i32>(38), kBarFrame}) hud.show(id, setup.caution_bars);

    // RUN FOR TRIAL, CATEGORY RACE READY or PREPARE FOR STRUGGLE (0x1FA470), and the car's name with its driven wheels
    // (0x1F4950, 0x1F9D30)
    const bool category = setup.kind == 1 || setup.kind == 2 || setup.kind == 7 || setup.kind == 8;
    const std::array<int, 3> words = setup.kind < 0 ? std::array{30, 18, 31} : setup.practice ? std::array{20, 21, 22}
                                       : setup.attack ? std::array{27, 18, setup.kind == 1 ? 28 : setup.kind == kClockKind ? 29 : 32}
                                       : category ? std::array{23, 24, 22} : std::array{17, 18, 19};
    for (std::size_t i = 0; i < words.size(); ++i) hud.picture(hud.start_, static_cast<i32>(9 + i), words[i]);
    constexpr int kGaraiyaElectric = 182, kFourWheels = 4;
    const int wheels = setup.car->drive != kFourWheels ? 2 + setup.car->drive : setup.car_id == kGaraiyaElectric ? 1 : 0;
    if (layout.drive >= 0) hud.picture(hud.panel_, layout.drive, layout.wheels + wheels);
    if (setup.kind == 7 || setup.kind == 8) // LEVEL
        for (int i = 0; i < 2; ++i) hud.picture(hud.panel_, layout.level + i, layout.digits + (i ? (setup.level + 1) % 10 : (setup.level + 1) / 10));
    hud.name_ = kCarNameFirstString + static_cast<u32>(setup.car_id);
    hud.model_ = kCarModelFirstString + static_cast<u32>(setup.car_id);
    hud.maker_ = setup.car->maker;
    hud.lean_out();
    return hud;
}

void RaceHud::picture(ScreenView& screen, i32 id, int picture) { screen.set_property(screen.item_by_id(id), kPicture, static_cast<float>(picture)); }
void RaceHud::palette(i32 id, int palette) { meters_.set_property(meters_.item_by_id(id), kPalette, static_cast<float>(palette)); }
void RaceHud::show(i32 id, bool shown) { meters_.set_visible(meters_.item_by_id(id), shown); }

// The port's own: with a wide picture, what stands at a side of the 4:3 one stands at that side of the window. The dials of
// the driver's view, the mirror, the bars of a spirit battle and everything over the race stay in the middle.
void RaceHud::lean_out()
{
    using Place = Renderer2D::Place;
    for (const i32 id : {kRivalMark, kOwnMark, kBetween, kBehindBoth, kCourseBar}) meters_.lean(meters_.item_by_id(id), Place::Left, HudPiece::CourseBar);
    for (const i32 id : kBehindGroups) meters_.lean(meters_.item_by_id(id), Place::Right, HudPiece::Meters);
    for (const i32 id : kDriversGroups) meters_.lean(meters_.item_by_id(id), Place::Middle, HudPiece::Dials);
    for (const i32 id : {brakes_.id, tyres_.id, kBarFrame}) meters_.lean(meters_.item_by_id(id), Place::Right, HudPiece::Bars);
    meters_.lean(meters_.item_by_id(kMirrorGroup), Place::Middle, HudPiece::Mirror);
    const auto lean = [&](std::initializer_list<i32> left, std::initializer_list<i32> right) {
        for (const i32 id : left) panel_.lean(panel_.item_by_id(id), Place::Left, HudPiece::Car);
        for (const i32 id : right) panel_.lean(panel_.item_by_id(id), Place::Right, HudPiece::Race);
    };
    switch (layout_->entry) { // the groups, texts and backs of each panel
    case 19084: return lean({36, 38, 42, 43}, {37, 39, 40, 41, 44});
    case 19085: return lean({9, 10, 12}, {11, 13});
    case 19086: return lean({22, 23, 26, 27, 28}, {24, 25, 29});
    case 19087: // its clock
        for (const i32 id : {32, 33}) panel_.lean(panel_.item_by_id(id), Place::Middle, HudPiece::Race);
        return;
    case 19088: return lean({20, 21, 22, 26}, {23, 24, 25, 27});
    case 19089: return lean({}, {26, 27, 28, 29});
    case 19090: return lean({37, 41, 43, 44}, {38, 39, 40, 42, 45});
    case 19091: return lean({23, 24, 25, 30}, {26, 27, 28, 29, 31});
    case 19092: return lean({45, 46, 50, 51}, {47, 48, 49, 52});
    case 19093: return lean({59, 60, 61, 67}, {62, 63, 64, 65, 66, 68, 69});
    case 19095: return lean({19, 23, 24}, {20, 21, 22, 25});
    case 19096: return lean({10, 11, 12, 15}, {13, 14, 16});
    case 19097: return lean({0, 1, 2, 3}, {});
    default: return;
    }
}

void RaceHud::start_countdown()
{
    start_.play(0, anims_.get(24), false);
    countdown_.start();
    coming_ = kFade;
}

void RaceHud::fill(Bar& bar, float share)
{
    const std::size_t item = meters_.item_by_id(bar.id);
    if (share >= 1) {
        if (!bar.full) {
            meters_.play(bar.slot, anims_.get(bar.anim), true);
            palette(bar.id, 1);
        }
        if (!given_up_) meters_.advance(bar.slot);
    } else {
        meters_.set_property(item, kScaleX, kFullBar * std::max(share, 0.0f));
        palette(bar.id, 0);
        if (bar.full) {
            meters_.finish(anims_.get(bar.anim));
            meters_.stop(bar.slot);
        }
    }
    bar.full = share >= 1;
}

std::array<int, 5> measure_places(int thousandths)
{
    std::size_t point = 3;
    while (point > 0 && thousandths >= 10000) thousandths /= 10, --point;
    std::array<int, 5> places{};
    for (std::size_t i = 0; i < places.size(); ++i) {
        places[i] = i == point ? kPointPlace : thousandths % 10;
        if (i != point) thousandths /= 10;
    }
    return places;
}

// 0x1EF010
void RaceHud::write_time(i32 first, int time)
{
    time = std::clamp(time, 0, kLongest);
    const int minutes = time / 60000, seconds = time / 1000 % 60, rest = time % 1000;
    const std::array<int, 7> digits{minutes / 10, minutes % 10, seconds / 10, seconds % 10, rest / 100, rest / 10 % 10, rest % 10};
    for (std::size_t i = 0; i < digits.size(); ++i) picture(panel_, first + static_cast<i32>(i), layout_->digits + digits[i]);
}
void RaceHud::write_points(i32 units, int points) { write_points(units, points, layout_->big); }
// Six digits, those before the first one unseen. (0x1F3E20)
void RaceHud::write_points(i32 units, int points, int zero)
{
    for (i32 place = 0; place < 6; ++place, points /= 10) {
        picture(panel_, units - place, zero + points % 10);
        panel_.set_property(panel_.item_by_id(units - place), kOpacity, points > 0 || place == 0 ? 1.0f : 0.0f);
    }
}

void RaceHud::write_measure(i32 last, int thousandths, int zero, int point)
{
    const auto places = measure_places(thousandths);
    for (std::size_t i = 0; i < places.size(); ++i) picture(panel_, last - static_cast<i32>(i), places[i] == kPointPlace ? point : zero + places[i]);
}

// Of the yards between two cars, or of the metres.
int RaceHud::thousandths(float gap) const { return static_cast<int>(1000 * std::fabs(gap) / (metric_ ? 1.0f : kMetresPerYard)); }

// An animation of the panel for as long as something holds; then it lies as at its end.
void RaceHud::warn(std::size_t slot, std::size_t anim, bool on)
{
    if (on) {
        if (!panel_.playing(slot)) panel_.play(slot, anims_.get(anim), true);
        panel_.advance(slot);
    } else if (panel_.playing(slot)) {
        panel_.stop(slot);
        panel_.finish(anims_.get(anim));
    }
}

// Kinds 3 and 4: miles to the goal, thousandths of them, and how many yards the other car is behind or ahead. (0x1F3AF0, 0x1DB2D0)
void RaceHud::show_duel(const Values& now)
{
    constexpr i32 kSign = 28;
    const auto left = static_cast<float>(static_cast<int>(now.left));
    write_measure(4, static_cast<int>(metric_ ? left : left / kKmhPerMile));
    write_measure(21, thousandths(now.gap));
    picture(panel_, kSign, now.gap < 0 ? 12 : 13);
    panel_.set_property(panel_.item_by_id(kSign), kOpacity, now.gap == 0 ? 0.0f : 1.0f);
    if (over_ > 0) return;
    warn(0, 22, now.left < 500);
    warn(1, 23, kind_ == 3 ? now.rival_left - now.left < 5 : now.left - now.rival_left > 120);
}

// What a wall takes stays on the bar for a while. (0x1DB820, 0x1DB1D0)
void RaceHud::drain(Spirit& s, int life, bool touched_wall)
{
    if (!given_up_) s.lost = std::max(s.lost - 44, 0);
    if (touched_wall) s.lost += s.life - life;
    s.life = life;
}

// Kind 0: both spirits from the middle outwards, and the distance, as a bar up to 50 m and in yards. (0x1F4360)
void RaceHud::show_spirits(float gap)
{
    constexpr i32 kSign = 0, kNear = 9, kFar = 10, kNearEnd = 7, kFarEnd = 8, kLives = 11, kLast = 5;
    constexpr float kLongestBar = 50, kMiddle = 64;
    const auto set = [&](i32 id, i32 property, float value) { panel_.set_property(panel_.item_by_id(id), property, value); };
    for (i32 i = 0; i < 2; ++i) {
        const Spirit& s = spirits_[static_cast<std::size_t>(i)];
        set(kLives + 2 * i, kScaleX, std::max(0.0f, kSpiritBar * static_cast<float>(s.life)));
        set(kLives + 2 * i + 1, kScaleX, std::max(0.0f, kSpiritBar * static_cast<float>(s.life + s.lost)));
    }
    const float share = std::clamp(gap, -kLongestBar, kLongestBar) / kKmhPerMile / kLongestBar;
    set(kNear, kScaleX, 7 * share);
    set(kFar, kScaleX, 7 * share);
    set(kNearEnd, kX, kMiddle - kMiddle * share);
    set(kFarEnd, kX, kMiddle + kMiddle * share);
    set(kNearEnd, kOriginX, -4 + 4 * share);
    set(kFarEnd, kOriginX, -4 - 4 * share);
    picture(panel_, kSign, gap < 0 ? 14 : 15);
    set(kSign, kOpacity, gap == 0 ? 0.0f : 1.0f);
    write_measure(kLast, thousandths(gap), 4, 16);
}

// The gate that was just passed: what its section came to, and how far that is from the best run's. (0x1F0FC0, 0x1F1C90)
void RaceHud::tell_section(int gate, int own)
{
    struct Told {
        i32 word, own, sign;                    // the picture "CHECK POINT n", the first digit's or the units' item, the sign
        int first_word, less, equal, more;      // pictures
        int palette_less, palette_more;         // the better one is 2
        i32 difference;                         // as `own`
        std::array<i32, 3> marks;               // of the difference: they have its colour; -1 for none
        i32 own_group, other;                   // what moves to the middle without a best run, and the group of the difference
        std::array<float, 2> own_x;             // with a best run, and without
        i32 second;                             // moves too
        std::array<float, 2> second_x;
    };
    static constexpr Told kClock{21, 6, 20, 27, 10, 13, 11, 2, 1, 13, {3, 4, 5}, 23, 24, {-148, -64}, 22, {0, 84}};
    static constexpr Told kBends{13, 5, 12, 28, 22, 25, 23, 1, 2, 11, {15, -1, -1}, 16, 17, {-128, -48}, 14, {-32, 48}};
    const bool clock = kind_ == kClockKind, known = gate < best_.count;
    const Told& t = clock ? kClock : kBends;
    constexpr int kSmallZero = 12; // of the bends' panel
    const auto item = [&](i32 id) { return panel_.item_by_id(id); };

    picture(panel_, t.word, t.first_word + gate);
    if (clock) write_time(t.own, own);
    else write_points(t.own, own, kSmallZero);
    for (const i32 id : {t.sign, t.other, t.marks[0], t.marks[1], t.marks[2]})
        if (id >= 0) panel_.set_visible(item(id), known);
    panel_.set_property(item(t.own_group), kX, t.own_x[known ? 0 : 1]);
    panel_.set_property(item(t.second), kX, t.second_x[known ? 0 : 1]);
    if (!known) return;

    const int apart = own - best_.values[static_cast<std::size_t>(gate)];
    const int colour = apart < 0 ? t.palette_less : apart > 0 ? t.palette_more : 0;
    picture(panel_, t.sign, apart < 0 ? t.less : apart > 0 ? t.more : t.equal);
    if (clock) write_time(t.difference, std::abs(apart));
    else write_points(t.difference, std::abs(apart), kSmallZero);
    const auto paint = [&](i32 id) { panel_.set_property(item(id), kPalette, static_cast<float>(colour)); };
    paint(t.sign);
    for (const i32 id : t.marks)
        if (id >= 0) paint(id);
    for (i32 i = 0; i < (clock ? 7 : 6); ++i) paint(t.difference + (clock ? i : -i));
}

// The best run beside this one, and at each gate the section's. (also 0x1F2C60, 0x1F2F60)
void RaceHud::show_record(const RaceTally& t)
{
    const bool points = kind_ == 1 || kind_ == kDriftKind;
    const int best = std::accumulate(best_.values.begin(), best_.values.begin() + best_.count, 0);
    if (points) write_points(layout_->wanted, best);
    else write_time(layout_->limit, best_.count > 0 ? best + best_.penalty_time : kLongest);
    if (!tells_gates()) return;
    if (!points) {
        constexpr i32 kLoss = 48, kHits = 57;
        write_time(kLoss, t.penalty_time);
        int hits = std::min(t.penalties, kMostHits);
        for (i32 place = 0; place < 3; ++place, hits /= 10) picture(panel_, kHits - place, layout_->digits + hits % 10);
    }
    const std::vector<int>& parts = points ? t.scores : t.times;
    const int passed = static_cast<int>(parts.size());
    if (over_ > 0) told_for_ = 0;
    else if (passed > gates_) tell_section(passed - 1, parts.back()), told_for_ = 1;
    else if (told_for_ > 0) told_for_ = told_for_ < kToldFor ? told_for_ + 1 : 0;
    gates_ = passed;
    panel_.set_visible(panel_.item_by_id(told_group(kind_)), told_for_ > 0);
}

// 0x1F8720
void RaceHud::show_course_bar(const Values& now)
{
    const auto set = [&](i32 id, i32 property, float value) { meters_.set_property(meters_.item_by_id(id), property, value); };
    const float last = rival_ ? std::min(now.share, now.rival_share) : now.share;
    set(kOwnMark, kX, rival_ ? 24.0f : 28.0f);
    set(kOwnMark, kY, kBarFoot - kMarkUp - kBarLength * now.share);
    set(kBehindBoth, kScaleY, kBarFill * last);
    if (!rival_) return;
    set(kRivalMark, kY, kBarFoot - kMarkUp - kBarLength * now.rival_share);
    set(kBetween, kY, kBarFoot - kBarLength * last);
    set(kBetween, kScaleY, kBarFill * std::fabs(now.share - now.rival_share));
}

// Kind 6: CLEARED for a bend that made its points. (0x1F3590)
void RaceHud::show_cleared(const RaceTally& t)
{
    constexpr std::size_t kClearedAnim = 28;
    cleared_shown_ = false;
    if (given_up_) return;
    const bool made = !t.in_section && !t.spoilt && t.sections > 0 && t.section_score >= bend_goal_;
    if (made && !made_) cleared_->play(0, anims_.get(kClearedAnim), false);
    if (!made) cleared_->stop(0);
    made_ = made;
    cleared_shown_ = cleared_->advance(0);
}

// 0x1DC010 counts, 0x2008D0 shows.
void RaceHud::show_reverse(bool turned)
{
    if (turned && !turned_) reverse_.play(0, anims_.get(kReverseAnim), true);
    turned_for_ = turned ? (turned_ ? (turned_for_ + 1) % kReverseBeat : 0) : 0;
    turned_ = turned;
    if (!turned) return;
    if (turned_for_ == 1) play_system_sound(3);
    reverse_.advance(0);
}

Countdown::Beep RaceHud::frame(const Values& now, bool drivers_view, const RaceTally* tally)
{
    const float shown = metric_ ? now.kmh : now.kmh / kKmhPerMile;
    const auto follow = [&](Needle& needle, float value) { // once given up they stay within a step of where they were
        Needle next = needle;
        next.follow(value);
        if (!given_up_) needle = next;
        return next.angle;
    };
    const float speed = follow(speed_, shown), revs = follow(revs_, now.rpm), boost = follow(boost_, now.boost - 1);

    drivers_view_ = drivers_view;
    for (const i32 id : kDriversGroups) show(id, with_meters_ && (drivers_view || sample_));
    for (const i32 id : kBehindGroups) show(id, with_meters_ && (!drivers_view || sample_));

    show(kMirrorGroup, with_mirror_ && drivers_view && !now.looks_back);

    const int gear = now.gear < 0 ? 18 : now.gear == 0 ? 17 : one_gear_ ? 16 : now.gear + 7;
    for (std::size_t layout = 0; layout < 2; ++layout) {
        palette(kMission[layout], now.throttle < 1 ? 0 : 1);
        picture(meters_, kGear[layout], gear);
        const auto turn = [&](i32 id, float angle) { meters_.set_property(meters_.item_by_id(id), kRotation, angle); };
        meters_.set_property(meters_.item_by_id(kSideBrake[layout]), kOpacity, now.side_brake > 0 && over_ == 0 ? 1.0f : 0.0f);
        int rest = static_cast<int>(shown);
        for (i32 place = 0; place < 3; ++place, rest /= 10) picture(meters_, kUnits[layout] - place, 21 + rest % 10);
        turn(kRevsNeedle[layout], revs);
        turn(kBoostNeedle[layout], boost);
    }
    meters_.set_property(meters_.item_by_id(kSpeedNeedle), kRotation, speed);
    if (with_bars_) {
        fill(brakes_, now.brake_fade);
        fill(tyres_, now.tyre_wear);
    }
    if (with_course_bar_) show_course_bar(now);
    show_reverse(now.wrong_way);
    if (with_arrows_) {
        if (turned_) arrows_.clear();
        else arrows_.frame(now.corners, given_up_);
    }
    if (tally) {
        const Panel& p = *layout_;
        int total = std::clamp(tally->score, 0, kMostPoints);
        if (drift_) {
            const auto hold = given_up_ ? DriftBoard::Hold::GivenUp : over_ > 0 ? DriftBoard::Hold::Over : DriftBoard::Hold::None;
            if (tally->in_section) bend_goal_ = tally->section_wanted; // 0x1DB0C0
            drift_->frame(*tally, anims_, frames_ < 5, hold, voice_, cleared_ ? std::optional(bend_goal_) : std::nullopt);
            if (cleared_) show_cleared(*tally);
            total = drift_->total();
            const int left = std::clamp(tally->sections_left, 0, 99);
            picture(panel_, p.level, p.digits + left / 10);
            picture(panel_, p.level + 1, p.digits + left % 10);
        }
        drain(spirits_[0], tally->life, now.touched_wall);
        drain(spirits_[1], now.rival_life, now.rival_touched_wall);
        if (kind_ == kDamageKind) { // 0x1F3950
            const Spirit& own = spirits_[0];
            panel_.set_property(panel_.item_by_id(0), kScaleX, static_cast<float>(own.life) * kLifeBar);
            panel_.set_property(panel_.item_by_id(1), kScaleX, static_cast<float>(own.life + own.lost) * kLifeBar);
        }
        if (kind_ == kSpiritKind) show_spirits(now.gap);
        if (kind_ == 3 || kind_ == 4) show_duel(now);
        if (p.time >= 0) write_time(p.time, tally->time);
        if (p.limit >= 0) write_time(p.limit, tally->time_limit);
        if (p.total >= 0) write_points(p.total, total);
        if (p.wanted >= 0) write_points(p.wanted, kind_ == kWantedKind ? tally->section_wanted : versus_ ? now.rival_score : tally->score_wanted);
        if (attack_) show_record(*tally);
    }
    if (frames_ < 1000) ++frames_;
    dark_ = part_dark(coming_); // 0x1F99A0
    if (coming_ > 0) --coming_;
    if (over_ > 0) { // 0x1F6AA0; the animation's last frame counts too
        const bool told = kind_ >= 0 && !again_;
        if (over_ == 1 && told) { // CONCLUDE, FAILURE or RETIRE
            const int word = given_up_ ? 6 : failed_ ? 4 : 2;
            picture(end_, 0, word);
            picture(end_, 1, word + 1);
            end_.play(0, anims_.get(kEndAnim), false);
        }
        end_shown_ = told && end_.advance(0);
        dark_ = part_dark(again_ ? over_ - 1 - kBeforeAgain : over_ - 2 - anims_.get(kEndAnim)->length - kBeforeDark);
        ++over_;
    }
    return countdown_.frame(start_);
}

// The course bar on its side, for a touch screen's player: a picture of our own, as the game's has its ends cut for standing up.
void RaceHud::draw_lying_bar(Renderer2D& r) const
{
    static const std::string kKey = "touch/course bar";
    const Texture* t = r.find_texture(kKey);
    if (!t) t = r.texture_from_rgba(kKey, kLyingBarWide, kLyingBarHigh, draw_lying_bar_picture());
    if (!t) return;
    const TapPlace at = meters_.place_of(meters_.item_by_id(kCourseBar));
    constexpr Rgba kWhite{255, 255, 255, 255};
    // What is up comes to the right.
    const std::array<Vertex2D, 4> v{{{at.x0, at.y0, 1, 0, kWhite}, {at.x1, at.y0, 1, 1, kWhite}, {at.x0, at.y1, 0, 0, kWhite}, {at.x1, at.y1, 0, 1, kWhite}}};
    r.put(Renderer2D::Place::Left, HudPiece::CourseBar);
    r.draw_strip(t, v.data(), v.size());
    r.put(Renderer2D::Place::Middle);
}

void RaceHud::draw(Renderer2D& r, TextRenderer& text, bool paused)
{
    const auto dial = [&](u32 entry, float x, float y) {
        if (entry == 0) return;
        if (const Texture* t = r.texture(PictureRef{entry, 0, 0, 0}, false)) r.draw(*t, x, y);
    };
    const bool lying = with_course_bar_ && r.turned(HudPiece::CourseBar);
    show(kCourseBar, with_course_bar_ && !lying);
    if (lying) draw_lying_bar(r);
    // The dials are at depth 8, before their backs and behind the needles, the hubs and the digits.
    meters_.draw_layers(r, 9, 15);
    if (with_meters_ && (drivers_view_ || sample_)) {
        r.put(Renderer2D::Place::Middle, HudPiece::Dials);
        dial(speed_dial_, 216, 312);
        dial(revs_dial_, 304, 312);
        dial(boost_dial_, 156, 362);
    }
    if (with_meters_ && (!drivers_view_ || sample_)) {
        r.put(Renderer2D::Place::Right, HudPiece::Meters);
        dial(revs_dial_, 496, 280);
        dial(boost_dial_, 456, 248);
    }
    r.put(Renderer2D::Place::Middle);
    meters_.draw_layers(r, 0, 7);
    if (!texts_set_) {
        if (const TextBank* bank = text.bank()) {
            const std::array<std::pair<i32, u32>, 3> texts{{{layout_->model, model_}, {layout_->maker, maker_}, {layout_->name, name_}}};
            for (const auto& [id, string] : texts)
                if (id >= 0) panel_.set_text(panel_.item_by_id(id), bank->string(string), 3);
            if (kind_ == kSpiritKind && versus_) {
                for (std::size_t i = 0; i < 2; ++i) panel_.set_text(panel_.item_by_id(27 + static_cast<i32>(i)), ascii_to_glyphs(players_[i]), 1);
            } else if (kind_ == kSpiritKind) { // the titles of the week, and the rival's nickname
                std::vector<u16> titles = bank->string(kFirstTitle + static_cast<u32>(titles_[0]));
                const std::vector<u16>& second = bank->string(kSecondTitle + static_cast<u32>(titles_[1]));
                titles.insert(titles.end(), second.begin(), second.end());
                panel_.set_text(panel_.item_by_id(27), std::move(titles), 1);
                panel_.set_text(panel_.item_by_id(28), bank->string(kNickname + static_cast<u32>(driver_)), 1);
            }
        }
        texts_set_ = true;
    }
    if (tells_gates()) panel_.set_visible(panel_.item_by_id(told_group(kind_)), told_for_ > 0 && !paused);
    panel_.draw(r, &text);
    if (drift_) drift_->draw(r);
    if (turned_) reverse_.draw(r);
    if (with_arrows_ && !turned_ && !paused) arrows_.draw(r);
    if (countdown_.shown()) start_.draw(r);
    if (cleared_shown_ && !paused) cleared_->draw(r);
    if (end_shown_) end_.draw(r);
}

} // namespace txrd2r
