#include "game/sponsor_team.hpp"

#include "base/c_random.hpp"
#include "base/ee_float.hpp"
#include "formats/car_db.hpp"
#include "formats/text.hpp"
#include "game/connection_text.hpp"
#include "game/parts.hpp"
#include "game/tuned_spec.hpp"
#include "game/used_stock.hpp"
#include "save/save_state.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <utility>

namespace txrd2r {

namespace {

using ee::Real;

// team.md §1
constexpr u32 kWho = 0x566C, kState = kWho + 1, kCourse = kWho + 2, kPlace = kWho + 3, kWay = kWho + 4, kWeekLeft = kWho + 5, kCarLeft = kWho + 6,
              kChallengeLeft = kWho + 7, kSections = kWho + 8, kLineOfDay = kWho + 11, kPart = kWho + 12, kDriver = kWho + 14, kCarsLeft = kWho + 16, kNoted = kWho + 20;
constexpr u32 kNotedFans = 1, kNotedLosses = 2, kRaced = 4, kCarBought = 8, kStageBegun = 16; // bits of kNoted
constexpr u32 kDayKinds = 0x58, kDayWon = 0x60, kDayRanks = 0xB90, kSlashers = 0xCD4;
constexpr u32 kWeek = 0xBC0;
constexpr u32 kLongCourses = 0x7FF;
constexpr int kDaysToAnswer = 6, kWeekDays = 7, kCarsAStage = 5;
constexpr int kBegins = 115, kChallenges = 118, kCarNews = 121, kWeekly = 124; // the first of three letters each

int nth_bit(u32 set, int n)
{
    for (; n > 0; --n) set &= set - 1;
    return std::countr_zero(set);
}

int stage_of(const SaveState& save) { return tuned_car_tier(save.unlocked_courses()) + 1; }

} // namespace

std::optional<SponsorTeam> SponsorTeam::load(const Vfs& vfs, std::string* error)
{
    auto cars = PresetCars::load(vfs, error);
    auto letters = cars ? Mailbox::load(vfs, error) : std::nullopt;
    auto db = letters ? CarDatabase::load(vfs, error) : std::nullopt;
    if (!db) return std::nullopt;
    SponsorTeam team(std::move(*cars), std::move(*db));
    team.letters_ = std::move(*letters);
    constexpr u32 kWeeklyEntry = 3128, kTalkEntry = 3131;
    const auto read = [&](u32 entry, std::size_t rows, Kinds& out) {
        const auto file = vfs.load(entry, error);
        if (!file) return false;
        if (file->size() < rows * Mailbox::kArguments) {
            if (error) *error = "the team's words: too short";
            return false;
        }
        for (std::size_t r = 0; r < rows; ++r) {
            auto& kinds = out.emplace_back();
            for (std::size_t i = 0; i < kinds.size(); ++i) kinds[i] = static_cast<std::int8_t>((*file)[r * kinds.size() + i]);
        }
        return true;
    };
    for (u32 k = 0; k < 3; ++k)
        if (!read(kWeeklyEntry + k, ConnectionText::kWeeklyParts, team.weekly_[k]) || !read(kTalkEntry + k, kLines, team.talk_[k])) return std::nullopt;
    return team;
}

bool SponsorTeam::next_car(SaveState& s, u32& seed) const
{
    const int stage = stage_of(s);
    if (stage < 2) return false;
    const u32 left = s.word(kCarsLeft) & 0x1Fu << (kCarsAStage * (stage - 2));
    if (left == 0) return false;
    const int car = nth_bit(left, next_random(seed) % std::popcount(left));
    const int driver = kFirstDriver[std::min<std::size_t>(s.bytes_[kWho], 2)] + car;
    s.set_half(kDriver, static_cast<i16>(driver));
    s.set_word(kCarsLeft, s.word(kCarsLeft) & ~(1u << car));
    std::vector<u8> record = cars_.record(db_, driver);
    const CarSpec* spec = record.size() > 9 ? db_.car(record[8] | record[9] << 8) : nullptr;
    if (spec) {
        fit_all_parts(record, s, *spec, seed);
        s.set_team_car(record);
    }
    s.bytes_[kCarLeft] = kDaysToAnswer;
    return true;
}

void SponsorTeam::next_challenge(SaveState& s, u32& seed)
{
    constexpr std::array<int, 16> kCategories{1, 2, 3, 10, 11, 12, 13, 14, 15, 17, 18, 19, 20, 21, 22, 23}; // 0x3DF4A0
    s.bytes_[kChallengeLeft] = kDaysToAnswer;
    s.bytes_[kWay] = static_cast<u8>(next_random(seed) % 3);
    if (s.bytes_[kState] == LastAsks) s.bytes_[kWay] = 2;
    const u32 open = s.unlocked_courses() & kLongCourses;
    s.bytes_[kCourse] = static_cast<u8>(nth_bit(open, next_random(seed) % std::popcount(open)));
    // The part it races for: the best one on sale of some kind and maker, or the next one before it
    const int category = kCategories[static_cast<std::size_t>(next_random(seed) & 0xF)];
    const PartSizes n = part_sizes(category);
    const int b = next_random(seed) % n.b;
    const int c = next_random(seed) % n.c;
    int part = encode_part(category, 0, b, c, n.d - 1);
    while (part >= 0 && !s.part_on_sale(part)) --part;
    s.set_half(kPart, static_cast<i16>(part));
}

bool SponsorTeam::count_down(SaveState& s, u32& seed)
{
    for (const u32 at : {kWeekLeft, kCarLeft, kChallengeLeft}) s.bytes_[at] = static_cast<u8>(std::max(static_cast<std::int8_t>(s.bytes_[at]) - 1, 0));
    s.bytes_[kLineOfDay] = static_cast<u8>(next_random(seed) % kGreeting);
    s.set_word(kNoted, s.word(kNoted) & ~(kRaced | kCarBought | kStageBegun));
    if (s.bytes_[kWeekLeft] != 0) return false;
    s.bytes_[kWeekLeft] = kWeekDays;
    return true;
}

void SponsorTeam::write(SaveState& s, int first_letter) const
{
    const int id = first_letter + s.bytes_[kWho];
    if (id < Mailbox::kLetters) Mailbox::deliver(s, letters_[static_cast<std::size_t>(id)], id);
    Mailbox::note(s, id);
}

void SponsorTeam::begin(SaveState& s, u32& seed) const
{
    s.bytes_[kWeekLeft] = static_cast<u8>(2 * kWeekDays - (s.day() - 1) % kWeekDays);
    s.bytes_[kLineOfDay] = static_cast<u8>(next_random(seed) % kGreeting);
    s.bytes_[kPlace] = 0;
    s.set_word(kNoted, 0);
    next_car(s, seed);
    s.bytes_[kCarLeft] = 0;
    s.bytes_[kChallengeLeft] = 0;
    write(s, kBegins);
}

Mailbox::Section SponsorTeam::section(const SaveState& s, int part, const std::array<int, Mailbox::kArguments>& kinds) const
{
    Mailbox::Section out = Mailbox::section(s, part, kinds);
    for (std::size_t k = 0; k < kinds.size(); ++k) {
        if (kinds[k] == 27 || kinds[k] == 28 || kinds[k] == 30 || kinds[k] == 31) { // the player's car's torque and power, the team's
            const std::vector<u8> record = kinds[k] < 29 ? s.driven_record() : s.team_car();
            const CarSpec* car = record.size() > 9 ? db_.car(record[8] | record[9] << 8) : nullptr;
            const TunedSpec spec = car ? tuned_spec(*car, record) : TunedSpec{};
            out.values[k] = std::bit_cast<u32>(kinds[k] == 27 || kinds[k] == 30 ? ee::div(spec.torque_tenths, 10.0f) : spec.power);
            continue;
        }
        if (kinds[k] < 32 || kinds[k] > 43 || (kinds[k] - 32) % 3 != 0) continue; // a rival's course: the rival is the next kind
        const Mailbox::Section rival = Mailbox::section(s, part, {kinds[k] + 1, -1, -1});
        out.values[k] = static_cast<u32>(cars_.course(std::clamp(static_cast<int>(rival.values[0]), 0, cars_.count() - 1)));
    }
    return out;
}

void SponsorTeam::weekly_letter(SaveState& s, u32& seed) const
{
    // A greeting, what the week was like, and a farewell: the first of these that fits gives three texts to choose from
    const auto half = [&](u32 at) { return static_cast<int>(s.half(kWeek + at)); };
    const auto word = [&](u32 at) { return static_cast<i32>(s.word(kWeek + at)); };
    const auto kinds = [&](u32 at, u32 bit) { return (s.word(kWeek + at) & bit) != 0; };
    const std::array<std::pair<bool, int>, 23> weeks{{
        {half(130) >= 3 || half(132) >= 3 || half(134) >= 3, 20},
        {kinds(0, 0x8000), 23}, {kinds(4, 0x8000), 26}, {kinds(0, 0x4000), 29}, {kinds(4, 0x4000), 32}, {kinds(0, 0x200), 35}, {kinds(4, 0x200), 38},
        {half(128) >= 5, 41}, {half(8) >= 50, 44}, {half(10) >= 30, 47},
        {word(36) >= 2, 50}, {word(24) >= 3, 53}, {word(12) >= 10, 56},
        {word(116) >= 50, 59}, {word(76) != 0, 62}, {word(112) >= 40, 65}, {word(124) >= 10, 68}, {word(92) >= 3, 71}, {word(120) >= 5, 74}, {word(108) >= 10000, 77},
        {half(8) == 0 && half(10) == 0, 80}, {word(104) >= 10000, 83}, {word(80) != 0, 86},
    }};
    constexpr int kOrdinary = 89, kGreetings = 10, kFarewells = 10;
    const auto fits = std::find_if(weeks.begin(), weeks.end(), [](const auto& w) { return w.first; });
    const std::array<std::pair<int, int>, Mailbox::kSections> ranges{{
        {0, kGreetings}, {fits != weeks.end() ? fits->second : kOrdinary, fits != weeks.end() ? 3 : 10}, {kGreetings, kFarewells}}};
    const std::size_t who = std::min<std::size_t>(s.bytes_[kWho], 2);
    std::vector<Mailbox::Section> sections;
    for (std::size_t i = 0; i < ranges.size(); ++i) {
        const int part = ranges[i].first + next_random(seed) % ranges[i].second;
        s.bytes_[kSections + static_cast<u32>(i)] = static_cast<u8>(part);
        sections.push_back(section(s, part, weekly_[who][static_cast<std::size_t>(part)]));
    }
    const int id = kWeekly + static_cast<int>(who);
    Mailbox::deliver(s, letters_[static_cast<std::size_t>(id)], id, sections, Mailbox::kNormal);
}

void SponsorTeam::morning(SaveState& s, u32& seed) const
{
    const auto state = [&] { return s.bytes_[kState]; };
    const auto go = [&](State to) { s.bytes_[kState] = to; };
    const auto noted = [&](u32 bit) { return (s.word(kNoted) & bit) != 0; };
    const auto lapse = [&] { Mailbox::lapse(s, kChallenges + s.bytes_[kWho]); };
    // Once a Slasher is beaten it wants its last race
    if ((s.word(kSlashers) & 7u) != 0 && state() >= Idle && state() <= Waits) {
        lapse();
        go(LastAsks);
        next_car(s, seed);
        next_challenge(s, seed);
        write(s, kChallenges);
    }
    const auto won_today = [&](u32 rank) { return static_cast<i32>(s.word(kDayRanks + 12 * rank)); };
    const auto challenge = [&] {
        go(Asks);
        next_challenge(s, seed);
        if (s.bytes_[kWay] == 2) write(s, kChallenges);
    };

    switch (state()) {
    case Unknown: {
        if (stage_of(s) < 2) return;
        // Who it is goes by the share of battles won
        const int won = s.half(0x24), lost = s.half(0x26);
        const auto real = [](int n) { return Real(ee::toward_zero(static_cast<double>(n))); };
        Real share = won != 0 ? real(won) / real(won) : Real(0.0f);
        if (lost != 0) share = share * real(won) / real(won + lost);
        const auto near = [&](float bound) { return Real(std::fabs((share - Real(bound)).v)) <= Real(ee::from_bits(897988541u)); }; // a millionth
        s.bytes_[kWho] = near(1.0f) ? 0 : near(0.8f) || !(share <= Real(0.8f)) ? 1 : 2;
        go(Chosen);
        return;
    }
    case Chosen:
        if (s.half(kDayWon) <= 0 && won_today(0) <= 0) return;
        begin(s, seed);
        go(Idle);
        return;
    case Idle: {
        const bool car = (noted(kRaced) && next_random(seed) % 3 == 0) || (noted(kCarBought) && next_random(seed) % 5 == 0) || noted(kStageBegun);
        bool race = (s.word(kDayKinds) & 0x200u) != 0;
        const auto once = [&](u32 bit, bool now) {
            if (race || noted(bit) || !now) return;
            s.set_word(kNoted, s.word(kNoted) | bit);
            race = true;
        };
        once(kNotedFans, s.fans() >= 500);
        once(kNotedLosses, s.half(0x24) < s.half(0x26));
        race = race || won_today(1) != 0 || won_today(2) != 0 || (s.word(kDayKinds) & 0xC000u) != 0;
        if (car && s.bytes_[kCarLeft] == 0 && next_car(s, seed)) {
            write(s, kCarNews);
            go(NewCar);
        } else if (race && s.bytes_[kChallengeLeft] == 0) {
            challenge();
        }
        break;
    }
    case NewCar:
        if (s.bytes_[kChallengeLeft] == 0) challenge();
        else go(Idle);
        break;
    case Asks:
        if (s.bytes_[kChallengeLeft] != 0) break;
        lapse();
        go(Idle);
        break;
    case Waits:
        if (s.bytes_[kChallengeLeft] == 0) go(Idle);
        break;
    case LastAsks:
    case LastWaits:
    case Over: return;
    default: break;
    }
    if (count_down(s, seed)) weekly_letter(s, seed);
}

void SponsorTeam::meet(SaveState& s)
{
    const int driver = s.half(kDriver), way = s.bytes_[kWay], course = s.bytes_[kCourse];
    switch (s.bytes_[kState]) {
    case Asks:
    case LastAsks:
        // in the parts shop or at the car dealer's; the third way is the letter
        if (way == 0) s.add_event({SaveState::kEventMeeting, SaveState::kMetAtParts, driver, {}});
        if (way == 1) s.add_event({SaveState::kEventMeeting, SaveState::kMetAtDealer, driver, {}});
        break;
    case Waits:
    case LastWaits:
        if (way <= 2) s.add_event({SaveState::kEventChallenge, course, way == 2 ? 1 : 0, driver}); // by night after a letter
        break;
    default: break;
    }
}

void SponsorTeam::accept(SaveState& s)
{
    s.bytes_[kState] = s.bytes_[kState] == Asks ? Waits : LastWaits;
    meet(s);
}

int SponsorTeam::part(const SaveState& save) { return static_cast<u16>(save.half(kPart)); }

int SponsorTeam::in_paddock(const SaveState& s, int course)
{
    return s.bytes()[kPlace] == course && s.bytes()[kState] != Over ? s.half(kDriver) : -1;
}
int SponsorTeam::line_of_day(const SaveState& s) { return std::clamp(static_cast<int>(s.bytes()[kLineOfDay]), 0, kGreeting - 1); }

std::vector<u16> SponsorTeam::words(const TextBank& bank, const SaveState& save, int line) const
{
    constexpr std::array<u32, 3> kWords{10260, 10236, 10212};
    const std::size_t who = std::min<std::size_t>(save.bytes()[kWho], 2);
    const auto row = static_cast<std::size_t>(line);
    const auto& kinds = talk_[who][row];
    return ConnectionText::filled(bank, save, kWords[who] + static_cast<u32>(line), kinds, section(save, 0, kinds).values);
}

} // namespace txrd2r
