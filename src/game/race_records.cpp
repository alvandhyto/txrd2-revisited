#include "game/race_records.hpp"

#include "game/race_rules.hpp"

#include <algorithm>
#include <numeric>

namespace txrd2r {

namespace {

// A list: ten nodes {next, entry}, the first free node, the first node, how many; ten entries; the best run's parts.
constexpr u32 kFree = 0x28, kFirst = 0x2C, kCount = 0x30, kEntries = 0x34, kEntrySize = 16, kParts = 0xD4;
constexpr u32 kPoints = RecordBook::kAt + 0x17A4, kBend = RecordBook::kAt + 0x17A8;
constexpr int kMostPoints = 999, kBestInList = 5;

// A time in one word: a sign, 15 bits of minutes, 6 of seconds, 10 of thousandths.
u32 pack_time(int ms)
{
    const u32 t = static_cast<u32>(ms < 0 ? -ms : ms);
    return (ms < 0 ? 1u : 0u) | (t / 60000 & 0x7FFF) << 1 | t / 1000 % 60 << 16 | t % 1000 << 22;
}

int unpack_time(u32 w)
{
    const int t = static_cast<int>(w >> 1 & 0x7FFF) * 60000 + static_cast<int>(w >> 16 & 63) * 1000 + static_cast<int>(w >> 22);
    return w & 1u ? -t : t;
}

int sum(const RecordList::Parts& p)
{
    return std::accumulate(p.values.begin(), p.values.begin() + std::clamp(p.count, 0, RecordList::kLength), 0);
}

bool by_time(int kind) { return kind == 2 || kind == 7; }
bool by_score(int kind) { return kind == 1 || kind == 8; }

} // namespace

RecordList::Entry RecordList::entry(int n) const
{
    const u32 e = at_ + kEntries + kEntrySize * static_cast<u32>(s_.half(node(n) + 2));
    Entry r;
    r.car = s_.half(e);
    r.weather = s_.bytes_[e + 2];
    r.night = s_.bytes_[e + 3];
    r.wall_hits = static_cast<i32>(s_.word(e + 4));
    r.value = by_time_ ? unpack_time(s_.word(e + 8)) : static_cast<i32>(s_.word(e + 8));
    r.time = unpack_time(s_.word(e + 12));
    return r;
}

std::vector<RecordList::Entry> RecordList::entries() const
{
    std::vector<Entry> list;
    int n = s_.half(at_ + kFirst);
    const int count = s_.half(at_ + kCount);
    for (int i = 0; i < count && n >= 0 && n < kLength; ++i) {
        list.push_back(entry(n));
        n = s_.half(node(n));
    }
    return list;
}

RecordList::Parts RecordList::best_parts() const
{
    Parts p;
    const u32 at = at_ + kParts;
    for (u32 i = 0; i < 10; ++i) {
        const u32 w = s_.word(at + 4 * i);
        p.values[i] = by_time_ ? unpack_time(w) : static_cast<i32>(w);
    }
    p.count = static_cast<i32>(s_.word(at + 0x28));
    if (by_time_) {
        p.penalty_time = unpack_time(s_.word(at + 0x2C));
        p.wall_hits = static_cast<i32>(s_.word(at + 0x30));
    }
    return p;
}

int RecordList::place(int value) const
{
    const std::vector<Entry> list = entries();
    const auto it = std::find_if(list.begin(), list.end(), [&](const Entry& e) {
        return by_time_ ? value < e.value + e.time : e.value < value;
    });
    return static_cast<int>(it - list.begin());
}

int RecordList::insert(const Entry& run, const Parts& parts)
{
    const int at = place(by_time_ ? run.value + run.time : run.value);
    if (at == 0) {
        const u32 to = at_ + kParts;
        for (u32 i = 0; i < 10; ++i)
            s_.set_word(to + 4 * i, by_time_ ? pack_time(parts.values[i]) : static_cast<u32>(parts.values[i]));
        s_.set_word(to + 0x28, static_cast<u32>(parts.count));
        if (by_time_) {
            s_.set_word(to + 0x2C, pack_time(parts.penalty_time));
            s_.set_word(to + 0x30, static_cast<u32>(parts.wall_hits));
        }
    }
    if (at >= kLength) return kLength;

    const auto after = [&](int n) { return n >= 0 && n < kLength ? s_.half(node(n)) : i16{0}; };
    int count = s_.half(at_ + kCount);
    if (count == kLength) { // the last one's node is free again
        int before = s_.half(at_ + kFirst);
        for (int i = 0; i < kLength - 2; ++i) before = after(before);
        const int last = after(before);
        if (before < 0 || before >= kLength || last < 0 || last >= kLength) return kLength; // not a list of the game's
        s_.set_half(node(before), s_.half(node(last)));
        s_.set_half(node(last), s_.half(at_ + kFree));
        s_.set_half(at_ + kFree, static_cast<i16>(last));
        --count;
    }
    const int fresh = s_.half(at_ + kFree);
    if (fresh < 0 || fresh >= kLength) return kLength;
    u32 link = at_ + kFirst;
    for (int i = 0; i < at; ++i) link = node(s_.half(link));
    s_.set_half(at_ + kFree, s_.half(node(fresh)));
    s_.set_half(node(fresh), s_.half(link));
    s_.set_half(link, static_cast<i16>(fresh));
    s_.set_half(at_ + kCount, static_cast<i16>(count + 1));

    const u32 e = at_ + kEntries + kEntrySize * static_cast<u32>(s_.half(node(fresh) + 2));
    s_.set_half(e, static_cast<i16>(run.car));
    s_.bytes_[e + 2] = static_cast<u8>(run.weather);
    s_.bytes_[e + 3] = static_cast<u8>(run.night);
    s_.set_word(e + 4, static_cast<u32>(run.wall_hits));
    s_.set_word(e + 8, by_time_ ? pack_time(run.value) : static_cast<u32>(run.value));
    s_.set_word(e + 12, pack_time(run.time));
    return at;
}

void RecordBook::clear()
{
    constexpr u32 kEnd = kAt + 0x11D3C + 0x108 * 3 * kParkTests;
    std::fill(s_.bytes_.begin() + kAt + 0x17A4, s_.bytes_.begin() + kEnd, u8{0});
    const auto empty = [&](std::optional<RecordList> l) {
        for (int n = 0; n < RecordList::kLength; ++n) {
            s_.set_half(l->node(n), static_cast<i16>(n + 1 < RecordList::kLength ? n + 1 : -1));
            s_.set_half(l->node(n) + 2, static_cast<i16>(n));
        }
        s_.set_half(l->at_ + kFree + 2, -1);
        s_.set_half(l->at_ + kFirst, -1);
        s_.set_half(l->at_ + kFirst + 2, -1);
        if (!l->by_time_) s_.set_word(l->at_ + kParts + 0x28, 1);
    };
    for (int condition = 0; condition < 3; ++condition) {
        for (int i = 0; i < 2 * kCourses; ++i)
            for (const bool time : {false, true}) empty(list(i / 2, i % 2, condition, time));
        for (int i = 0; i < kParkTests; ++i)
            for (const bool time : {false, true}) empty(list(kPark, i, condition, time));
    }
}

std::optional<RecordList> RecordBook::list(int course, int direction, int condition, bool time)
{
    const bool park = course == kPark;
    if (!park && (course < 0 || course >= kCourses || direction < 0 || direction > 1)) return std::nullopt;
    if (direction < 0 || direction >= kParkTests || condition < 0 || condition > 2) return std::nullopt;
    const u32 size = time ? 0x108 : 0x100;
    const u32 start = kAt + (time ? park ? 0x11D3C : 0x89AC : park ? 0xFF3C : 0x17AC);
    const u32 row = static_cast<u32>(park ? direction : 2 * course + direction);
    return RecordList(s_, start + size * (3 * row + static_cast<u32>(condition)), time);
}

std::optional<RecordList> RecordBook::times(int course, int direction, int condition) { return list(course, direction, condition, true); }
std::optional<RecordList> RecordBook::scores(int course, int direction, int condition) { return list(course, direction, condition, false); }

int RecordBook::points() const { return s_.half(kPoints); }
int RecordBook::best_bend() const { return static_cast<i32>(s_.word(kBend)); }

int RecordBook::points_for(const TimeAttackRun& r)
{
    int points = 1;
    if (by_time(r.kind)) {
        const int time = sum(r.times) + r.times.penalty_time;
        const auto best = times(r.course, r.direction, r.condition);
        if (best && best->place(time) == 0) points += kBestInList;
        if (time < time_of_frames(r.goal_frames)) points += r.goal_points;
    } else if (by_score(r.kind)) {
        if (r.kind == 1) points += 2 * r.times_bettered;
        const auto best = scores(r.course, r.direction, r.condition);
        if (best && best->place(sum(r.scores)) == 0) points += kBestInList;
        if (sum(r.scores) >= r.goal_score) points += r.goal_points;
    }
    if (r.wall_hits == 0) points += r.course < 11 ? 15 : r.course < kCourses ? 5 : 1; // 0x22B070
    return points;
}

int RecordBook::finish(const TimeAttackRun& r)
{
    const int won = points_for(r);
    if (by_time(r.kind)) {
        if (auto l = times(r.course, r.direction, r.condition))
            l->insert({r.car, r.weather, r.night, r.wall_hits, sum(r.times), r.times.penalty_time}, r.times);
    } else if (by_score(r.kind)) {
        if (r.kind == 1) s_.set_word(kBend, static_cast<u32>(r.best_bend));
        if (auto l = scores(r.course, r.direction, r.condition))
            l->insert({r.car, r.weather, r.night, r.wall_hits, sum(r.scores), r.time}, r.scores);
    }
    s_.set_half(kPoints, static_cast<i16>(std::min(kMostPoints, points() + won)));
    return won;
}

} // namespace txrd2r
