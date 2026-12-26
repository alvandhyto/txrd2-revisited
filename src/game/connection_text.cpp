#include "game/connection_text.hpp"

#include "save/save_state.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <bit>

namespace txrd2r {

namespace {

constexpr u32 kNewsNumber = 3749, kNewsTime = 3750, kNews = 4394, kFirstWeekday = 3755, kNameAndSurname = 3795, kDriver = 1728, kRival = 1087,
              kCar = 22, kCourse = 713, kNewLine = 3794, kSubject = 4013, kSender = 4140, kLetter = 4267;
constexpr int kMostDays = 999, kFirstPalette = 0, kSlashPalette = 5, kLastPalette = 4;
constexpr std::array<u32, 3> kWeeklyEntry{3128, 3129, 3130}, kWeeklyPart{10113, 10014, 9915};

// 0x3DB980, 0x3DB9D0, 0x3DBA20, and 0x282F40 for the first
struct BoardStrings {
    u32 subject, writer, words;
};
constexpr std::array<BoardStrings, MessageBoards::kBoards> kBoardStrings{
    {{9641, 9367, 9093}, {9042, 8991, 8940}, {8885, 8830, 8775}, {8716, 8657, 8598}, {8540, 8482, 8424}, {8362, 8300, 8238}, {8175, 8112, 8049},
     {7979, 7909, 7839}, {7772, 7705, 7638}, {7413, 7356, 7299}, {7582, 7526, 7470}, {7235, 7171, 7107}, {7078, 7049, 7020}, {6989, 6958, 6927},
     {6898, 6869, 6840}, {6812, 6784, 6756}, {6739, 6722, 6705}, {6677, 6649, 6621}, {6528, 6507, 6486}, {6597, 6573, 6549}}};

const BoardStrings& strings(int board) { return kBoardStrings[static_cast<std::size_t>(std::clamp(board, 0, MessageBoards::kBoards - 1))]; }

std::vector<u16> with_surname(const TextBank& bank, const std::vector<u16>& name, int driver)
{
    return format_text(bank.string(kNameAndSurname), {TextArg::num(kFirstPalette), TextArg::str(name), TextArg::num(kSlashPalette),
                                                     TextArg::num(kLastPalette), TextArg::str(bank.string(kDriver + static_cast<u32>(driver)))});
}

// 0x31B1A0, 0x31B130
TextArg argument(const TextBank& bank, const SaveState& save, int kind, u32 value)
{
    switch (kind) {
    case 0: return TextArg::str(ascii_to_glyphs(save.player_name()));
    case 1: { // the week's two titles
        constexpr u32 kFirstTitle = 1616, kSecondTitle = 1672, kBetween = 816;
        std::vector<u16> both = bank.string(kFirstTitle + (value & 0xFFFF));
        for (const u32 more : {kBetween, kSecondTitle + (value >> 16)}) both.insert(both.end(), bank.string(more).begin(), bank.string(more).end());
        return TextArg::str(std::move(both));
    }
    case 26:
    case 29: return TextArg::str(bank.string(kCar + value));
    case 32:
    case 35:
    case 38:
    case 41:
    case 44: return TextArg::str(bank.string(kCourse + ConnectionText::course_order(static_cast<int>(value))));
    case 33:
    case 36:
    case 39:
    case 42: return TextArg::str(bank.string(kDriver + value));
    case 34:
    case 37:
    case 40:
    case 43: return TextArg::str(bank.string(kRival + value));
    case 15:
    case 16:
    case 17:
    case 27:
    case 28:
    case 30:
    case 31: return TextArg::real(std::bit_cast<float>(value));
    default: return TextArg::num(static_cast<i32>(value));
    }
}


} // namespace

std::vector<u16> ConnectionText::filled(const TextBank& bank, const SaveState& save, u32 string, const std::array<int, Mailbox::kArguments>& kinds,
                                         const std::array<u32, Mailbox::kArguments>& values)
{
    std::vector<TextArg> args;
    for (std::size_t i = 0; i < kinds.size(); ++i)
        if (kinds[i] >= 0) args.push_back(argument(bank, save, kinds[i], values[i]));
    return format_text(bank.string(string), args);
}

std::optional<ConnectionText> ConnectionText::load(const Vfs& vfs, std::string* error)
{
    ConnectionText t;
    for (std::size_t k = 0; k < kWeeklyEntry.size(); ++k) {
        const auto file = vfs.load(kWeeklyEntry[k], error);
        if (!file) return std::nullopt;
        if (file->size() < static_cast<std::size_t>(kWeeklyParts * Mailbox::kArguments)) {
            if (error) *error = "the weekly letters' parts: too short";
            return std::nullopt;
        }
        for (std::size_t p = 0; p < static_cast<std::size_t>(kWeeklyParts); ++p) {
            std::array<int, Mailbox::kArguments> kinds{};
            for (std::size_t i = 0; i < kinds.size(); ++i) kinds[i] = static_cast<std::int8_t>((*file)[p * kinds.size() + i]);
            t.parts_[k].push_back(kinds);
        }
    }
    return t;
}

std::vector<u16> ConnectionText::day(const TextBank& bank, int day)
{
    const int d = std::clamp(day, 1, kMostDays);
    return format_text(bank.string(kFirstWeekday + static_cast<u32>((d - 1) % 7)), {TextArg::num(kFirstPalette), TextArg::num(d), TextArg::num(kLastPalette)});
}

std::vector<u16> ConnectionText::news_number(const TextBank& bank, const NewsList::Item& n)
{
    return format_text(bank.string(kNewsNumber), {TextArg::num(n.number + 1)});
}
std::vector<u16> ConnectionText::news_time(const TextBank& bank, const NewsList::Item& n)
{
    return format_text(bank.string(kNewsTime), {TextArg::num(n.year), TextArg::num(n.month), TextArg::num(n.day), TextArg::num(n.hour), TextArg::num(n.minute)});
}
const std::vector<u16>& ConnectionText::news_words(const TextBank& bank, const NewsList::Item& n) { return bank.string(kNews + static_cast<u32>(n.number)); }

const std::vector<u16>& ConnectionText::post_subject(const TextBank& bank, int board, int post) { return bank.string(strings(board).subject + static_cast<u32>(post)); }
const std::vector<u16>& ConnectionText::post_words(const TextBank& bank, int board, int post) { return bank.string(strings(board).words + static_cast<u32>(post)); }
std::vector<u16> ConnectionText::post_writer(const TextBank& bank, const SaveState& save, int board, int post, const MessageBoards::Post& info)
{
    if (info.by_player) return ascii_to_glyphs(save.player_name());
    const std::vector<u16>& name = bank.string(strings(board).writer + static_cast<u32>(post));
    return info.driver < 0 ? name : with_surname(bank, name, info.driver);
}

const std::vector<u16>& ConnectionText::letter_subject(const TextBank& bank, int id) { return bank.string(kSubject + static_cast<u32>(id)); }
std::vector<u16> ConnectionText::letter_sender(const TextBank& bank, int id, const Mailbox::Info& info)
{
    constexpr std::array<int, 3> kTeamDrivers{447, 467, 487};
    const int driver = id >= Mailbox::kFirstTeamDriver ? kTeamDrivers[static_cast<std::size_t>((id - Mailbox::kFirstTeamDriver) % 3)] : info.driver;
    const std::vector<u16>& name = bank.string(kSender + static_cast<u32>(id));
    return driver < 0 ? name : with_surname(bank, name, driver);
}
std::vector<u16> ConnectionText::letter_words(const TextBank& bank, const SaveState& save, const Mailbox::Letter& letter, const Mailbox::Info& info) const
{
    if (letter.sections.empty()) return {};
    if (letter.id < Mailbox::kFirstWeekly) return filled(bank, save, kLetter + static_cast<u32>(letter.id), info.kinds, letter.sections.front().values);
    const auto who = static_cast<std::size_t>(std::clamp(letter.id - Mailbox::kFirstWeekly, 0, 2));
    std::vector<u16> all;
    for (const Mailbox::Section& section : letter.sections) {
        if (section.part < 0 || section.part >= kWeeklyParts) continue;
        if (!all.empty()) {
            const std::vector<u16>& line = bank.string(kNewLine);
            all.insert(all.end(), line.begin(), line.end());
        }
        const auto part = static_cast<std::size_t>(section.part);
        const std::vector<u16> more = filled(bank, save, kWeeklyPart[who] + static_cast<u32>(section.part), parts_[who][part], section.values);
        all.insert(all.end(), more.begin(), more.end());
    }
    return all;
}

int ConnectionText::lines(const std::vector<u16>& text) { return 1 + static_cast<int>(std::count(text.begin(), text.end(), kTextNewLine)); }

std::vector<u16> ConnectionText::from_line(const std::vector<u16>& text, int first, int most)
{
    std::vector<u16> out;
    int line = 0;
    for (const u16 g : text) {
        if (g == kTextNewLine && ++line >= first + most) break;
        if (line >= first && !(g == kTextNewLine && line == first)) out.push_back(g);
    }
    return out;
}

u32 ConnectionText::course_order(int course)
{
    constexpr std::array<u8, 21> kOrder{1, 9, 0, 4, 10, 3, 12, 2, 6, 5, 11, 20, 13, 14, 15, 16, 18, 19, 17, 7, 8};
    return kOrder[static_cast<std::size_t>(std::clamp(course, 0, static_cast<int>(kOrder.size()) - 1))];
}

} // namespace txrd2r
