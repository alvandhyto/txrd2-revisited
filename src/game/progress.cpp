#include "game/progress.hpp"

#include "formats/car_db.hpp"
#include "formats/race_table.hpp"
#include "save/save_state.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <array>

namespace txrd2r {

namespace {

constexpr u32 kStageMarks = 0xC88, kCourseDays = 0xD18, kStanding = 0xD6C, kDrivers = 0x49CC, kStrangers = 0x5838;
constexpr u32 kNews = 0x5844, kNewsCount = 0x6AB4, kNewsHad = 0x6AB8, kPosts = 0x6AE0;
constexpr u32 kMailHad = 0x8E98, kMail = 0x8EA8, kInvited = 0xCE44, kInvitedOut = 0xCE4C, kStickersOwned = 0xD03C;
constexpr u32 kRankTwoOpen = 0xD044, kRankThreeOpen = 0xD048, kRacesWon = 0xD058;
constexpr u32 kMailBytes = 8140;
constexpr int kMailNodes = 120, kStickers = 40, kNewsMost = 295, kFirstSponsor = 20;

// The twenty lists of posts, in bytes from +0x6AE0 (0x3411D0)
constexpr std::array<u32, 20> kPostLists{0,    2192, 2600, 3040, 3512, 3976, 4472, 4976, 5536, 6520,
                                         6072, 6976, 7488, 7720, 7968, 8200, 8424, 8560, 8976, 8784};
// The same by board, the first one everybody's and the others a course's in the courses' order, with how many posts each has (0x341370)
constexpr std::array<std::array<u32, 2>, 20> kBoards{{{0, 274}, {2192, 51}, {2600, 55}, {3040, 59}, {3512, 58}, {3976, 62}, {4472, 63},
                                                     {4976, 70}, {5536, 67}, {6072, 56}, {6520, 57}, {6976, 64}, {7488, 29}, {7720, 31},
                                                     {7968, 29}, {8200, 28}, {8424, 17}, {8560, 28}, {8784, 24}, {8976, 21}}};
constexpr u8 kPostNew = 1, kPostAnswered = 3, kMailAccepted = 2;

// How an event's conditions go together. (0x3C7E20)
bool holds(int rule, const std::vector<bool>& c)
{
    const auto on = [&](std::size_t i) { return i < c.size() && c[i]; };
    const auto all = [&](std::size_t from, std::size_t n) {
        for (std::size_t i = from; i < from + n; ++i)
            if (!on(i)) return false;
        return true;
    };
    const auto any = [&](std::size_t from, std::size_t n) {
        for (std::size_t i = from; i < from + n; ++i)
            if (on(i)) return true;
        return false;
    };
    switch (rule) {
    case 0: return true;
    case 1: return all(0, 2);
    case 2:
    case 19: return on(0);
    case 3: return any(0, 2);
    case 4: return any(0, 3);
    case 5: return all(0, 4);
    case 6: return all(0, 3);
    case 7: return all(0, 6);
    case 8: return all(0, 5);
    case 9: return all(0, 9);
    case 10: return any(0, 4);
    case 11: return any(0, 2) && on(2);
    case 12: return any(0, 3) || (on(3) && any(4, 2));
    case 13: return all(0, 3) || (on(3) && any(4, 3));
    case 14: return all(0, 2) || all(2, 2);
    case 15: return all(0, 3) || all(3, 3);
    case 16: return any(0, 3) || (on(3) && any(4, 3));
    case 17: return any(1, 2) && on(0);
    case 18: return all(0, 8);
    default: return false;
    }
}

// The same for the messages: the first conditions are that others were told already. (0x3C7E70)
bool due(int rule, const std::vector<bool>& c)
{
    const auto on = [&](std::size_t i) { return i < c.size() && c[i]; };
    switch (rule) {
    case 0: return true;
    case 1: return on(0) && on(1);
    case 2: return on(0) && !on(1);
    case 3: return on(0) && !on(1) && on(2);
    case 4: return !on(0) && !on(1) && on(2);
    case 5: return !on(0) && !on(1) && !on(2) && on(3);
    case 6: return (on(0) || on(1)) && !on(2) && !on(3) && on(4);
    case 7: return !on(0) && on(1);
    case 8: return !on(0) && (on(1) || on(2));
    case 9: return !on(0) && (on(1) || on(2) || on(3));
    default: return false;
    }
}

} // namespace

std::optional<Progress> Progress::load(const Vfs& vfs, std::string* error)
{
    const auto events = vfs.load(kEvents, error);
    const auto messages = events ? vfs.load(kMessages, error) : std::nullopt;
    if (!messages) return std::nullopt;
    Progress p;
    p.events_ = parse_events(*events);
    p.messages_ = parse_events(*messages);
    if (p.events_.empty() || p.messages_.empty()) {
        if (error) *error = "event lists: damaged";
        return std::nullopt;
    }
    return p;
}

bool Progress::begun(const SaveState& save)
{
    for (u32 i = 0; i < static_cast<u32>(RaceTables::kDrivers); ++i)
        if (save.bytes_[kDrivers + 6 * i + 4] != 0) return true;
    return false;
}

Progress::Unread Progress::unread(const SaveState& s)
{
    Unread n;
    for (u32 i = 0; i < std::min(s.word(kNewsCount), static_cast<u32>(kNewsMost)); ++i) n.news += s.word(kNews + 16 * i + 8) == 0;
    for (const u32 box : {kMail, kMail + kMailBytes}) {
        int node = s.half(box + 4 * kMailNodes + 4);
        for (int i = 0; i < s.half(box + 4 * kMailNodes + 8) && node >= 0 && node < kMailNodes; ++i) {
            n.letters += s.bytes_[box + 520 + 60u * static_cast<u32>(s.half(box + 4u * static_cast<u32>(node) + 2))] == 0;
            node = s.half(box + 4u * static_cast<u32>(node));
        }
    }
    for (std::size_t b = 0; b < kBoards.size(); ++b) {
        if (b > 0 && (s.unlocked_courses() >> (b - 1) & 1u) == 0) continue;
        for (u32 i = 0; i < kBoards[b][1]; ++i) n.posts += s.bytes_[kPosts + kBoards[b][0] + 8 * i] == kPostNew;
    }
    return n;
}

void Progress::run(SaveState& s, const CarDatabase& db, const RaceTables& tables) const
{
    const auto bit = [&](u32 at, int n) { return n >= 0 && (s.word(at + 4u * static_cast<u32>(n >> 5)) >> (n & 31) & 1u) != 0; };
    const auto set_bit = [&](u32 at, int n) {
        const u32 w = at + 4u * static_cast<u32>(n >> 5);
        s.set_word(w, s.word(w) | 1u << (n & 31));
    };
    const auto post = [](int list, int n) { return kPosts + kPostLists[static_cast<std::size_t>(list)] + 8u * static_cast<u32>(n); };
    const auto driver = [](int n) { return kDrivers + 6u * static_cast<u32>(n); };

    const auto condition = [&](const GameEvent::Item& c) {
        const int a = c.a;
        if (c.kind >= 1 && c.kind <= 20) return s.bytes_[post(c.kind - 1, a)] >= 2; // read
        if (c.kind >= 21 && c.kind <= 40) return s.bytes_[post(c.kind - 21, a)] == kPostAnswered;
        if (c.kind >= 41 && c.kind <= 59) return static_cast<i32>(s.word(kCourseDays + 4u * static_cast<u32>(c.kind - 41))) >= a;
        switch (c.kind) {
        case 60: return std::min(static_cast<i32>(s.word(SaveState::kDayOffset)), 999) >= a;
        case 63: return bit(kRacesWon, a);
        case 65: return s.half(driver(a) + 2) > 0;
        case 66:
            for (int i = 0; i < std::min(RaceTables::kDrivers, static_cast<int>(tables.drivers.size())); ++i)
                if (tables.drivers[static_cast<std::size_t>(i)].group == a && s.half(driver(i) + 2) <= 0) return false;
            return true;
        case 67: return s.half(driver(a)) > 0;
        case 68: { // a letter of challenge was accepted
            int node = s.half(kMail + 4 * kMailNodes + 4);
            for (int i = 0; i < s.half(kMail + 4 * kMailNodes + 8) && node >= 0 && node < kMailNodes; ++i) {
                const u32 letter = kMail + 520 + 60u * static_cast<u32>(s.half(kMail + 4u * static_cast<u32>(node) + 2));
                if (static_cast<i32>(s.word(letter + 8)) == a && s.bytes_[letter] == kMailAccepted) return true;
                node = s.half(kMail + 4u * static_cast<u32>(node));
            }
            return false;
        }
        case 72: return static_cast<i32>(s.word(kStanding)) >= a;
        case 73: {
            int owned = 0;
            for (int i = 0; i < kStickers; ++i) owned += bit(kStickersOwned, i);
            return owned >= a;
        }
        case 74: return static_cast<i32>(s.word(kStrangers)) / 21 >= a;
        case 75: return (s.word(kStageMarks + 4u * static_cast<u32>(a)) & 3u) != 0;
        default: return false; // the disc's list asks for no other, but for 79, which never holds
        }
    };

    const auto had = [&](const GameEvent::Item& r) {
        const int a = r.a;
        if (r.kind >= 1 && r.kind <= 20) return s.bytes_[post(r.kind - 1, a)] != 0;
        switch (r.kind) {
        case 21: return s.bytes_[driver(a) + 4] != 0;
        case 22: return bit(kInvited, a);
        case 23: return bit(kNewsHad, a);
        case 24: return bit(kMailHad, a);
        case 25: return bit(SaveState::kReturnableOffset, a);
        case 26: return bit(SaveState::kPartsOnSale, a);
        case 27: return bit(SaveState::kUnlockedCourses, a);
        case 28: return bit(kRankTwoOpen, a);
        case 29: return bit(kRankThreeOpen, a);
        default: return false;
        }
    };

    const auto give = [&](const GameEvent::Item& r) {
        const int a = r.a;
        if (r.kind >= 1 && r.kind <= 20) {
            s.bytes_[post(r.kind - 1, a)] = kPostNew;
            s.set_word(post(r.kind - 1, a) + 4, s.word(SaveState::kDayOffset));
            return;
        }
        switch (r.kind) {
        case 21: s.bytes_[driver(a) + 4] = 1; break;
        case 22:
            set_bit(kInvited, a);
            if (a < kFirstSponsor) set_bit(kInvitedOut, a);
            break;
        case 23: {
            // PLACEHOLDER: its first six bytes are the console's clock, which the page with the news will need
            const u32 n = s.word(kNewsCount);
            if (n < static_cast<u32>(kNewsMost)) {
                std::fill_n(s.bytes_.begin() + kNews + 16 * n, 16, u8{0});
                s.set_word(kNews + 16 * n + 12, static_cast<u32>(a));
                s.set_word(kNewsCount, n + 1);
            }
            set_bit(kNewsHad, a);
            break;
        }
        case 24: set_bit(kMailHad, a); break; // PLACEHOLDER: the letter itself waits for the page that shows it
        case 25: {
            const CarSpec* c = db.car(a);
            s.unlock_car(a, c && c->special != 0);
            break;
        }
        case 26: set_bit(SaveState::kPartsOnSale, a); break;
        case 27:
            set_bit(SaveState::kUnlockedCourses, a);
            s.set_word(kCourseDays + 4u * static_cast<u32>(a), 1);
            break;
        case 28: set_bit(kRankTwoOpen, a); break;
        case 29: set_bit(kRankThreeOpen, a); break;
        default: break;
        }
    };

    // One thing may bring the next, so the list is gone through until nothing changes
    for (bool more = true; more;) {
        more = false;
        for (const GameEvent& e : events_) {
            if (std::all_of(e.rewards.begin(), e.rewards.end(), had)) continue;
            std::vector<bool> c;
            for (const GameEvent::Item& i : e.conditions) c.push_back(condition(i));
            if (!holds(e.need, c)) continue;
            for (const GameEvent::Item& r : e.rewards)
                if (!had(r)) give(r);
            more = true;
        }
    }
}

void Progress::tell(SaveState& s) const
{
    // What each message is: its kind and its number (0x3D9AD0)
    struct Told {
        int kind, number;
    };
    const auto told = [](int id) -> Told {
        if (id <= 4) return {id, 0};
        if (id == 5) return {4, 1};
        if (id <= 16) return {5, id - 6};
        if (id == 17) return {6, 0};
        if (id <= 20) return {7, id - 18};
        if (id <= 28) return {8, id - 21};
        return {id - 20, 0};
    };
    constexpr int kTell = 3; // the reward
    const int day = (std::min(static_cast<i32>(s.word(SaveState::kDayOffset)), 999) - 1) % 28 + 1;
    const auto condition = [&](const GameEvent::Item& c) {
        const u32 word = 4u * static_cast<u32>(c.a >> 5);
        switch (c.kind) {
        case 2: return day == c.a;
        case 3: return s.message_shown(c.a);
        case 4: return s.half(kDrivers + 6u * static_cast<u32>(c.a) + 2) > 0;
        case 5: return s.half(SaveState::kGarageCount) >= c.a;
        case 6: return s.bytes_[SaveState::kNight] == c.a;
        case 7: return (s.word(kMailHad + word) >> (c.a & 31) & 1u) != 0;
        case 8: return (s.word(SaveState::kUnlockedCourses + word) >> (c.a & 31) & 1u) != 0;
        default:
            if (c.kind < 9 || c.kind > 19) return false;
            return s.bytes_[kPosts + kPostLists[static_cast<std::size_t>(c.kind - 8)] + 8u * static_cast<u32>(c.a)] != 0;
        }
    };
    std::vector<int> ids;
    for (const GameEvent& e : messages_) {
        if (std::none_of(e.rewards.begin(), e.rewards.end(), [](const GameEvent::Item& r) { return r.kind == kTell; })) continue;
        std::vector<bool> c;
        for (const GameEvent::Item& i : e.conditions) c.push_back(condition(i));
        if (!due(e.need, c)) continue;
        for (const GameEvent::Item& r : e.rewards)
            if (r.kind == kTell) ids.push_back(r.a);
    }
    for (const int id : ids) {
        s.set_message_shown(id);
        const Told t = told(id);
        s.add_event({SaveState::kEventMessage, t.kind, t.number, std::nullopt});
    }
}

} // namespace txrd2r
