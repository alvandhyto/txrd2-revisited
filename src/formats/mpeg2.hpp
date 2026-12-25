// MPEG-2 video decoder (ISO/IEC 13818-2), written from the standard for the game's PSS movies (pss.md §2).
//
// Supported: Main Profile 4:2:0, frame pictures (I, P, B), frame prediction with half-pel motion compensation,
// both coefficient tables, linear and non-linear quantiser scale, zigzag and alternate scan, custom quant
// matrices. Not supported (the disc doesn't use them, and the decoder reports an error if it meets them): field
// pictures, field/dual-prime motion, field DCT, 4:2:2/4:4:4, scalable extensions.
#pragma once

#include "base/bytes.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

struct VideoFrame {
    u32 width = 0;
    u32 height = 0;
    std::vector<u8> y, cb, cr; // 4:2:0 planes: chroma is (width/2) x (height/2)

    // Full RGBA8 image (BT.601, studio range).
    std::vector<u8> to_rgba() const;
};

class Mpeg2Decoder {
public:
    explicit Mpeg2Decoder(std::vector<u8> elementary_stream);

    // Decodes until the next frame in display order is ready. Returns nullopt at the end of the stream or on an
    // error (then error() says what happened).
    std::optional<VideoFrame> next_frame();

    const std::string& error() const { return error_; }
    u32 width() const { return width_; }
    u32 height() const { return height_; }
    // Frames per second from the sequence header (e.g. 29.97), 0 before the first sequence header.
    double frame_rate() const { return frame_rate_; }

private:
    bool decode_picture(VideoFrame& out_decoded, int* coding_type);
    bool parse_sequence_header();
    bool parse_extension();
    bool decode_slice(int vertical_position);

    std::vector<u8> es_;
    std::size_t pos_ = 0; // byte position of the next start code search
    std::string error_;

    u32 width_ = 0, height_ = 0;
    double frame_rate_ = 0;
    std::array<u8, 64> intra_matrix_{}, non_intra_matrix_{}; // natural (row-major) order
    // Picture state
    int coding_type_ = 0;
    int f_code_[2][2] = {{15, 15}, {15, 15}};
    int intra_dc_precision_ = 0;
    bool q_scale_type_ = false, intra_vlc_format_ = false, alternate_scan_ = false;
    bool concealment_vectors_ = false;

    VideoFrame forward_, backward_, current_; // references (older, newer) and the picture being decoded
    bool have_forward_ = false, have_backward_ = false;
    std::optional<VideoFrame> pending_;       // decoded anchor waiting to be displayed
    bool ended_ = false;

    friend struct Mpeg2SliceDecoder;
};

namespace mpeg2_detail {
// Exposed for tests: the variable-length code tables as (code text, value) pairs, spaces ignored.
struct VlcEntry {
    const char* code;
    int value;
};
struct VlcTable {
    const VlcEntry* entries;
    std::size_t count;
    const char* name;
};
std::vector<VlcTable> all_tables();
void idct8x8(int block[64]); // in place, natural order, clamps to [-256, 255]
} // namespace mpeg2_detail

} // namespace txrd2r
