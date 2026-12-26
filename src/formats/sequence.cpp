#include "formats/sequence.hpp"

#include <cstring>

namespace txrd2r {

namespace {

constexpr std::size_t kHeaderChunk = 16, kSongsOffset = 0x14; // the chunk of the offsets, and the songs' own in it
constexpr u8 kLoopData = 6, kLoopCount = 38, kLoopMark = 99; // the controls that make a loop
constexpr u8 kMeta = 0xFF, kMetaEnd = 0x2F, kMetaTempo = 0x51;

} // namespace

std::optional<Sequence> Sequence::decode(const std::vector<u8>& d, std::string* error)
{
    const auto fail = [&](const char* why) -> std::optional<Sequence> {
        if (error) *error = why;
        return std::nullopt;
    };
    if (d.size() < 0x30 || std::memcmp(d.data(), "IECSsreV", 8) != 0 || std::memcmp(&d[kHeaderChunk], "IECSuqeS", 8) != 0) return fail("not a sequence");
    const std::size_t songs = read_le32(&d[kHeaderChunk + kSongsOffset]);
    if (songs > d.size() || d.size() - songs < 20 || std::memcmp(&d[songs], "IECSidiM", 8) != 0) return fail("sequence without a song");
    const std::size_t song = songs + read_le32(&d[songs + 16]); // the first; no file has more
    if (song > d.size() || d.size() - song < 6) return fail("sequence: a song out of the file");

    Sequence s;
    s.ticks_per_quarter = read_le16(&d[song + 4]);
    if (s.ticks_per_quarter == 0) return fail("sequence without a measure of time");
    std::size_t at = song + read_le32(&d[song]);
    bool whole = true;
    const auto next = [&]() -> u8 {
        if (at < d.size()) return d[at++];
        whole = false;
        return 0;
    };

    u32 tick = 0;
    u8 status = 0;
    bool at_once = false; // the last event said that the next comes with it
    int loop_mark = -1, loop = 0; // 0 a loop's start, 1 its end
    while (whole) {
        if (!at_once) {
            u32 wait = 0;
            u8 b = 0;
            do {
                b = next();
                wait = wait << 7 | (b & 0x7Fu);
            } while (whole && (b & 0x80) != 0);
            tick += wait;
        }
        at_once = false;
        if (at < d.size() && (d[at] & 0x80) != 0) status = d[at++];
        SequenceEvent e{tick, SequenceEvent::Kind::NoteOff, static_cast<u8>(status & 0x0F), 0, 0};
        if (status == kMeta) {
            const u8 what = next(), size = next();
            u32 value = 0;
            for (int i = 0; i < size; ++i) value = value << 8 | next();
            if (!whole) break;
            if (what == kMetaEnd) {
                s.length = tick;
                return s;
            }
            if (what != kMetaTempo || size != 3 || value == 0) continue;
            e.kind = SequenceEvent::Kind::Tempo;
            e.value = static_cast<int>(value);
            s.events.push_back(e);
            continue;
        }

        const int kind = status >> 4;
        const bool one = kind == 0x8 || kind == 0xC || kind == 0xD;
        const u8 first = next(), second = one ? first : next();
        at_once = (second & 0x80) != 0;
        e.number = first & 0x7F;
        e.value = second & 0x7F;
        switch (kind) {
        case 0x8: break;
        case 0x9: e.kind = SequenceEvent::Kind::NoteOn; break;
        case 0xC: e.kind = SequenceEvent::Kind::Program; break;
        case 0xE:
            e.kind = SequenceEvent::Kind::Bend;
            e.value = (second & 0x7F) << 7 | (first & 0x7F);
            break;
        case 0xB:
            e.kind = SequenceEvent::Kind::Control;
            if (e.number == kLoopMark) {
                loop_mark = e.value;
                continue;
            }
            // Its number follows a loop's mark; an end has the count after that, 0 for ever, and there are no others.
            if (e.number == kLoopData && loop_mark >= 0) {
                loop = e.value;
                if (loop_mark != 0) continue;
                e.kind = SequenceEvent::Kind::LoopStart;
                e.number = static_cast<u8>(loop);
                loop_mark = -1;
            } else if (e.number == kLoopCount && loop_mark == 1) {
                loop_mark = -1;
                if (e.value != 0) continue;
                e.kind = SequenceEvent::Kind::LoopEnd;
                e.number = static_cast<u8>(loop);
            }
            break;
        default: return fail("sequence: an unknown event");
        }
        s.events.push_back(e);
    }
    return fail("sequence without an end");
}

} // namespace txrd2r
