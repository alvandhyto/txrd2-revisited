// Sound banks: an HD header with a BD body of ADPCM sounds (docs/formats/sound_bank.md).
#pragma once

#include "base/bytes.hpp"

#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

struct BankVag {
    u32 offset = 0; // in the body
    u32 size = 0;
    u32 sample_rate = 44100;
    bool loop = false;
};

struct BankSample {
    i32 vag = -1;
    u8 base_note = 60;
    u8 pan = 0x40;
    i8 detune = 0;      // in 1/128 of a semitone
    u8 volume = 0x7F;
    u16 fade = 0;       // the sound chip's own word for what follows the sustained level
    bool echoes = false; // it goes into the sound chip's effect as well
};

struct BankSplit {
    i32 sample_set = -1;
    u8 note_low = 0, note_high = 127;
    u8 volume = 0x7F, pan = 0x40;
    i8 transpose = 0, detune = 0;   // semitones, 1/128 of one
    u16 bend_down = 0, bend_up = 0; // how far the pitch bend goes, in 1/128 of a semitone
};

struct BankProgram {
    bool present = false;
    u8 volume = 0x7F, pan = 0x40;
    std::vector<BankSplit> splits;
};

struct SoundBank {
    std::vector<BankVag> vags;
    std::vector<BankSample> samples;               // index −1 entries have vag = −1
    std::vector<std::vector<i32>> sample_sets;      // sample indices
    std::vector<BankProgram> programs;

    // `body_size` is the BD's size, for the last sound's length.
    static std::optional<SoundBank> decode(const std::vector<u8>& hd, std::size_t body_size, std::string* error);
};

// The synthesizer that plays the banks (sound_bank.md §4), in its own integers.
inline constexpr int kBendCentre = 8192;       // of 0 … 16,383
inline constexpr int kFullLevel = 0x3FFF;      // of a voice, and of the music
inline constexpr int kSoundPort = 0x180;       // the level of every sound channel with SFX VOLUME right up
struct VoiceLevels {
    int left = 0, right = 0;                   // 0 … kFullLevel
};
struct NoteVolumes {
    int velocity = 127;                        // 0 … 127, fixed when the note starts
    int note = 127, channel = 127;             // 0 … 127, may change while it sounds
    int port = kSoundPort;
    int pan = 0x40;                            // of the note, 0 … 127
};
VoiceLevels voice_levels(const BankProgram& program, const BankSplit& split, const BankSample& sample, const NoteVolumes& volumes);
// How much faster than recorded the sample runs.
double voice_pitch(const BankSplit& split, const BankSample& sample, int note, int bend = kBendCentre);
// How long a voice takes from full to silence once its note ends, s; nothing when it falls in the other, curved way.
std::optional<float> release_time(const BankSample& sample);
// How long a held note takes to get to 1/e of its level as it goes on; nothing when it keeps it.
std::optional<float> sustain_time(const BankSample& sample);

// sound_bank.md §3: decodes ADPCM frames from `data` until a frame with the end flag or the end of the data.
std::vector<i16> decode_vag(const u8* data, std::size_t size);

// A sound that goes on: after its last sample comes the one at `loop`; −1 when it just ends.
struct LoopedSound {
    std::vector<i16> pcm;
    std::ptrdiff_t loop = -1;
};
LoopedSound decode_looped_vag(const u8* data, std::size_t size);

// The same ADPCM for streams (music.md): decodes every whole frame of `data`, ignoring flags, continuing from and
// updating `state` (the last two outputs), and appends to `out`.
struct AdpcmState {
    int s1 = 0, s2 = 0;
};
void decode_adpcm(const u8* data, std::size_t size, AdpcmState& state, std::vector<i16>& out);

} // namespace txrd2r
