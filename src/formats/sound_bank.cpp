#include "formats/sound_bank.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace txrd2r {

namespace {

// Finds a chunk by its tag (`IECS` + reversed name). Returns its offset or npos.
std::size_t find_chunk(const std::vector<u8>& d, const char* tag)
{
    const std::string want = std::string("IECS") + tag;
    for (std::size_t o = 0; o + 16 <= d.size(); o += 4)
        if (std::memcmp(&d[o], want.data(), 8) == 0) return o;
    return std::string::npos;
}

// The offset table of an indexed chunk: entry offsets from the chunk start, −1 for none (sound_bank.md §2).
std::vector<std::int64_t> chunk_entries(const std::vector<u8>& d, std::size_t chunk)
{
    std::vector<std::int64_t> out;
    if (chunk == std::string::npos || chunk + 16 > d.size()) return out;
    const u32 highest = read_le32(&d[chunk + 12]);
    for (u32 i = 0; i <= highest && chunk + 16 + 4 * (i + 1) <= d.size(); ++i) {
        const i32 off = static_cast<i32>(read_le32(&d[chunk + 16 + 4 * i]));
        out.push_back(off < 0 ? -1 : static_cast<std::int64_t>(chunk) + off);
    }
    return out;
}

} // namespace

std::optional<SoundBank> SoundBank::decode(const std::vector<u8>& d, std::size_t body_size, std::string* error)
{
    auto fail = [&](const char* why) -> std::optional<SoundBank> {
        if (error) *error = why;
        return std::nullopt;
    };
    if (d.size() < 16 || std::memcmp(d.data(), "IECSsreV", 8) != 0) return fail("not a sound bank header");
    SoundBank b;
    auto in = [&](std::int64_t o, std::size_t n) { return o >= 0 && static_cast<std::size_t>(o) + n <= d.size(); };

    for (const std::int64_t o : chunk_entries(d, find_chunk(d, "igaV"))) {
        BankVag v;
        if (in(o, 8)) {
            v.offset = read_le32(&d[o]);
            v.sample_rate = read_le16(&d[o + 4]);
            v.loop = d[o + 6] != 0;
        }
        b.vags.push_back(v);
    }
    for (std::size_t i = 0; i < b.vags.size(); ++i) {
        const u32 end = i + 1 < b.vags.size() ? b.vags[i + 1].offset : static_cast<u32>(body_size);
        b.vags[i].size = end > b.vags[i].offset ? end - b.vags[i].offset : 0;
    }

    for (const std::int64_t o : chunk_entries(d, find_chunk(d, "lpmS"))) {
        BankSample s;
        if (in(o, 42)) {
            s.vag = read_le16(&d[o]);
            s.base_note = d[o + 0x0B];
            s.detune = static_cast<i8>(d[o + 0x0C]);
            s.pan = d[o + 0x0D];
            s.volume = d[o + 0x10];
            s.fade = read_le16(&d[o + 0x14]);
            s.echoes = (d[o + 0x29] & 0x0C) != 0;
        }
        b.samples.push_back(s);
    }

    for (const std::int64_t o : chunk_entries(d, find_chunk(d, "tesS"))) {
        std::vector<i32> set;
        if (in(o, 4)) {
            const u8 count = d[o + 3];
            for (u8 k = 0; k < count && in(o + 4 + 2 * k, 2); ++k) set.push_back(read_le16(&d[o + 4 + 2 * k]));
        }
        b.sample_sets.push_back(std::move(set));
    }

    for (const std::int64_t o : chunk_entries(d, find_chunk(d, "gorP"))) {
        BankProgram p;
        if (in(o, 0x24)) {
            p.present = true;
            const u32 first = read_le32(&d[o]);
            const u8 count = d[o + 4], size = d[o + 5];
            p.volume = d[o + 6];
            p.pan = d[o + 7];
            for (u8 k = 0; k < count; ++k) {
                const std::int64_t s = o + first + static_cast<std::int64_t>(k) * size;
                if (!in(s, 0x14)) break;
                BankSplit sp;
                sp.sample_set = read_le16(&d[s]);
                sp.note_low = d[s + 2];
                sp.note_high = d[s + 4];
                sp.bend_down = read_le16(&d[s + 6]);
                sp.bend_up = read_le16(&d[s + 8]);
                sp.volume = d[s + 0x10];
                sp.pan = d[s + 0x11];
                sp.transpose = static_cast<i8>(d[s + 0x12]);
                sp.detune = static_cast<i8>(d[s + 0x13]);
                p.splits.push_back(sp);
            }
        }
        b.programs.push_back(std::move(p));
    }
    if (b.vags.empty() || b.programs.empty()) return fail("sound bank without sounds or programs");
    return b;
}

