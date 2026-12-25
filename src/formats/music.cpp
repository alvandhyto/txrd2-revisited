#include "formats/music.hpp"

#include <algorithm>
#include <cstring>

namespace txrd2r {

std::optional<MusicIndex> MusicIndex::decode(const std::vector<u8>& d, std::string* error)
{
    auto fail = [&](const char* why) -> std::optional<MusicIndex> {
        if (error) *error = why;
        return std::nullopt;
    };
    // music.md §1: 16-byte header (count at +8), then 80-byte records.
    if (d.size() < 16) return fail("music index too short");
    const u32 count = read_le32(&d[8]);
    if (count == 0 || 16 + static_cast<u64>(count) * 80 > d.size()) return fail("bad music index count");
    MusicIndex idx;
    u64 offset = 0;
    for (u32 i = 0; i < count; ++i) {
        const u8* p = &d[16 + 80 * i];
        MusicTrack t;
        t.format = read_le32(p);
        t.rate = read_le32(p + 4);
        t.size = read_le32(p + 8);
        t.allocated = read_le32(p + 12);
        const char* name = reinterpret_cast<const char*>(p + 16);
        t.name.assign(name, strnlen(name, 64));
        t.offset = offset;
        offset += t.allocated;
        if (t.size > t.allocated) return fail("track larger than its allocation");
        idx.tracks.push_back(std::move(t));
    }
    return idx;
}

std::size_t MusicIndex::block_count(const MusicTrack& t)
{
    return (t.size + 2 * kMusicInterleave - 1) / (2 * kMusicInterleave);
}

void decode_music_block(const u8* block, std::size_t half, AdpcmState& left, AdpcmState& right, std::vector<i16>& out)
{
    std::vector<i16> l, r;
    decode_adpcm(block, half, left, l);
    decode_adpcm(block + half, half, right, r);
    const std::size_t n = std::min(l.size(), r.size());
    for (std::size_t i = 0; i < n; ++i) {
        out.push_back(l[i]);
        out.push_back(r[i]);
    }
}

} // namespace txrd2r
