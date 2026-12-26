#include "game/connection_net.hpp"

#include "save/save_state.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <ctime>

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
    if (id >= 118 && id <= 120) s.bytes_[0x566D] = s.bytes_[0x566D] == 4 ? 5 : 7; // the sponsors' team waits for the battle (0x233AD0)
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
    // The disc's letters ask for these alone; the parts of the weekly ones have more, which go with the team that writes them
    switch (kind) {
    case 29: return static_cast<u32>(s.half(0x568C)); // the car of the sponsors' team
    case 44: return s.bytes_[0x566E];                 // where it is met
    case 47: return static_cast<u32>(s.half(0x24));   // battles won
    case 48: return static_cast<u32>(s.half(0x26));   // and lost
    default: return 0;
    }
}

void Mailbox::deliver(SaveState& s, const Info& info, int id)
{
    const int box = info.box();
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
    s.bytes_[at + 1] = 1;
    s.bytes_[at + 2] = info.flags;
    s.set_word(at + 4, s.word(SaveState::kDayOffset));
    s.set_word(at + 8, static_cast<u32>(id));
    for (std::size_t k = 0; k < info.kinds.size(); ++k) s.set_word(at + 16 + 4 * static_cast<u32>(k), value(s, info.kinds[k]));
}

bool Mailbox::mended(const SaveState& s) { return s.half(kMail + kMended) == 1; }

void Mailbox::mend(SaveState& s, const std::vector<Info>& infos)
{
    if (mended(s)) return;
    // The original's lists have −1 beside both of their ends; the port's own had them somewhere else
    const bool ours = s.half(kMail + kFree + 2) != -1 || s.half(kMail + kFirst + 2) != -1;
    if (ours)
        for (u32 box = 0; box < static_cast<u32>(kBoxes); ++box) s.clear_list(kMail + kMailBytes * box, kNodes);
    s.set_half(kMail + kMended, 1);
    std::vector<bool> there(infos.size(), false);
    for (int box = 0; box < kBoxes; ++box)
        for (const Letter& l : letters(s, box))
            if (static_cast<std::size_t>(l.id) < there.size()) there[static_cast<std::size_t>(l.id)] = true;
    for (std::size_t i = 0; i < std::min<std::size_t>(infos.size(), kFirstTeamDriver); ++i) {
        const bool had = (s.word(kMailHad + 4 * static_cast<u32>(i >> 5)) >> (i & 31) & 1u) != 0;
        if (had && !there[i] && (ours || infos[i].challenge())) deliver(s, infos[i], static_cast<int>(i));
    }
}

} // namespace txrd2r
