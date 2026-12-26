// Streamed music: the track index (entry 3,026) and the ADPCM stream (entry 3,027) (docs/formats/music.md).
#pragma once

#include "base/bytes.hpp"
#include "formats/sound_bank.hpp"

#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

inline constexpr std::size_t kMusicIndexEntry = 3026, kMusicStreamEntry = 3027;
// The tracks from this number on aren't in the index: they are the front end's songs (sequence.md §1), whose banks, headers first, and
// then their notes start at this entry.
inline constexpr int kFirstSong = 71;
inline constexpr std::size_t kSongs = 4, kSongEntries = 3014;
// music.md §2: blocks of 0x2000 bytes per channel, left then right.
inline constexpr std::size_t kMusicInterleave = 0x2000;

struct MusicTrack {
    std::string name;
    u32 format = 0;     // 1 in every record
    u32 rate = 0;       // 44,100 or 48,000
    u32 size = 0;       // bytes of sound
    u32 allocated = 0;  // bytes reserved in the stream (size rounded up to 0x8000)
    u64 offset = 0;     // in the stream: the sum of the allocations before it
};

struct MusicIndex {
    std::vector<MusicTrack> tracks;
    static std::optional<MusicIndex> decode(const std::vector<u8>& data, std::string* error);
    // music.md §2: block `n` of a track (stereo). The last block is shorter; each channel gets half.
    static std::size_t block_count(const MusicTrack& t);
};

// Decodes one stereo block (2 × `half` bytes, left then right) into interleaved frames.
void decode_music_block(const u8* block, std::size_t half, AdpcmState& left, AdpcmState& right, std::vector<i16>& out);

} // namespace txrd2r
