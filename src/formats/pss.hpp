// PSS movies: an MPEG-2 program stream carrying one MPEG-2 video stream (id 0xE0) and Sony audio in private
// stream 1 (id 0xBD) (docs/formats/pss.md).
#pragma once

#include "base/bytes.hpp"

#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

struct PssStreams {
    std::vector<u8> video; // MPEG-2 video elementary stream, all PES payloads concatenated
    std::vector<u8> audio; // private stream 1 payloads after the one-byte sub-stream id, concatenated
    u32 packs = 0;
    u32 video_packets = 0;
    u32 audio_packets = 0;
};

// Splits a whole PSS file into its streams. Fails on anything that isn't a well-formed MPEG-2 program stream.
std::optional<PssStreams> demux_pss(ByteSpan file, std::string* error);

// pss.md §3: the audio stream: a Sony header and 16-bit PCM in blocks per channel.
struct PssAudio {
    u32 format = 0, rate = 0, channels = 0, interleave = 0;
    std::vector<i16> pcm; // interleaved frames
};
std::optional<PssAudio> parse_pss_audio(const std::vector<u8>& audio, std::string* error);

} // namespace txrd2r
