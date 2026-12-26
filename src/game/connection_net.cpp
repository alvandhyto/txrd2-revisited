#include "game/connection_net.hpp"

#include "base/ee_float.hpp"
#include "game/sponsor_team.hpp"
#include "save/save_state.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <bit>
#include <ctime>
#include <utility>

namespace txrd2r {

namespace {

constexpr u32 kNews = 0x5844, kNewsCount = 0x6AB4, kPosts = 0x6AE0, kPostBytes = 8;
constexpr u32 kMailHad = 0x8E98, kMail = 0x8EA8, kMailBytes = 8140;
// A box: a list of nodes like the save's others, then the letters.
constexpr int kNodes = 127;
constexpr u32 kFree = 4 * kNodes, kFirst = kFree + 4, kCount = kFree + 8, kMended = kFree + 10, kLetters0 = kFree + 12, kLetterBytes = 60;

constexpr u32 kFirstBoardEntry = 3105, kLettersEntry = 3125;

// Where a board begins, how many posts it has and its entry. (0x3411D0, 0x341370, 0x3213A0)
struct BoardPlace {
    u32 at;
    int posts;
    u32 entry;
};
constexpr std::array<BoardPlace, MessageBoards::kBoards> kBoardPlaces{{{0, 274, 3105},   {2192, 51, 3106}, {2600, 55, 3107}, {3040, 59, 3108},
                                                                       {3512, 58, 3109}, {3976, 62, 3112}, {4472, 63, 3110}, {4976, 70, 3111},
                                                                       {5536, 67, 3113}, {6520, 57, 3115}, {6072, 56, 3114}, {6976, 64, 3116},
                                                                       {7488, 29, 3117}, {7720, 31, 3118}, {7968, 29, 3119}, {8200, 28, 3120},
                                                                       {8424, 17, 3121}, {8560, 28, 3122}, {8976, 21, 3124}, {8784, 24, 3123}}};
static_assert(kBoardPlaces[0].entry == kFirstBoardEntry);

const BoardPlace& place(int board) { return kBoardPlaces[static_cast<std::size_t>(std::clamp(board, 0, MessageBoards::kBoards - 1))]; }

i16 half_at(ByteSpan b, std::size_t at) { return static_cast<i16>(b[at] | b[at + 1] << 8); }
u32 word_at(ByteSpan b, std::size_t at) { return static_cast<u32>(b[at] | b[at + 1] << 8 | b[at + 2] << 16) | static_cast<u32>(b[at + 3]) << 24; }

} // namespace

// ---- news

int NewsList::count(const SaveState& s) { return std::min(static_cast<int>(std::min(s.word(kNewsCount), 0xFFFFu)), kMost); }

NewsList::Item NewsList::item(const SaveState& s, int index)
{
    const u32 at = kNews + 16 * static_cast<u32>(index);
    Item i;
    i.minute = s.bytes_[at + 1];
    i.hour = s.bytes_[at + 2];
    i.day = s.bytes_[at + 3];
    i.month = s.bytes_[at + 4];
    i.year = 2000 + s.bytes_[at + 5];
    i.read = s.word(at + 8) != 0;
    i.number = static_cast<i32>(s.word(at + 12));
    return i;
}

void NewsList::mark_read(SaveState& s, int index)
{
    if (index >= 0 && index < count(s)) s.set_word(kNews + 16 * static_cast<u32>(index) + 8, 1);
}

void NewsList::add(SaveState& s, int number)
{
    const int n = count(s);
    if (n >= kMost) return;
    const u32 at = kNews + 16 * static_cast<u32>(n);
    const std::time_t now = std::time(nullptr);
    std::tm t{};
#if defined(_WIN32)
    localtime_s(&t, &now);
#else
    localtime_r(&now, &t);
#endif
    std::fill_n(s.bytes_.begin() + at, 16, u8{0});
    const std::array<int, 6> clock{t.tm_sec, t.tm_min, t.tm_hour, t.tm_mday, t.tm_mon + 1, t.tm_year - 100};
    for (std::size_t i = 0; i < clock.size(); ++i) s.bytes_[at + i] = static_cast<u8>(clock[i]);
    s.set_word(at + 12, static_cast<u32>(number));
    s.set_word(kNewsCount, static_cast<u32>(n) + 1);
}

// ---- boards

std::optional<MessageBoards> MessageBoards::load(const Vfs& vfs, std::string* error)
{
    MessageBoards all;
    for (std::size_t b = 0; b < kBoardPlaces.size(); ++b) {
        const auto file = vfs.load(kBoardPlaces[b].entry, error);
        if (!file) return std::nullopt;
        const ByteSpan bytes(*file);
        const std::size_t n = static_cast<std::size_t>(kBoardPlaces[b].posts);
        if (bytes.size() < 16 * n) {
            if (error) *error = "a board's posts: too short";
            return std::nullopt;
        }
        for (std::size_t i = 0; i < n; ++i) {
            const std::size_t at = 16 * i;
            all.posts_[b].push_back({word_at(bytes, at) != 0, (word_at(bytes, at + 4) & 8u) != 0, half_at(bytes, at + 8), half_at(bytes, at + 10),
                                     half_at(bytes, at + 12)});
        }
    }
    return all;
}

int MessageBoards::posts(int board) { return place(board).posts; }
u32 MessageBoards::at(int board, int post) { return kPosts + place(board).at + kPostBytes * static_cast<u32>(post); }
MessageBoards::State MessageBoards::state(const SaveState& s, int board, int post) { return static_cast<State>(s.bytes_[at(board, post)]); }

void MessageBoards::mark_read(SaveState& s, int board, int post)
{
    if (s.bytes_[at(board, post)] == kNew) s.bytes_[at(board, post)] = kRead;
}

void MessageBoards::mark_answered(SaveState& s, int board, int post) { s.bytes_[at(board, post)] = kAnswered; }

int MessageBoards::unread(const SaveState& s, int board)
{
    int n = 0;
    for (int i = 0; i < posts(board); ++i) n += state(s, board, i) == kNew;
    return n;
}

std::vector<MessageBoards::Shown> MessageBoards::list(const SaveState& s, int board) const
{
    const std::vector<Post>& posts = posts_[static_cast<std::size_t>(std::clamp(board, 0, kBoards - 1))];
    const auto day_of = [&](int i) { return static_cast<i32>(s.word(at(board, i) + 4)); };
    std::vector<Shown> out;
    for (int i = 0; i < static_cast<int>(posts.size()); ++i)
        if (s.bytes_[at(board, i)] != kNone) out.push_back({i, day_of(i), state(s, board, i), posts[static_cast<std::size_t>(i)]});
    // A thread's posts stand together on the disc, its first one before the others
    const auto root = [&](int i) {
        while (i > 0 && posts[static_cast<std::size_t>(i)].depth != 0) --i;
        return i;
    };
    std::stable_sort(out.begin(), out.end(), [&](const Shown& a, const Shown& b) {
        const int ra = root(a.index), rb = root(b.index);
        if (ra == rb) return a.post.depth < b.post.depth;
        const int da = std::min(day_of(ra), 999), db = std::min(day_of(rb), 999);
        return da != db ? da > db : ra < rb;
    });
    return out;
}

// ---- letters

std::optional<std::vector<Mailbox::Info>> Mailbox::load(const Vfs& vfs, std::string* error)
{
    const auto file = vfs.load(kLettersEntry, error);
    if (!file) return std::nullopt;
    const ByteSpan bytes(*file);
    if (bytes.size() < 12 * static_cast<std::size_t>(kLetters)) {
        if (error) *error = "the letters: too short";
        return std::nullopt;
    }
    std::vector<Info> all;
    for (std::size_t i = 0; i < static_cast<std::size_t>(kLetters); ++i) {
        Info n;
        n.flags = bytes[12 * i];
        n.driver = static_cast<i32>(word_at(bytes, 12 * i + 4));
        for (std::size_t k = 0; k < n.kinds.size(); ++k) n.kinds[k] = static_cast<std::int8_t>(bytes[12 * i + 8 + k]);
        all.push_back(n);
    }
    return all;
}

std::vector<int> Mailbox::nodes(const SaveState& s, int box)
{
    const u32 b = kMail + kMailBytes * static_cast<u32>(box);
    std::vector<int> out;
    int node = s.half(b + kFirst);
    for (int i = 0; i < std::min<int>(s.half(b + kCount), kMost) && node >= 0 && node < kNodes; ++i) {
        out.push_back(node);
        node = s.half(b + 4 * static_cast<u32>(node));
    }
    return out;
}

u32 Mailbox::record(const SaveState& s, int box, int index)
{
    const u32 b = kMail + kMailBytes * static_cast<u32>(box);
    const u32 node = static_cast<u32>(nodes(s, box)[static_cast<std::size_t>(index)]);
    return b + kLetters0 + kLetterBytes * static_cast<u32>(std::clamp<int>(s.half(b + 4 * node + 2), 0, kNodes - 1));
}

std::vector<Mailbox::Letter> Mailbox::letters(const SaveState& s, int box)
{
    std::vector<Letter> out;
    const int n = static_cast<int>(nodes(s, box).size());
    for (int i = 0; i < n; ++i) {
        const u32 at = record(s, box, i);
        Letter l;
        l.state = static_cast<State>(s.bytes_[at]);
        l.flags = s.bytes_[at + 2];
        l.day = static_cast<i32>(s.word(at + 4));
        l.id = std::clamp(static_cast<i32>(s.word(at + 8)), 0, kLetters - 1);
        for (u32 k = 0; k < std::min<u32>(s.bytes_[at + 1], kSections); ++k) {
            const u32 from = at + 12 + 16 * k;
            l.sections.push_back({static_cast<i32>(s.word(from)), {s.word(from + 4), s.word(from + 8), s.word(from + 12)}});
        }
        out.push_back(std::move(l));
    }
    return out;
}

int Mailbox::unread(const SaveState& s, int box)
{
    int n = 0;
    for (const Letter& l : letters(s, box)) n += l.state == kNew;
    return n;
}

bool Mailbox::accepted(const SaveState& s, int id)
{
    const std::vector<Letter> all = letters(s, kImportant);
    return std::any_of(all.begin(), all.end(), [&](const Letter& l) { return l.id == id && l.state == kAccepted; });
}

void Mailbox::mark_read(SaveState& s, int box, int index)
{
    const u32 at = record(s, box, index);
    if (s.bytes_[at] == kNew) s.bytes_[at] = kRead;
}

void Mailbox::accept(SaveState& s, int box, int index)
{
    const u32 at = record(s, box, index);
    s.bytes_[at] = kAccepted;
    const int id = static_cast<i32>(s.word(at + 8));
    if (id >= 118 && id <= 120) SponsorTeam::accept(s);
}

void Mailbox::remove(SaveState& s, int box, int index)
{
    const u32 b = kMail + kMailBytes * static_cast<u32>(box);
    const std::vector<int> all = nodes(s, box);
    if (index < 0 || index >= static_cast<int>(all.size())) return;
    const int node = all[static_cast<std::size_t>(index)];
    const u32 link = index > 0 ? b + 4 * static_cast<u32>(all[static_cast<std::size_t>(index) - 1]) : b + kFirst;
    s.set_half(link, s.half(b + 4 * static_cast<u32>(node)));
    s.set_half(b + 4 * static_cast<u32>(node), s.half(b + kFree));
    s.set_half(b + kFree, static_cast<i16>(node));
    s.set_half(b + kCount, static_cast<i16>(s.half(b + kCount) - 1));
}

u32 Mailbox::value(const SaveState& s, int kind)
{
    constexpr u32 kAll = 0x28, kWeek = 0xBC0, kRanks = kWeek + 12; // won and two kinds of lost for each rank
    const auto whole = [&](u32 at) { return static_cast<u32>(s.half(at)); };
    const auto driver = [&](u32 at) { return static_cast<u32>(s.half(at)); };
    const auto rank = [&](u32 of, u32 which, u32 how) { return s.word(of + 12 * which + 4 * how); };
    // Of the second rank's races, but over the count of the third's: the original's slip. Both are taken twice there.
    const auto share = [&](u32 how) {
        const auto entered = static_cast<float>(2 * static_cast<i32>(rank(kAll, 2, 0) + rank(kAll, 2, 1) + rank(kAll, 2, 2)));
        return std::bit_cast<u32>(ee::div(ee::mul(100.0f, static_cast<float>(2 * static_cast<i32>(rank(kAll, 1, how)))), entered));
    };
    const auto car = [](const std::vector<u8>& r) { return r.size() > 9 ? static_cast<u32>(r[8] | r[9] << 8) : 0u; };
    // SponsorTeam's, which has the drivers' rows and the cars: the courses of the last Devils and Kingdom Twelve (32, 35, 38, 41),
    // torques and powers (27, 28, 30, 31).
    switch (kind) {
    case 1: return static_cast<u32>(s.bytes_[0x17] | s.bytes_[0x18] << 16); // the week's titles
    case 2: return whole(kWeek + 128);
    case 3: return whole(kWeek + 8);  // the week's battles won
    case 4: return whole(kWeek + 10); // and lost
    case 5: return rank(kRanks, 2, 0);
    case 6: return rank(kRanks, 1, 0);
    case 7: return rank(kRanks, 0, 0);
    case 8: return s.word(kWeek + 116);
    case 9: return s.word(kWeek + 112);
    case 10: return s.word(kWeek + 124);
    case 11: return s.word(kWeek + 92);
    case 12: return s.word(kWeek + 120);
    case 13: return s.word(kWeek + 104);
    case 14: return s.word(0xC74);
    case 15: return share(0);
    case 16: return share(1);
    case 17: return share(2);
    case 18: return rank(kAll, 1, 0) + rank(kAll, 1, 1) + rank(kAll, 1, 2);
    case 19: return rank(kAll, 2, 0) + rank(kAll, 2, 1) + rank(kAll, 2, 2);
    case 20: return rank(kAll, 2, 0);
    case 21: return rank(kAll, 2, 2) + rank(kAll, 2, 1);
    case 22: return rank(kAll, 1, 0);
    case 23: return rank(kAll, 1, 2) + rank(kAll, 2, 1);
    case 25: return s.word(kWeek + 100);
    case 26: return car(s.driven_record());
    case 29: return car(s.team_car());
    case 33:
    case 34: return driver(0xC70); // the last Devil beaten
    case 36:
    case 37: return driver(0xC6C); // the last of Kingdom Twelve
    case 39:
    case 40: return driver(0xC72); // and those last lost to
    case 42:
    case 43: return driver(0xC6E);
    case 44: return s.bytes_[0x566E]; // where the sponsors' team is met
    case 45: return whole(0x60);      // today's battles
    case 46: return whole(0x62);
    case 47: return whole(0x24); // all of them
    case 48: return whole(0x26);
    default: return 0;
    }
}

Mailbox::Section Mailbox::section(const SaveState& s, int part, const std::array<int, kArguments>& kinds)
{
    Section out{part, {}};
    for (std::size_t k = 0; k < kinds.size(); ++k) out.values[k] = value(s, kinds[k]);
    return out;
}

void Mailbox::deliver(SaveState& s, const Info& info, int id) { deliver(s, info, id, {section(s, 0, info.kinds)}, info.box()); }

void Mailbox::deliver(SaveState& s, const Info& info, int id, const std::vector<Section>& sections, int box)
{
    const u32 b = kMail + kMailBytes * static_cast<u32>(box);
    std::vector<Letter> there = letters(s, box);
    if (static_cast<int>(there.size()) >= kMost) {
        int goes = static_cast<int>(there.size()) - 1;
        while (goes > 0 && there[static_cast<std::size_t>(goes)].state == kNew) --goes;
        if (there[static_cast<std::size_t>(goes)].state == kNew) goes = static_cast<int>(there.size()) - 1;
        remove(s, box, goes);
    }
    const int node = s.half(b + kFree);
    if (node < 0 || node >= kNodes) return;
    const u32 n = b + 4 * static_cast<u32>(node);
    s.set_half(b + kFree, s.half(n));
    s.set_half(n, s.half(b + kFirst));
    s.set_half(b + kFirst, static_cast<i16>(node));
    s.set_half(b + kCount, static_cast<i16>(s.half(b + kCount) + 1));
    const u32 at = record(s, box, 0);
    std::fill_n(s.bytes_.begin() + at, kLetterBytes, u8{0});
    s.bytes_[at + 1] = static_cast<u8>(sections.size());
    s.bytes_[at + 2] = info.flags;
    s.set_word(at + 4, s.word(SaveState::kDayOffset));
    s.set_word(at + 8, static_cast<u32>(id));
    u32 to = at + 12;
    for (const Section& n : sections) {
        s.set_word(to, static_cast<u32>(n.part));
        for (const u32 v : n.values) s.set_word(to += 4, v);
        to += 4;
    }
}

void Mailbox::note(SaveState& s, int id)
{
    const u32 at = kMailHad + 4 * static_cast<u32>(id >> 5);
    s.set_word(at, s.word(at) | 1u << (id & 31));
}

void Mailbox::lapse(SaveState& s, int id)
{
    for (int box = 0; box < kBoxes; ++box) {
        const std::vector<Letter> all = letters(s, box);
        const auto it = std::find_if(all.begin(), all.end(), [&](const Letter& l) { return l.id == id; });
        if (it != all.end()) s.bytes_[record(s, box, static_cast<int>(it - all.begin())) + 2] &= static_cast<u8>(~Info::kChallenge);
    }
}

bool Mailbox::whole(const SaveState& s, int box)
{
    const u32 b = kMail + kMailBytes * static_cast<u32>(box);
    std::array<bool, kNodes> node_seen{}, place_seen{};
    // How many nodes a chain has, −1 if it leaves the box or meets a node or a letter's place again
    const auto length = [&](u32 link) {
        int n = 0;
        for (int node = s.half(link); node != -1; node = s.half(b + 4 * static_cast<u32>(node)), ++n) {
            if (node < 0 || node >= kNodes || node_seen[static_cast<std::size_t>(node)]) return -1;
            const int at = s.half(b + 4 * static_cast<u32>(node) + 2);
            if (at < 0 || at >= kNodes || place_seen[static_cast<std::size_t>(at)]) return -1;
            node_seen[static_cast<std::size_t>(node)] = place_seen[static_cast<std::size_t>(at)] = true;
        }
        return n;
    };
    if (s.half(b + kFree + 2) != -1 || s.half(b + kFirst + 2) != -1) return false;
    const int used = length(b + kFirst);
    return used >= 0 && used == s.half(b + kCount) && length(b + kFree) == kNodes - used;
}

bool Mailbox::mended(const SaveState& s) { return s.half(kMail + kMended) == 1 && whole(s, kImportant) && whole(s, kNormal); }

void Mailbox::mend(SaveState& s, const std::vector<Info>& infos)
{
    if (mended(s)) return;
    const auto had = [&](u32 id) { return (s.word(kMailHad + 4 * (id >> 5)) >> (id & 31) & 1u) != 0; };
    const bool broken = !whole(s, kImportant) || !whole(s, kNormal);
    // The letters of this game that a broken box still leads to, the latest first
    std::array<std::vector<std::vector<u8>>, kBoxes> kept;
    if (broken)
        for (int box = 0; box < kBoxes; ++box) {
            const u32 b = kMail + kMailBytes * static_cast<u32>(box);
            std::array<bool, kNodes> seen{};
            for (const int node : nodes(s, box)) {
                if (std::exchange(seen[static_cast<std::size_t>(node)], true)) break; // the chain goes round
                const int place = s.half(b + 4 * static_cast<u32>(node) + 2);
                if (place < 0 || place >= kNodes) continue;
                const u32 at = b + kLetters0 + kLetterBytes * static_cast<u32>(place), day = s.word(at + 4), id = s.word(at + 8);
                const int parts = s.bytes_[at + 1];
                // Others are empty or an earlier game's. The weekly letters aren't noted.
                if (parts < 1 || parts > kSections || day < 1 || day > s.word(SaveState::kDayOffset)) continue;
                if (id >= static_cast<u32>(kLetters) || (id < static_cast<u32>(kFirstWeekly) && !had(id))) continue;
                kept[static_cast<std::size_t>(box)].emplace_back(s.bytes_.begin() + at, s.bytes_.begin() + at + kLetterBytes);
            }
        }
    std::vector<bool> there(infos.size(), false);
    const auto note_there = [&](u32 id) {
        if (id < there.size()) there[id] = true;
    };
    if (broken) {
        for (const auto& box : kept)
            for (const std::vector<u8>& l : box) note_there(word_at(l, 8));
        for (u32 box = 0; box < static_cast<u32>(kBoxes); ++box) s.clear_list(kMail + kMailBytes * box, kNodes);
    } else {
        for (int box = 0; box < kBoxes; ++box)
            for (const Letter& l : letters(s, box)) note_there(static_cast<u32>(l.id));
    }
    s.set_half(kMail + kMended, 1);
    for (std::size_t i = 0; i < std::min<std::size_t>(infos.size(), kFirstTeamDriver); ++i)
        if (had(static_cast<u32>(i)) && !there[i] && (broken || infos[i].challenge())) deliver(s, infos[i], static_cast<int>(i));
    // What was kept came after those that were missing, so it goes on top as it was.
    for (int box = 0; box < kBoxes; ++box) {
        const auto& letters = kept[static_cast<std::size_t>(box)];
        for (auto l = letters.rbegin(); l != letters.rend(); ++l) {
            deliver(s, Info{}, 0, {}, box);
            std::copy(l->begin(), l->end(), s.bytes_.begin() + record(s, box, 0));
        }
    }
}

} // namespace txrd2r