VoiceLevels voice_levels(const BankProgram& program, const BankSplit& split, const BankSample& sample, const NoteVolumes& v)
{
    const auto to_128 = [](int volume) { return std::clamp(volume, 0, 127) * 128 / 127; };
    const int start = program.volume * split.volume * sample.volume * std::clamp(v.velocity, 0, 127) >> 14;
    const int level = static_cast<int>(static_cast<std::int64_t>(to_128(v.channel) * to_128(v.note)) * start >> 14);
    const int loud = static_cast<int>(static_cast<std::int64_t>(v.port) * level >> 8);
    // Off the middle, the other side alone gets quieter.
    const int aside = std::clamp(program.pan + split.pan + sample.pan + v.pan - 4 * 0x40, -63, 63);
    const auto side = [&](int away) { return std::min(kFullLevel, loud * (away > 0 ? 128 * (63 - away) / 63 : 128) >> 7); };
    return {side(aside), side(-aside)};
}

double voice_pitch(const BankSplit& split, const BankSample& sample, int note, int bend)
{
    const int off = std::clamp(bend, 0, 2 * kBendCentre - 1) - kBendCentre;
    const int fine = off * (off < 0 ? split.bend_down : split.bend_up) / kBendCentre;
    return std::exp2(((note + split.transpose - sample.base_note) * 128 + split.detune + sample.detune + fine) / (12.0 * 128));
}

std::optional<float> release_time(const BankSample& sample)
{
    if (sample.fade & 0x20) return std::nullopt;
    const int rate = sample.fade & 0x1F; // each step twice as slow as the one before; 11 takes 8 of 32,768 a sample
    return std::ldexp(32768.0f / 8, rate - 11) / 48000.0f;
}

std::optional<float> sustain_time(const BankSample& sample)
{
    // Bit 15 the curved way, bit 14 downwards, bits 8 to 12 a rate as above, bits 6 and 7 the step, 8 less this many.
    if ((sample.fade & 0xC000) != 0xC000) return std::nullopt;
    const int rate = sample.fade >> 8 & 0x1F, step = 8 - (sample.fade >> 6 & 3);
    return std::ldexp(32768.0f / static_cast<float>(step), rate - 11) / 48000.0f;
}

namespace {

constexpr int kFilter[5][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}};

// One 16-byte frame into 28 samples (sound_bank.md §3).
void decode_frame(const u8* p, int& s1, int& s2, std::vector<i16>& out)
{
    const int filter = std::min(p[0] >> 4, 4);
    const int shift = p[0] & 0x0F;
    for (int i = 0; i < 28; ++i) {
        const int nib = (p[2 + i / 2] >> ((i & 1) * 4)) & 0x0F;
        const int sample = static_cast<i16>(static_cast<u16>(nib << 12)) >> shift;
        int v = sample + ((s1 * kFilter[filter][0] + s2 * kFilter[filter][1] + 32) >> 6);
        v = std::clamp(v, -32768, 32767);
        out.push_back(static_cast<i16>(v));
        s2 = s1;
        s1 = v;
    }
}

} // namespace

void decode_adpcm(const u8* data, std::size_t size, AdpcmState& state, std::vector<i16>& out)
{
    for (std::size_t f = 0; f + 16 <= size; f += 16) decode_frame(data + f, state.s1, state.s2, out);
}

std::vector<i16> decode_vag(const u8* data, std::size_t size)
{
    std::vector<i16> out;
    out.reserve(size / 16 * 28);
    int s1 = 0, s2 = 0;
    for (std::size_t f = 0; f + 16 <= size; f += 16) {
        const u8* p = data + f;
        decode_frame(p, s1, s2, out);
        if (p[1] & 1) break; // end flag
    }
    return out;
}

LoopedSound decode_looped_vag(const u8* data, std::size_t size)
{
    LoopedSound s;
    int s1 = 0, s2 = 0;
    std::size_t start = 0;
    bool again = false;
    for (std::size_t f = 0; f + 16 <= size; f += 16) {
        const u8* p = data + f;
        if ((p[1] & 4) && !again) start = f;
        decode_frame(p, s1, s2, s.pcm);
        if (!(p[1] & 1)) continue;
        if (!(p[1] & 2) || again) break;
        // The frames of the loop go on from the last samples, so its second time round isn't quite its first: from
        // here on it is always the same.
        again = true;
        s.loop = static_cast<std::ptrdiff_t>(s.pcm.size());
        f = start - 16;
    }
    return s;
}

} // namespace txrd2r
