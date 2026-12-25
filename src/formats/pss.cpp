#include "formats/pss.hpp"

#include <algorithm>
#include <cstring>

namespace txrd2r {

namespace {

constexpr std::size_t kAudioPrefix = 4;
constexpr u8 kPackStart = 0xBA;
constexpr u8 kSystemHeader = 0xBB;
constexpr u8 kProgramEnd = 0xB9;
constexpr u8 kPrivateStream1 = 0xBD;
constexpr u8 kVideoStream = 0xE0;
} // namespace

std::optional<PssStreams> demux_pss(ByteSpan d, std::string* error)
{
    auto fail = [&](const std::string& why, std::size_t at) -> std::optional<PssStreams> {
        if (error) *error = why + " at offset " + std::to_string(at);
        return std::nullopt;
    };
    PssStreams out;
    std::size_t pos = 0;
    while (pos + 4 <= d.size()) {
        if (d[pos] != 0 || d[pos + 1] != 0 || d[pos + 2] != 1) {
            // Zero padding between packs is allowed (and at the end of the file).
            if (d[pos] == 0) {
                ++pos;
                continue;
            }
            return fail("expected a start code", pos);
        }
        const u8 id = d[pos + 3];
        if (id == kProgramEnd) break;
        if (id == kPackStart) {
            // MPEG-2 pack header: 14 bytes plus stuffing (low 3 bits of byte 13).
            if (pos + 14 > d.size() || (d[pos + 4] & 0xC0) != 0x40) return fail("not an MPEG-2 pack header", pos);
            pos += 14 + (d[pos + 13] & 7);
            ++out.packs;
            continue;
        }
        if (pos + 6 > d.size()) return fail("truncated packet header", pos);
        const std::size_t length = (static_cast<std::size_t>(d[pos + 4]) << 8) | d[pos + 5];
        const std::size_t body = pos + 6;
        if (body + length > d.size()) return fail("packet runs past the end of the file", pos);
        if (id == kVideoStream || id == kPrivateStream1) {
            // MPEG-2 PES header: two flag bytes, then header_data_length, then that many bytes.
            if (length < 3 || (d[body] & 0xC0) != 0x80) return fail("not an MPEG-2 PES header", pos);
            const std::size_t payload = body + 3 + d[body + 2];
            if (payload > body + length) return fail("PES header longer than its packet", pos);
            if (id == kVideoStream) {
                out.video.insert(out.video.end(), d.begin() + static_cast<std::ptrdiff_t>(payload),
                                 d.begin() + static_cast<std::ptrdiff_t>(body + length));
                ++out.video_packets;
            } else if (payload + kAudioPrefix <= body + length) {
                // Each payload starts with 4 bytes (sub-stream id 0xFF, then A0 00 00); Sony audio follows
                // (pss.md §3).
                out.audio.insert(out.audio.end(), d.begin() + static_cast<std::ptrdiff_t>(payload + kAudioPrefix),
                                 d.begin() + static_cast<std::ptrdiff_t>(body + length));
                ++out.audio_packets;
            }
        } else if (id != kSystemHeader && id < 0xBC) {
            return fail("unexpected start code inside the program stream", pos);
        }
        pos = body + length;
    }
    if (out.video.empty()) return fail("no video stream", 0);
    return out;
}

std::optional<PssAudio> parse_pss_audio(const std::vector<u8>& a, std::string* error)
{
    auto fail = [&](const char* why) -> std::optional<PssAudio> {
        if (error) *error = why;
        return std::nullopt;
    };
    // pss.md §3: "SShd", u32 size (0x18), u32 format (1 = 16-bit PCM), u32 rate, u32 channels, u32 interleave,
    // two −1 words; then "SSbd", u32 data size, the data.
    if (a.size() < 40 || std::memcmp(a.data(), "SShd", 4) != 0) return fail("no SShd audio header");
    const u32 hsize = read_le32(&a[4]);
    PssAudio out;
    out.format = read_le32(&a[8]);
    out.rate = read_le32(&a[12]);
    out.channels = read_le32(&a[16]);
    out.interleave = read_le32(&a[20]);
    const std::size_t bd = 8 + hsize;
    if (bd + 8 > a.size() || std::memcmp(&a[bd], "SSbd", 4) != 0) return fail("no SSbd after the audio header");
    if (out.format != 1) return fail("audio format isn't 16-bit PCM");
    if (out.channels < 1 || out.channels > 2 || out.interleave == 0 || out.interleave % 2) return fail("bad audio layout");
    const std::size_t size = std::min<std::size_t>(read_le32(&a[bd + 4]), a.size() - bd - 8);
    const u8* p = &a[bd + 8];
    // Blocks of `interleave` bytes per channel, channels in turn; little-endian samples.
    const std::size_t block = out.interleave * out.channels;
    const std::size_t per = out.interleave / 2;
    out.pcm.reserve(size / 2);
    for (std::size_t b = 0; b + block <= size; b += block)
        for (std::size_t i = 0; i < per; ++i)
            for (u32 c = 0; c < out.channels; ++c)
                out.pcm.push_back(static_cast<i16>(read_le16(p + b + c * out.interleave + 2 * i)));
    return out;
}

} // namespace txrd2r
