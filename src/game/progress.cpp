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
constexpr u32 kNewsHad = 0x6AB8, kMailHad = 0x8E98, kInvited = 0xCE44, kInvitedOut = 0xCE4C, kStickersOwned = 0xD03C;
constexpr u32 kRankTwoOpen = 0xD044, kRankThreeOpen = 0xD048, kRacesWon = 0xD058;
constexpr int kStickers = 40, kFirstSponsor = 20;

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
    auto letters = messages ? Mailbox::load(vfs, error) : std::nullopt;
    if (!letters) return std::nullopt;
    Progress p;
    p.letters_ = std::move(*letters);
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
    for (int i = 0; i < NewsList::count(s); ++i) n.news += !NewsList::item(s, i).read;
    for (int box = 0; box < Mailbox::kBoxes; ++box) n.letters += Mailbox::unread(s, box);
    for (int b = 0; b < MessageBoards::kBoards; ++b)
        if (b == 0 || (s.unlocked_courses() >> (b - 1) & 1u) != 0) n.posts += MessageBoards::unread(s, b);
    return n;
}

void Progress::run(SaveState& s, const CarDatabase& db, const RaceTables& tables) const { run(s, db, tables, [](int) { return true; }); }

void Progress::answered(SaveState& s, const CarDatabase& db, const RaceTables& tables, int board) const
{
    run(s, db, tables, [&](int kind) { return kind == 21 + board; });
}

void Progress::accepted(SaveState& s, const CarDatabase& db, const RaceTables& tables) const
{
    run(s, db, tables, [](int kind) { return kind == 68 || (kind >= 52 && kind <= 59); });
}

void Progress::run(SaveState& s, const CarDatabase& db, const RaceTables& tables, const std::function<bool(int)>& looks_at) const
{
    const auto bit = [&](u32 at, int n) { return n >= 0 && (s.word(at + 4u * static_cast<u32>(n >> 5)) >> (n & 31) & 1u) != 0; };
    const auto set_bit = [&](u32 at, int n) {
        const u32 w = at + 4u * static_cast<u32>(n >> 5);
        s.set_word(w, s.word(w) | 1u << (n & 31));
    };
    const auto driver = [](int n) { return kDrivers + 6u * static_cast<u32>(n); };

    const auto condition = [&](const GameEvent::Item& c) {
        const int a = c.a;
        if (c.kind >= 1 && c.kind <= 20) return MessageBoards::state(s, c.kind - 1, a) >= MessageBoards::kRead;
        if (c.kind >= 21 && c.kind <= 40) return MessageBoards::state(s, c.kind - 21, a) == MessageBoards::kAnswered;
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
        case 68: return Mailbox::accepted(s, a);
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
        if (r.kind >= 1 && r.kind <= 20) return MessageBoards::state(s, r.kind - 1, a) != MessageBoards::kNone;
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
            s.bytes_[MessageBoards::at(r.kind - 1, a)] = MessageBoards::kNew;
            s.set_word(MessageBoards::at(r.kind - 1, a) + 4, s.word(SaveState::kDayOffset));
            return;
        }
        switch (r.kind) {
        case 21: s.bytes_[driver(a) + 4] = 1; break;
        case 22:
            set_bit(kInvited, a);
            if (a < kFirstSponsor) set_bit(kInvitedOut, a);
            break;
        case 23:
            NewsList::add(s, a);
            set_bit(kNewsHad, a);
            break;
        case 24:
            if (static_cast<std::size_t>(a) < letters_.size()) Mailbox::deliver(s, letters_[static_cast<std::size_t>(a)], a);
            set_bit(kMailHad, a);
            break;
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
            if (!std::all_of(e.conditions.begin(), e.conditions.end(), [&](const GameEvent::Item& i) { return looks_at(i.kind); })) continue;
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
            return MessageBoards::state(s, c.kind - 8, c.a) != MessageBoards::kNone;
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
