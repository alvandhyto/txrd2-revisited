#include "game/race_results.hpp"

#include "audio/menu_sound.hpp"
#include "formats/car_db.hpp"
#include "formats/text.hpp"
#include "menu/hud_header.hpp"
#include "menu/option_pictures.hpp"
#include "menu/text_draw.hpp"
#include "render/renderer2d.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <array>

namespace txrd2r {

namespace {

constexpr u32 kBackdropEntry = 19118, kSheetEntry = 19131, kPracticeSheetEntry = 19132, kHeaderEntry = 19115, kTitleEntry = 19129, kSheetBarEntry = 19116,
              kRecordHeaderEntry = 19120, kMenuBarEntry = 19117, kAnimsEntry = 19183;
// The course's name, by the row of its table (0x3D7C70)
constexpr std::array<u32, 21> kPlates{19165, 19163, 19170, 19168, 19166, 19172, 19171, 19170, 19182, 19164, 19167,
                                      19173, 19169, 19175, 19176, 19177, 19178, 19181, 19179, 19180, 19174};
// By the weather: the sky behind the date, by day and the one after it by night (0x1FBC80), the sign, and the name
constexpr std::array<u32, 6> kSkies{19276, 19278, 19280, 19274, 19284, 19282};
constexpr std::array<int, 6> kWeatherSigns{3, 4, 5, 2, 7, 6};
constexpr std::array<u32, 6> kWeatherNames{825, 826, 829, 827, 828, 830};

constexpr i32 kPicture = 0, kOpacity = 15, kPalette = 23; // properties (docs/formats/anim.md §3)
constexpr int kSpiritKind = 5; // against the clock, and the spirit must last
constexpr float kDimmed = 0.3f;
constexpr int kFade = 20; // frames
constexpr std::size_t kOpenSlot = 0, kFlashSlot = 3, kPulseAnim = 42, kFlashWin = 45, kFlashFirst = 46;
constexpr u8 kConfirmSound = 5, kBackSound = 6, kMoveSound = 7, kRefusedSound = 8; // system sounds

constexpr int kPosts = 8, kMaster = 2, kGivenUp = 3; // a row of the courses, a rank, a reason

// Items
constexpr i32 kDayNight = 12, kSign = 17, kBadge = 11, kHeaderLid = 18, kMoney = 10, kOutcome = 14, kPlaceSign = 26, kPointsRow = 31,
              kHelp = 0;

// Strings of the race's bank
constexpr u32 kTwoStrings = 863, kPoints = 954, kLevel = 941, kUphill = 820, kDownhill = 819, kNoWay = 881, kNoLetter = 878, kDay = 831, kNight = 832,
              kChoiceHelp = 1705, kRace = 920, kPrize = 918, kThreeStrings = 864, kTime = 949, kRetire = 1691, kTimeOut = 1699, kNoPoints = 883, kNoTime = 884;
// A choice's name: one string or two
constexpr std::array<std::array<u32, 2>, 6> kChoices{{{876, 0}, {923, 0}, {922, 0}, {922, 924}, {893, 0}, {896, 924}}};
constexpr i32 kPassword = 25; // PLACEHOLDER: ours makes none for a run
constexpr std::size_t kPasswordLength = 20;
constexpr u32 kValues = 4, kHeads = 3, kLabels = 1; // palettes

int shade(int frames) { return std::clamp(frames * 128 / kFade, 0, 128); }

u32 rival_sheet(int kind)
{
    constexpr u32 kSpirits = 19133, kOneFigure = 19134, kTwoFigures = 19135;
    return kind == 1 || kind == 8 ? kTwoFigures : kind == 0 || kind == 3 || kind == 4 ? kSpirits : kOneFigure;
}

// Of the RECORD CHALLENGE: over a long course, a short one, or in the park; each against the clock or for points (0x3D7880)
struct RecordSheet {
    u32 entry;
    i32 head;               // four texts: what it is, the way, the weather, the time of day
    i32 labels;             // of the sections, and the totals after them; in the park LEVEL is the first
    i32 level;              // -1 for none
    i32 own, apart;         // the figures of the first section, and of the last line: the sum
    i32 time, hits, loss;   // of the whole run; -1 where it has none
    i32 own_sum, apart_sum;
    int sections;           // with a line each
};
constexpr RecordSheet kLongClock{19137, 76, 80, -1, 91, 102, -1, 100, 111, 101, 112, 9}, kLongBends{19136, 74, 78, -1, 89, 98, 107, -1, -1, 108, 109, 9},
    kShortClock{19141, 26, 30, -1, 0, 0, 35, 33, 36, 34, 37, 0}, kShortBends{19140, 20, 24, -1, 0, 0, 27, -1, -1, 26, 28, 0},
    kParkClock{19138, 24, 28, 32, 0, 0, -1, 33, -1, 31, 34, 0}, kParkDrift{19139, 24, 28, 32, 0, 0, 33, -1, -1, 31, 34, 0};

const RecordSheet& record_sheet(const RecordChoice& c)
{
    if (c.attack == RecordChoice::Gymkhana) return c.for_points ? kParkDrift : kParkClock;
    const bool is_long = c.course < RecordChoice::kLongCourses;
    return c.by_time() ? (is_long ? kLongClock : kShortClock) : is_long ? kLongBends : kShortBends;
}

struct Names { u32 first, second; };
// 0x1EBA20
Names title_of(bool battle, int kind)
{
    Names n = battle ? Names{931, 867} : Names{933, 865}; // TA BATTLE, TIME ATTACK
    switch (kind) {
    case 0: n.first = 926; break;
    case 1:
    case 8: n.first = 873; break;
    case 3: n.first = 894; break;
    case 4: n.first = 906; break;
    case 5: n.first = 932; break;
    case 6: n.first = 875; break;
    default: break;
    }
    return n;
}

} // namespace

struct RaceResults::Menu {
    u32 entry;
    std::vector<Choice> items;
    i32 icons, frames, name;  // two groups with a child for each, and the text
    std::size_t open, close;  // animations
    // Icons that this screen has elsewhere or not at all: which, and the screen's and the item's number to take each from;
    // screen 0 for RETRY's, which is our own
    struct Icon { std::size_t at; u32 entry; i32 item; };
    std::vector<Icon> taken = {};
};

// The tables 0x3D72E0 and 0x3D7350. After a race that counts the original has no RETRY: 19123 with CONTINUE and REPLAY, and 19125 with
// CONTINUE, REPLAY and REPLAY SAVE. Ours has it there too, so it takes the screen with one icon more and changes the icons.
const RaceResults::Menu& RaceResults::menu() const
{
    static const Menu kAfterRace{19125, {Choice::Continue, Choice::Retry, Choice::Replay}, 13, 14, 11, 57, 58, {{1, 0, 0}, {2, 19124, 3}}};
    static const Menu kAfterPractice{19124, {Choice::Retry, Choice::Replay, Choice::SaveReplay, Choice::Exit}, 16, 17, 14, 55, 56};
    static const Menu kAfterRival{19124, {Choice::Continue, Choice::Retry, Choice::Replay, Choice::SaveReplay}, 16, 17, 14, 55, 56,
                                 {{0, 19125, 2}, {1, 0, 0}, {2, 19124, 3}, {3, 19124, 4}}};
    static const Menu kAfterRecord{19126, {Choice::Retry, Choice::Replay, Choice::SaveReplay, Choice::SaveGhost, Choice::Exit}, 26, 27, 24, 59, 60};
    return record_ ? kAfterRecord : practice_ ? kAfterPractice : rival_ && !sponsor_ ? kAfterRival : kAfterRace;
}

// PLACEHOLDER: REPLAY and saving it, or a ghost of it, are refused, as the game does after giving up; ours records none yet.
bool RaceResults::can(int item) const
{
    const Choice c = menu().items[static_cast<std::size_t>(item)];
    return c != Choice::Replay && c != Choice::SaveReplay && c != Choice::SaveGhost;
}

RaceResults::Choice RaceResults::choice() const { return menu().items[static_cast<std::size_t>(item_)]; }

int RaceResults::place_of(const Purse& purse, const RaceReport& report)
{
    if (report.reason == kGivenUp) return kRetired;
    if (report.winner != 1) return kUnplaced;
    if (purse.rank == kMaster || report.kind == 3 || report.kind == 4) return 0;
    return report.kind == 1 || report.kind == 8 ? purse.place_by_score(report.time, report.score) : purse.place_by_time(report.time);
}

std::optional<RaceResults> RaceResults::load(const Vfs& vfs, const RaceSession& race, int course, int day, u32 money, std::string* error)
{
    RaceResults out;
    out.practice_ = race.practice;
    out.record_ = race.record;
    out.outcome_ = race.record_outcome;
    out.rival_ = race.driver >= 0;
    out.sponsor_ = race.terms() == RaceReport::Invitation;
    const std::array<std::pair<ScreenView*, u32>, 8> screens{{{&out.backdrop_, kBackdropEntry},
                                                              {&out.plate_, kPlates[static_cast<std::size_t>(std::clamp(course, 0, 20))]},
                                                              {&out.sheet_, race.record     ? record_sheet(*race.record).entry
                                                                             : race.practice ? kPracticeSheetEntry : out.rival_ ? rival_sheet(race.kind) : kSheetEntry},
                                                              {&out.header_, race.record ? kRecordHeaderEntry : kHeaderEntry},
                                                              {&out.title_, kTitleEntry},
                                                              {&out.sheet_bar_, kSheetBarEntry},
                                                              {&out.menu_, out.menu().entry},
                                                              {&out.menu_bar_, kMenuBarEntry}}};
    for (const auto& [view, entry] : screens) {
        auto screen = ScreenView::load(vfs, entry, error);
        if (!screen) return std::nullopt;
        *view = std::move(*screen);
    }
    const auto icons = out.menu_.children(out.menu_.item_by_id(out.menu().icons));
    for (const Menu::Icon& icon : out.menu().taken) {
        if (icon.at >= icons.size()) continue;
        if (icon.entry == 0) {
            constexpr int kSize = 64; // the others' size
            out.menu_.show_own_picture(icons[icon.at], "retry-icon", kSize, kSize, draw_retry_icon(kSize));
            continue;
        }
        const auto from = ScreenView::load(vfs, icon.entry, error);
        if (!from) return std::nullopt;
        out.menu_.show_picture_of(icons[icon.at], *from, from->item_by_id(icon.item));
    }
    const auto bytes = vfs.load(kAnimsEntry, error);
    auto anims = bytes ? AnimBank::decode(*bytes, error) : std::nullopt;
    if (!anims) return std::nullopt;
    out.anims_ = std::move(*anims);
    out.money_ = money;
    if (race.record) {
        const auto db = CarDatabase::load(vfs, error);
        if (!db) return std::nullopt;
        const std::vector<u8>& car = race.record->car;
        out.car_ = car.size() > 9 ? car[8] | car[9] << 8 : 0;
        if (const CarSpec* spec = db->car(out.car_)) out.maker_ = spec->maker;
    }
    out.set_up(race, course, day);
    return out;
}

// 0x1E9C50
void RaceResults::set_up(const RaceSession& race, int course, int day)
{
    const auto show = [](ScreenView& v, i32 id, bool on) { v.set_visible(v.item_by_id(id), on); };
    const auto put = [](ScreenView& v, i32 id, int value, i32 property = kPicture) { v.set_property(v.item_by_id(id), property, static_cast<float>(value)); };
    purse_ = race.purse;
    run_ = race.run;
    course_ = course;
    const RaceReport report = report_ = race.report.value_or(RaceReport{});
    won_ = report.winner == 1 && report.reason != kGivenUp;
    place_ = place_of(purse_, report);
    time_limit_ = race.time_limit;

    if (!record_) { // whose header and sheet are all there is, and have no such items
        for (i32 id = 0; id < 5; ++id) show(plate_, id, id == 0);
        const auto weather = static_cast<std::size_t>(std::clamp(run_.weather, 0, 5));
        strip_ = kSkies[weather] + (run_.night ? 1u : 0u);
        show_date(header_, day, 20, 999);
        put(header_, kSign, kWeatherSigns[weather]);
        put(header_, kDayNight, run_.night ? 19 : 18);
        put(header_, kHeaderLid, run_.night ? 1 : 0, kPalette);
        show(header_, kBadge, false); // [?] when the event's badge shows

        const bool master = rival_ || purse_.rank == kMaster, placed = !master && place_ < kUnplaced;
        if (!practice_ && !rival_) {
            if (placed) put(sheet_, kPlaceSign, place_);
            show(sheet_, kPlaceSign, placed);
            show(sheet_, kPointsRow, course_ != kPosts);
        }
        enum Outcome { Ranking, DroppedOut, GaveUp, Lost, Won };
        put(title_, kOutcome, place_ == kRetired && !rival_ ? GaveUp : master ? (won_ ? Won : Lost) : placed ? Ranking : DroppedOut);
        show(title_, kOutcome, !practice_);
    }

    // SHORT CUT MENU isn't there, CANCEL only in the menu.
    put(sheet_bar_, 0, 1, kPalette);
    put(sheet_bar_, 2, 1, kPalette);
    put(menu_bar_, 1, 1, kPalette);
    const auto icons = menu_.children(menu_.item_by_id(menu().icons));
    for (std::size_t i = 0; i < icons.size() && i < menu().items.size(); ++i)
        if (!can(static_cast<int>(i))) menu_.set_property(icons[i], kOpacity, kDimmed);
    fade_ = kFade + 1;
    open(State::Sheet);
}

float RaceResults::darkness() const { return static_cast<float>(shade(fade_)) / 128; }

// 0x1E7EE0
void RaceResults::open(State state)
{
    state_ = state;
    phase_ = Phase::Opening;
    texts_set_ = false;
    if (state == State::Menu) {
        menu_.play(kOpenSlot, anims_.get(menu().open), false);
        cursor_.attach(&menu_, menu().frames);
        cursor_.deactivate();
    } else if (!record_ && (rival_ ? won_ : place_ == 0)) {
        if (rival_ || purse_.rank == kMaster) title_.play(kFlashSlot, anims_.get(kFlashWin), true);
        else sheet_.play(kFlashSlot, anims_.get(kFlashFirst), true);
    }
}

bool RaceResults::frame(MenuCode code)
{
    if (phase_ == Phase::Idle) answer(code);
    switch (phase_) {
    case Phase::Opening: {
        const bool dark = fade_ > 0;
        if (dark) --fade_;
        const bool moving = state_ == State::Menu && menu_.advance(kOpenSlot);
        if (!dark && !moving) {
            phase_ = Phase::Idle;
            texts_set_ = false;
        }
        break;
    }
    case Phase::Idle: break;
    case Phase::Closing: // back to the sheet
        if (!menu_.advance(kOpenSlot)) open(State::Sheet);
        break;
    case Phase::Leaving:
        if (fade_ > kFade) return true;
        ++fade_;
        break;
    }
    if (state_ == State::Sheet) {
        sheet_.advance(kFlashSlot);
        title_.advance(kFlashSlot);
    } else if (phase_ == Phase::Idle) {
        cursor_.set(item_, anims_.get(kPulseAnim));
        cursor_.advance();
    }
    return false;
}

// 0x1E69D0, 0x1E68F0
void RaceResults::answer(MenuCode code)
{
    if (state_ == State::Sheet) {
        if (code == MenuCode::Confirm) {
            play_system_sound(kConfirmSound);
            sheet_.stop(kFlashSlot);
            title_.stop(kFlashSlot);
            if (!record_ && (rival_ ? won_ : place_ == 0)) {
                if (rival_ || purse_.rank == kMaster) title_.finish(anims_.get(kFlashWin));
                else sheet_.finish(anims_.get(kFlashFirst));
            }
            open(State::Menu);
        } else if (code == MenuCode::Back) {
            play_system_sound(kRefusedSound);
        }
        return;
    }
    switch (code) {
    case MenuCode::Confirm:
        play_system_sound(kConfirmSound);
        cursor_.deactivate();
        phase_ = Phase::Leaving;
        break;
    case MenuCode::Back:
        play_system_sound(kBackSound);
        cursor_.deactivate();
        menu_.play(kOpenSlot, anims_.get(menu().close), false);
        phase_ = Phase::Closing;
        texts_set_ = false;
        break;
    case MenuCode::Left:
    case MenuCode::Right: { // to the next that can be chosen, round the ends (0x1E9B70)
        const int count = static_cast<int>(menu().items.size()), step = code == MenuCode::Left ? count - 1 : 1, before = item_;
        do item_ = (item_ + step) % count;
        while (!can(item_));
        play_system_sound(item_ == before ? kRefusedSound : kMoveSound);
        texts_set_ = false;
        break;
    }
    default: break;
    }
}

void RaceResults::set_texts(const TextBank& bank)
{
    const auto put = [](ScreenView& v, i32 id, std::vector<u16> glyphs, u32 palette = 0) { v.set_text(v.item_by_id(id), std::move(glyphs), palette); };
    const auto pair = [&](u32 first, u32 second) {
        return format_text(bank.string(kTwoStrings), {TextArg::str(bank.string(first)), TextArg::str(bank.string(second))});
    };
    const bool trial = course_ == kPosts;

    if (record_) {
        set_record_header(bank);
        set_record_texts(bank);
    } else {
        put(header_, kMoney, cp_text(bank, money_, 0, kValues));
        const Names title = title_of(rival_ || purse_.rank == kMaster, purse_.kind);
        put(title_, 10, pair(title.first, title.second), kValues);
        put(title_, 11, bank.string(trial ? kNoWay : run_.direction == 1 ? kUphill : kDownhill));
        put(title_, 12, bank.string(kWeatherNames[static_cast<std::size_t>(std::clamp(run_.weather, 0, 5))]));
        put(title_, 13, bank.string(run_.night ? kNight : kDay));

        if (practice_) set_practice_texts(bank);
        else if (rival_) set_rival_texts(bank);
        else set_sheet_texts(bank);
    }

    const bool named = state_ == State::Menu && (phase_ == Phase::Idle || phase_ == Phase::Leaving);
    const auto [first, second] = kChoices[static_cast<std::size_t>(choice())];
    put(menu_, menu().name, !named ? std::vector<u16>{} : second ? pair(first, second) : bank.string(first));
    if (record_) put(menu_, kPassword, std::vector<u16>(kPasswordLength, bank.string(kNoLetter).at(0)));
    put(menu_bar_, kHelp, bank.string(kChoiceHelp + static_cast<u32>(choice())));
}

// 0x1E48A0: the points or the time, or that it was given up
void RaceResults::set_practice_texts(const TextBank& bank)
{
    constexpr i32 kLabel = 4, kResult = 5;
    const auto put = [&](i32 id, std::vector<u16> glyphs, u32 palette) { sheet_.set_text(sheet_.item_by_id(id), std::move(glyphs), palette); };
    const auto str = [&](u32 n) { return TextArg::str(bank.string(n)); };
    const bool points = purse_.kind == RaceSession::kBendsKind;
    put(kLabel, points ? format_text(bank.string(kThreeStrings), {str(934), str(873), str(917)}) : format_text(bank.string(kTwoStrings), {str(934), str(933)}), kLabels);
    if (report_.reason == kGivenUp) {
        put(kResult, bank.string(kRetire), 0);
    } else if (points) {
        put(kResult, format_text(bank.string(kPoints), {TextArg::num(0), TextArg::num(report_.score), TextArg::num(static_cast<int>(kValues))}), 0);
    } else {
        const int time = std::clamp(report_.time, 0, 99 * 60000 + 59999);
        put(kResult, format_text(bank.string(kTime), {TextArg::num(time / 60000), TextArg::num(time / 1000 % 60), TextArg::num(time % 1000)}), 0);
    }
}

// 0x1E4770, 0x1E43D0, 0x1E40B0
void RaceResults::set_rival_texts(const TextBank& bank)
{
    constexpr u32 kTotal = 934, kToBeat = 930, kTimeWord = 933, kBends = 873, kPointWord = 917;
    const auto put = [&](i32 id, std::vector<u16> glyphs, u32 palette = 0) { sheet_.set_text(sheet_.item_by_id(id), std::move(glyphs), palette); };
    const auto str = [&](u32 n) { return TextArg::str(bank.string(n)); };
    const auto time_label = [&](u32 of) { return format_text(bank.string(kTwoStrings), {str(of), str(kTimeWord)}); };
    const auto points_label = [&](u32 of) { return format_text(bank.string(kThreeStrings), {str(of), str(kBends), str(kPointWord)}); };
    const auto time = [&](int t) {
        t = std::clamp(t, 0, 99 * 60000 + 59999);
        return format_text(bank.string(kTime), {TextArg::num(t / 60000), TextArg::num(t / 1000 % 60), TextArg::num(t % 1000)});
    };
    const auto points = [&](int n) { return format_text(bank.string(kPoints), {TextArg::num(0), TextArg::num(n), TextArg::num(static_cast<int>(kValues))}); };
    const auto no_points = [&] { return format_text(bank.string(kNoPoints), {TextArg::num(0), TextArg::num(static_cast<int>(kValues))}); };
    const bool given_up = report_.reason == kGivenUp, beaten = report_.reason == RaceResult::Beaten;
    switch (purse_.kind) {
    case 1:
    case 8:
        put(16, points_label(kToBeat), kLabels);
        put(17, points_label(kTotal), kLabels);
        put(18, time_label(kToBeat), kLabels);
        put(19, time_label(kTotal), kLabels);
        put(20, points(report_.score_wanted));
        put(22, time(time_limit_));
        put(21, given_up || beaten ? no_points() : points(report_.score));
        put(23, given_up ? bank.string(kRetire) : beaten ? bank.string(kTimeOut) : time(report_.time));
        break;
    case 6:
        put(8, points_label(kToBeat), kLabels);
        put(9, points_label(kTotal), kLabels);
        put(10, points(report_.score_wanted));
        put(11, given_up ? bank.string(kRetire) : beaten ? no_points() : points(report_.score));
        break;
    case 2:
    case kSpiritKind:
    case RaceSession::kGymkhanaKind:
        put(8, time_label(kToBeat), kLabels);
        put(9, time_label(kTotal), kLabels);
        put(10, time(time_limit_));
        put(11, given_up                                              ? bank.string(kRetire)
                : report_.winner == 1                                 ? time(report_.time)
                : purse_.kind == kSpiritKind && report_.life <= 0     ? bank.string(kNoTime)
                                                                      : bank.string(kTimeOut));
        break;
    default:
        put(4, format_text(bank.string(kTwoStrings), {str(867), str(kTimeWord)}), kLabels);
        put(5, given_up ? bank.string(kRetire) : time(report_.time));
        break;
    }
}

// The car, and the points the run has earned. (0x1E9C50)
void RaceResults::set_record_header(const TextBank& bank)
{
    constexpr u32 kFirstCategory = 858, kEarned = 1704, kCarColour = 4;
    const auto put = [&](i32 id, std::vector<u16> glyphs, u32 palette = 0) { header_.set_text(header_.item_by_id(id), std::move(glyphs), palette); };
    put(7, bank.string(kFirstCategory + static_cast<u32>(record_->category)), kLabels);
    put(8, format_text(bank.string(kEarned), {TextArg::num(std::min(outcome_.points, 999))}));
    put(9, bank.string(kCarModelFirstString + static_cast<u32>(car_)), kCarColour);
    put(10, bank.string(maker_));
    put(11, bank.string(kCarNameFirstString + static_cast<u32>(car_)));
}

// 0x1E3D20, 0x1E3960, 0x1E30C0, 0x1E2E20, 0x1E3710, 0x1E33E0
void RaceResults::set_record_texts(const TextBank& bank)
{
    constexpr u32 kSection = 948, kHits = 940, kNoHits = 882, kLoss = 950, kLevelWord = 905, kPenalty = 916, kNumber = 939;
    constexpr u32 kTimeWord = 933, kTotal = 934, kLost = 909, kBends = 873, kPointWord = 917, kGymkhana = 898, kClock = 931, kAttack = 865;
    constexpr u32 kPlain = 0, kWorse = 3, kBetter = 6; // palettes
    const RecordSheet& sheet = record_sheet(*record_);
    const auto put = [&](i32 id, std::vector<u16> glyphs, u32 palette = 0) {
        if (id >= 0) sheet_.set_text(sheet_.item_by_id(id), std::move(glyphs), palette);
    };
    const auto str = [&](u32 n) { return TextArg::str(bank.string(n)); };
    const auto num = [](auto n) { return TextArg::num(static_cast<int>(n)); };
    const auto pair = [&](u32 first, u32 second) { return format_text(bank.string(kTwoStrings), {str(first), str(second)}); };
    const auto time = [&](int t, u32 format) {
        t = std::clamp(t, 0, 99 * 60000 + 59999);
        return format_text(bank.string(format), {num(t / 60000), num(t / 1000 % 60), num(t % 1000)});
    };
    const auto count = [&](int n, u32 format, u32 palette) { return format_text(bank.string(format), {num(palette), num(n), num(kValues)}); };
    const auto none = [&](u32 format) { return format_text(bank.string(format), {num(kPlain), num(kValues)}); };

    const bool park = record_->attack == RecordChoice::Gymkhana, clock = record_->by_time();
    put(sheet.head, park ? pair(kGymkhana, clock ? kClock : kBends) : pair(clock ? kTimeWord : kBends, kAttack), kValues);
    put(sheet.head + 1, bank.string(park ? kNoWay : run_.direction == 1 ? kUphill : kDownhill));
    put(sheet.head + 2, bank.string(kWeatherNames[static_cast<std::size_t>(std::clamp(run_.weather, 0, 5))]));
    put(sheet.head + 3, bank.string(run_.night ? kNight : kDay));

    i32 label = sheet.labels;
    if (sheet.level >= 0) {
        put(label++, bank.string(kLevelWord), kLabels);
        put(sheet.level, format_text(bank.string(kNumber), {num(record_->way + 1)}));
    }
    for (int i = 0; i < sheet.sections; ++i) put(label++, format_text(bank.string(kSection), {num(i + 1)}), kLabels);
    const std::vector<u16> total_points = format_text(bank.string(kThreeStrings), {str(kTotal), str(kBends), str(kPointWord)});
    if (park && clock) {
        put(label, bank.string(kPenalty), kLabels);
        put(label + 1, pair(kTotal, kTimeWord), kLabels);
    } else if (clock) { // a short course has the run's time first, and the sum last
        const bool is_short = sheet.sections == 0;
        if (is_short) put(label++, bank.string(kTimeWord), kLabels);
        put(is_short ? label : label + 1, pair(kLost, kTimeWord), kLabels);
        put(is_short ? label + 1 : label, pair(kTotal, kTimeWord), kLabels);
    } else {
        put(label, pair(kTotal, kTimeWord), kLabels);
        put(label + 1, total_points, kLabels);
    }

    // The figures: this run's, and how far each is from the best run's before it
    const RecordList::Parts &own = outcome_.own, &best = outcome_.best;
    const auto compare_times = [&](i32 id, i32 apart_id, int mine, int its, bool known) {
        const int apart = mine - its;
        const u32 palette = !known || apart == 0 ? kPlain : apart < 0 ? kBetter : kWorse;
        put(id, time(mine, kTime), palette);
        put(apart_id, known ? time(std::abs(apart), apart < 0 ? 951 : apart > 0 ? 950 : 952) : bank.string(kNoTime), palette);
    };
    const auto compare_points = [&](i32 id, i32 apart_id, int mine, int its, bool known) {
        const int apart = mine - its;
        const u32 palette = !known || apart == 0 ? kPlain : apart > 0 ? kBetter : kWorse;
        put(id, count(mine, kPoints, palette));
        put(apart_id, known ? count(std::abs(apart), apart > 0 ? 945 : apart < 0 ? 946 : 947, palette) : none(kNoPoints));
    };
    const auto compare = [&](i32 id, i32 apart_id, int mine, int its, bool known) {
        clock ? compare_times(id, apart_id, mine, its, known) : compare_points(id, apart_id, mine, its, known);
    };
    const auto nothing = [&] { return clock ? bank.string(kNoTime) : none(kNoPoints); };

    if (report_.reason == kGivenUp) {
        for (int i = 0; i < sheet.sections; ++i) put(sheet.own + i, nothing()), put(sheet.apart + i, nothing());
        put(sheet.hits, none(kNoHits));
        put(sheet.loss, bank.string(kNoTime));
        put(sheet.time, bank.string(!clock && !park && sheet.sections == 0 ? kRetire : kNoTime));
        put(sheet.own_sum, bank.string(kRetire));
        put(sheet.apart_sum, nothing());
        return;
    }
    const bool out_of_time = park && !clock && report_.reason != RaceResult::Goal;
    if (out_of_time) {
        put(sheet.time, bank.string(kTimeOut));
        put(sheet.own_sum, nothing());
        put(sheet.apart_sum, nothing());
        return;
    }
    int sum = 0, best_sum = 0;
    for (std::size_t i = 0; i < own.values.size(); ++i) {
        const int n = static_cast<int>(i), mine = n < own.count ? own.values[i] : 0, its = n < best.count ? best.values[i] : 0;
        if (n < sheet.sections) compare(sheet.own + n, sheet.apart + n, mine, its, best.count > 0);
        sum += mine;
        best_sum += its;
    }
    put(sheet.time, time(clock ? sum : report_.time, kTime));
    put(sheet.hits, count(std::min(own.wall_hits, 999), kHits, kPlain));
    put(sheet.loss, time(own.penalty_time, kLoss));
    compare(sheet.own_sum, sheet.apart_sum, sum + own.penalty_time, best_sum + best.penalty_time, best.count > 0);
}

// 0x1E4A50
void RaceResults::set_sheet_texts(const TextBank& bank)
{
    const auto put = [](ScreenView& v, i32 id, std::vector<u16> glyphs, u32 palette = 0) { v.set_text(v.item_by_id(id), std::move(glyphs), palette); };
    const auto pair = [&](u32 first, u32 second) {
        return format_text(bank.string(kTwoStrings), {TextArg::str(bank.string(first)), TextArg::str(bank.string(second))});
    };
    const auto cp = [&](int thousands) { return cp_text(bank, static_cast<u32>(std::max(thousands, 0)), 0, kValues); };
    const bool trial = course_ == kPosts;
    if (trial) {
        put(sheet_, 16, bank.string(898), kHeads);
        put(sheet_, 17, format_text(bank.string(kLevel), {TextArg::num(purse_.index + 1)}));
    } else {
        constexpr std::array<u32, 3> kRanks{913, 866, 910}, kRaceNames{676, 646, 636};
        const auto rank = static_cast<std::size_t>(std::clamp(purse_.rank, 0, 2));
        put(sheet_, 16, pair(kRanks[rank], kRace), kHeads);
        put(sheet_, 17, bank.string(kRaceNames[rank] + static_cast<u32>(purse_.index)));
        put(sheet_, 21, bank.string(872), kLabels);
        put(sheet_, 25, format_text(bank.string(kPoints), {TextArg::num(0), TextArg::num(place_ == 0 ? purse_.points : 0), TextArg::num(static_cast<int>(kValues))}));
    }
    const int prize = purse_.prize(place_), bonus = place_ == 0 ? purse_.bonus : 0;
    put(sheet_, 18, bank.string(kPrize), kLabels);
    put(sheet_, 22, cp(prize));
    put(sheet_, 19, pair(928, 871), kLabels);
    put(sheet_, 23, cp(bonus));
    put(sheet_, 20, pair(934, kPrize), kLabels);
    put(sheet_, 24, cp(prize + bonus));
}

// 0x1EC160
void RaceResults::draw(Renderer2D& r, TextRenderer& text)
{
    if (!texts_set_) {
        if (const TextBank* bank = text.bank()) set_texts(*bank);
        texts_set_ = true;
    }
    if (record_) {
        header_.draw(r, &text);
        sheet_.draw(r, &text);
        if (state_ == State::Menu) menu_.draw(r, &text);
    } else {
        backdrop_.draw(r);
        plate_.draw(r);
        sheet_.draw(r, &text);
        title_.draw(r, &text);
        if (state_ == State::Menu) menu_.draw(r, &text);
        header_.draw_layers(r, 1, 15);
        if (const Texture* sky = r.texture(PictureRef{strip_, 0, 0, 0}, false)) r.draw(*sky, 0, 0); // its depth [I]
        header_.draw_layers(r, 0, 0, &text);
    }
    if (state_ == State::Menu) menu_bar_.draw(r, &text);
    else sheet_bar_.draw(r, &text);
    if (fade_ > 0) r.fill(0, 0, kScreenWidth, kScreenHeight, {0, 0, 0, static_cast<u8>(255 * shade(fade_) / 128)});
}

} // namespace txrd2r
