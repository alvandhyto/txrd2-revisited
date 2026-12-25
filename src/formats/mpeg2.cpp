#include "formats/mpeg2.hpp"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace txrd2r {

namespace mpeg2_detail {

// ---------------------------------------------------------------------------------------------------------------
// Variable-length code tables, transcribed from ISO/IEC 13818-2 Annex B. Codes are written as text (spaces only
// for readability); the decoder builds a binary tree from them at start-up, and a unit test checks every table is
// prefix-free. Sign bits that follow a code are read by the caller, not listed here.

constexpr int kEscape = -2;
constexpr int kEndOfBlock = -1;
constexpr int kMbaEscape = -3;

// B.1 macroblock_address_increment
constexpr VlcEntry kMba[] = {
    {"1", 1}, {"011", 2}, {"010", 3}, {"0011", 4}, {"0010", 5}, {"0001 1", 6}, {"0001 0", 7},
    {"0000 111", 8}, {"0000 110", 9}, {"0000 1011", 10}, {"0000 1010", 11}, {"0000 1001", 12},
    {"0000 1000", 13}, {"0000 0111", 14}, {"0000 0110", 15}, {"0000 0101 11", 16}, {"0000 0101 10", 17},
    {"0000 0101 01", 18}, {"0000 0101 00", 19}, {"0000 0100 11", 20}, {"0000 0100 10", 21},
    {"0000 0100 011", 22}, {"0000 0100 010", 23}, {"0000 0100 001", 24}, {"0000 0100 000", 25},
    {"0000 0011 111", 26}, {"0000 0011 110", 27}, {"0000 0011 101", 28}, {"0000 0011 100", 29},
    {"0000 0011 011", 30}, {"0000 0011 010", 31}, {"0000 0011 001", 32}, {"0000 0011 000", 33},
    {"0000 0001 000", kMbaEscape},
};

// macroblock_type flags
constexpr int kQuant = 1, kMvForward = 2, kMvBackward = 4, kPattern = 8, kIntra = 16;

// B.2 (I), B.3 (P), B.4 (B)
constexpr VlcEntry kMbTypeI[] = {{"1", kIntra}, {"01", kIntra | kQuant}};
constexpr VlcEntry kMbTypeP[] = {
    {"1", kMvForward | kPattern}, {"01", kPattern}, {"001", kMvForward}, {"0001 1", kIntra},
    {"0001 0", kQuant | kMvForward | kPattern}, {"0000 1", kQuant | kPattern}, {"0000 01", kIntra | kQuant},
};
constexpr VlcEntry kMbTypeB[] = {
    {"10", kMvForward | kMvBackward}, {"11", kMvForward | kMvBackward | kPattern},
    {"010", kMvBackward}, {"011", kMvBackward | kPattern}, {"0010", kMvForward},
    {"0011", kMvForward | kPattern}, {"0001 1", kIntra},
    {"0001 0", kQuant | kMvForward | kMvBackward | kPattern}, {"0000 11", kQuant | kMvForward | kPattern},
    {"0000 10", kQuant | kMvBackward | kPattern}, {"0000 01", kIntra | kQuant},
};

// B.9 coded_block_pattern (4:2:0)
constexpr VlcEntry kCbp[] = {
    {"111", 60}, {"1101", 4}, {"1100", 8}, {"1011", 16}, {"1010", 32}, {"1001 1", 12}, {"1001 0", 48},
    {"1000 1", 20}, {"1000 0", 40}, {"0111 1", 28}, {"0111 0", 44}, {"0110 1", 52}, {"0110 0", 56},
    {"0101 1", 1}, {"0101 0", 61}, {"0100 1", 2}, {"0100 0", 62}, {"0011 11", 24}, {"0011 10", 36},
    {"0011 01", 3}, {"0011 00", 63}, {"0010 111", 5}, {"0010 110", 9}, {"0010 101", 17}, {"0010 100", 33},
    {"0010 011", 6}, {"0010 010", 10}, {"0010 001", 18}, {"0010 000", 34}, {"0001 1111", 7},
    {"0001 1110", 11}, {"0001 1101", 19}, {"0001 1100", 35}, {"0001 1011", 13}, {"0001 1010", 49},
    {"0001 1001", 21}, {"0001 1000", 41}, {"0001 0111", 14}, {"0001 0110", 50}, {"0001 0101", 22},
    {"0001 0100", 42}, {"0001 0011", 15}, {"0001 0010", 51}, {"0001 0001", 23}, {"0001 0000", 43},
    {"0000 1111", 25}, {"0000 1110", 37}, {"0000 1101", 26}, {"0000 1100", 38}, {"0000 1011", 29},
    {"0000 1010", 45}, {"0000 1001", 53}, {"0000 1000", 57}, {"0000 0111", 30}, {"0000 0110", 46},
    {"0000 0101", 54}, {"0000 0100", 58}, {"0000 0011 1", 31}, {"0000 0011 0", 47}, {"0000 0010 1", 55},
    {"0000 0010 0", 59}, {"0000 0001 1", 27}, {"0000 0001 0", 39}, {"0000 0000 1", 0},
};

// B.10 motion_code magnitude (a sign bit follows every non-zero magnitude)
constexpr VlcEntry kMotion[] = {
    {"1", 0}, {"01", 1}, {"001", 2}, {"0001", 3}, {"0000 11", 4}, {"0000 101", 5}, {"0000 100", 6},
    {"0000 011", 7}, {"0000 0101 1", 8}, {"0000 0101 0", 9}, {"0000 0100 1", 10}, {"0000 0100 01", 11},
    {"0000 0100 00", 12}, {"0000 0011 11", 13}, {"0000 0011 10", 14}, {"0000 0011 01", 15},
    {"0000 0011 00", 16},
};

// B.12 / B.13 dct_dc_size
constexpr VlcEntry kDcLuma[] = {
    {"100", 0}, {"00", 1}, {"01", 2}, {"101", 3}, {"110", 4}, {"1110", 5}, {"1111 0", 6}, {"1111 10", 7},
    {"1111 110", 8}, {"1111 1110", 9}, {"1111 1111 0", 10}, {"1111 1111 1", 11},
};
constexpr VlcEntry kDcChroma[] = {
    {"00", 0}, {"01", 1}, {"10", 2}, {"110", 3}, {"1110", 4}, {"1111 0", 5}, {"1111 10", 6},
    {"1111 110", 7}, {"1111 1110", 8}, {"1111 1111 0", 9}, {"1111 1111 10", 10}, {"1111 1111 11", 11},
};

constexpr int rl(int run, int level) { return run * 256 + level; }

// Codes of 10 bits and more starting with six zeros are the same in B.14 and B.15 (with a few unused in B.15).
#define TXRD2R_DCT_LONG_CODES                                                                                         \
    {"0000 0001 1101", rl(0, 8)}, {"0000 0001 1000", rl(0, 9)}, {"0000 0001 0011", rl(0, 10)},                        \
        {"0000 0001 0000", rl(0, 11)}, {"0000 0001 1011", rl(1, 5)}, {"0000 0001 0100", rl(2, 4)},                    \
        {"0000 0001 1100", rl(3, 3)}, {"0000 0001 0010", rl(4, 3)}, {"0000 0001 1110", rl(6, 2)},                     \
        {"0000 0001 0101", rl(7, 2)}, {"0000 0001 0001", rl(8, 2)}, {"0000 0001 1111", rl(17, 1)},                    \
        {"0000 0001 1010", rl(18, 1)}, {"0000 0001 1001", rl(19, 1)}, {"0000 0001 0111", rl(20, 1)},                  \
        {"0000 0001 0110", rl(21, 1)}, {"0000 0000 1101 0", rl(0, 12)}, {"0000 0000 1100 1", rl(0, 13)},              \
        {"0000 0000 1100 0", rl(0, 14)}, {"0000 0000 1011 1", rl(0, 15)}, {"0000 0000 1011 0", rl(1, 6)},             \
        {"0000 0000 1010 1", rl(1, 7)}, {"0000 0000 1010 0", rl(2, 5)}, {"0000 0000 1001 1", rl(3, 4)},               \
        {"0000 0000 1001 0", rl(5, 3)}, {"0000 0000 1000 1", rl(9, 2)}, {"0000 0000 1000 0", rl(10, 2)},              \
        {"0000 0000 1111 1", rl(22, 1)}, {"0000 0000 1111 0", rl(23, 1)}, {"0000 0000 1110 1", rl(24, 1)},            \
        {"0000 0000 1110 0", rl(25, 1)}, {"0000 0000 1101 1", rl(26, 1)}, {"0000 0000 0111 11", rl(0, 16)},           \
        {"0000 0000 0111 10", rl(0, 17)}, {"0000 0000 0111 01", rl(0, 18)}, {"0000 0000 0111 00", rl(0, 19)},         \
        {"0000 0000 0110 11", rl(0, 20)}, {"0000 0000 0110 10", rl(0, 21)}, {"0000 0000 0110 01", rl(0, 22)},         \
        {"0000 0000 0110 00", rl(0, 23)}, {"0000 0000 0101 11", rl(0, 24)}, {"0000 0000 0101 10", rl(0, 25)},         \
        {"0000 0000 0101 01", rl(0, 26)}, {"0000 0000 0101 00", rl(0, 27)}, {"0000 0000 0100 11", rl(0, 28)},         \
        {"0000 0000 0100 10", rl(0, 29)}, {"0000 0000 0100 01", rl(0, 30)}, {"0000 0000 0100 00", rl(0, 31)},         \
        {"0000 0000 0011 000", rl(0, 32)}, {"0000 0000 0010 111", rl(0, 33)}, {"0000 0000 0010 110", rl(0, 34)},      \
        {"0000 0000 0010 101", rl(0, 35)}, {"0000 0000 0010 100", rl(0, 36)}, {"0000 0000 0010 011", rl(0, 37)},      \
        {"0000 0000 0010 010", rl(0, 38)}, {"0000 0000 0010 001", rl(0, 39)}, {"0000 0000 0010 000", rl(0, 40)},      \
        {"0000 0000 0011 111", rl(1, 8)}, {"0000 0000 0011 110", rl(1, 9)}, {"0000 0000 0011 101", rl(1, 10)},        \
        {"0000 0000 0011 100", rl(1, 11)}, {"0000 0000 0011 011", rl(1, 12)}, {"0000 0000 0011 010", rl(1, 13)},      \
        {"0000 0000 0011 001", rl(1, 14)}, {"0000 0000 0001 0011", rl(1, 15)}, {"0000 0000 0001 0010", rl(1, 16)},    \
        {"0000 0000 0001 0001", rl(1, 17)}, {"0000 0000 0001 0000", rl(1, 18)}, {"0000 0000 0001 0100", rl(6, 3)},    \
        {"0000 0000 0001 1010", rl(11, 2)}, {"0000 0000 0001 1001", rl(12, 2)}, {"0000 0000 0001 1000", rl(13, 2)},   \
        {"0000 0000 0001 0111", rl(14, 2)}, {"0000 0000 0001 0110", rl(15, 2)}, {"0000 0000 0001 0101", rl(16, 2)},   \
        {"0000 0000 0001 1111", rl(27, 1)}, {"0000 0000 0001 1110", rl(28, 1)}, {"0000 0000 0001 1101", rl(29, 1)},   \
        {"0000 0000 0001 1100", rl(30, 1)}, {"0000 0000 0001 1011", rl(31, 1)}

// B.14 DCT coefficients, table zero. "11" is (0,1) except as the first coefficient of a non-intra block, where
// the caller handles "1s" itself.
constexpr VlcEntry kDct0[] = {
    {"10", kEndOfBlock}, {"11", rl(0, 1)}, {"011", rl(1, 1)}, {"0100", rl(0, 2)}, {"0101", rl(2, 1)},
    {"0010 1", rl(0, 3)}, {"0011 1", rl(3, 1)}, {"0011 0", rl(4, 1)}, {"0001 10", rl(1, 2)},
    {"0001 11", rl(5, 1)}, {"0001 01", rl(6, 1)}, {"0001 00", rl(7, 1)}, {"0000 110", rl(0, 4)},
    {"0000 100", rl(2, 2)}, {"0000 111", rl(8, 1)}, {"0000 101", rl(9, 1)}, {"0000 01", kEscape},
    {"0010 0110", rl(0, 5)}, {"0010 0001", rl(0, 6)}, {"0010 0101", rl(1, 3)}, {"0010 0100", rl(3, 2)},
    {"0010 0111", rl(10, 1)}, {"0010 0011", rl(11, 1)}, {"0010 0010", rl(12, 1)}, {"0010 0000", rl(13, 1)},
    {"0000 0010 10", rl(0, 7)}, {"0000 0011 00", rl(1, 4)}, {"0000 0010 11", rl(2, 3)},
    {"0000 0011 11", rl(4, 2)}, {"0000 0010 01", rl(5, 2)}, {"0000 0011 10", rl(14, 1)},
    {"0000 0011 01", rl(15, 1)}, {"0000 0010 00", rl(16, 1)}, TXRD2R_DCT_LONG_CODES,
};

// B.15 DCT coefficients, table one (intra blocks when intra_vlc_format = 1).
constexpr VlcEntry kDct1[] = {
    {"0110", kEndOfBlock}, {"10", rl(0, 1)}, {"010", rl(1, 1)}, {"110", rl(0, 2)}, {"0010 1", rl(2, 1)},
    {"0111", rl(0, 3)}, {"0011 1", rl(3, 1)}, {"0001 10", rl(4, 1)}, {"0011 0", rl(1, 2)},
    {"0001 11", rl(5, 1)}, {"0000 110", rl(6, 1)}, {"0000 100", rl(7, 1)}, {"1110 0", rl(0, 4)},
    {"0000 111", rl(2, 2)}, {"0000 101", rl(8, 1)}, {"1111 000", rl(9, 1)}, {"0000 01", kEscape},
    {"1110 1", rl(0, 5)}, {"0001 01", rl(0, 6)}, {"1111 001", rl(1, 3)}, {"0010 0110", rl(3, 2)},
    {"1111 010", rl(10, 1)}, {"0010 0001", rl(11, 1)}, {"0010 0101", rl(12, 1)}, {"0010 0100", rl(13, 1)},
    {"0001 00", rl(0, 7)}, {"0010 0111", rl(1, 4)}, {"1111 1100", rl(2, 3)}, {"1111 1101", rl(4, 2)},
    {"0000 0010 0", rl(5, 2)}, {"0000 0010 1", rl(14, 1)}, {"0000 0011 1", rl(15, 1)},
    {"0000 0011 01", rl(16, 1)}, {"1111 011", rl(0, 8)}, {"1111 100", rl(0, 9)}, {"0010 0011", rl(0, 10)},
    {"0010 0010", rl(0, 11)}, {"0010 0000", rl(1, 5)}, {"0000 0011 00", rl(2, 4)}, {"1111 1010", rl(0, 12)},
    {"1111 1011", rl(0, 13)}, {"1111 1110", rl(0, 14)}, {"1111 1111", rl(0, 15)}, TXRD2R_DCT_LONG_CODES,
};
#undef TXRD2R_DCT_LONG_CODES

#define TXRD2R_TABLE(t) VlcTable{t, sizeof(t) / sizeof(t[0]), #t}
std::vector<VlcTable> all_tables()
{
    return {TXRD2R_TABLE(kMba), TXRD2R_TABLE(kMbTypeI), TXRD2R_TABLE(kMbTypeP), TXRD2R_TABLE(kMbTypeB),
            TXRD2R_TABLE(kCbp), TXRD2R_TABLE(kMotion), TXRD2R_TABLE(kDcLuma), TXRD2R_TABLE(kDcChroma),
            TXRD2R_TABLE(kDct0), TXRD2R_TABLE(kDct1)};
}
#undef TXRD2R_TABLE

// Separable 8x8 inverse DCT in floating point (accurate well beyond IEEE 1180), rounded and clamped.
void idct8x8(int block[64])
{
    static const auto table = [] {
        std::array<double, 64> c{};
        const double pi = std::acos(-1.0);
        for (int k = 0; k < 8; ++k)
            for (int n = 0; n < 8; ++n)
                c[k * 8 + n] = (k == 0 ? std::sqrt(0.125) : 0.5) * std::cos((2 * n + 1) * k * pi / 16.0);
        return c;
    }();
    double tmp[64];
    for (int y = 0; y < 8; ++y) // rows: frequency u -> x
        for (int x = 0; x < 8; ++x) {
            double s = 0;
            for (int u = 0; u < 8; ++u) s += table[u * 8 + x] * block[y * 8 + u];
            tmp[y * 8 + x] = s;
        }
    for (int x = 0; x < 8; ++x) // columns: frequency v -> y
        for (int y = 0; y < 8; ++y) {
            double s = 0;
            for (int v = 0; v < 8; ++v) s += table[v * 8 + y] * tmp[v * 8 + x];
            const int r = static_cast<int>(std::floor(s + 0.5));
            block[y * 8 + x] = std::clamp(r, -256, 255);
        }
}

} // namespace mpeg2_detail

using namespace mpeg2_detail;

namespace {

constexpr u8 kZigzag[64] = {0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,
                            12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6,  7,  14, 21, 28,
                            35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51,
                            58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};
constexpr u8 kAlternate[64] = {0,  8,  16, 24, 1,  9,  2,  10, 17, 25, 32, 40, 48, 56, 57, 49,
                               41, 33, 26, 18, 3,  11, 4,  12, 19, 27, 34, 42, 50, 58, 35, 43,
                               51, 59, 20, 28, 5,  13, 6,  14, 21, 29, 36, 44, 52, 60, 37, 45,
                               53, 61, 22, 30, 7,  15, 23, 31, 38, 46, 54, 62, 39, 47, 55, 63};
constexpr u8 kDefaultIntra[64] = {8,  16, 19, 22, 26, 27, 29, 34, 16, 16, 22, 24, 27, 29, 34, 37,
                                  19, 22, 26, 27, 29, 34, 34, 38, 22, 22, 26, 27, 29, 34, 37, 40,
                                  22, 26, 27, 29, 32, 35, 40, 48, 26, 27, 29, 32, 35, 40, 48, 58,
                                  26, 27, 29, 34, 38, 46, 56, 69, 27, 29, 35, 38, 46, 56, 69, 83};
constexpr u8 kNonLinearScale[32] = {0,  1,  2,  3,  4,  5,  6,  7,  8,  10, 12, 14, 16, 18,  20,  22,
                                    24, 28, 32, 36, 40, 44, 48, 52, 56, 64, 72, 80, 88, 96, 104, 112};

// Binary decoding tree built from a code table.
class VlcTree {
public:
    explicit VlcTree(const VlcTable& t)
    {
        nodes_.push_back({{-1, -1}, 0, false});
        for (std::size_t i = 0; i < t.count; ++i) {
            int n = 0;
            for (const char* c = t.entries[i].code; *c; ++c) {
                if (*c == ' ') continue;
                const int bit = *c - '0';
                if (nodes_[static_cast<std::size_t>(n)].child[bit] < 0) {
                    nodes_[static_cast<std::size_t>(n)].child[bit] = static_cast<int>(nodes_.size());
                    nodes_.push_back({{-1, -1}, 0, false});
                }
                n = nodes_[static_cast<std::size_t>(n)].child[bit];
            }
            nodes_[static_cast<std::size_t>(n)].leaf = true;
            nodes_[static_cast<std::size_t>(n)].value = t.entries[i].value;
        }
    }
    struct Node {
        int child[2];
        int value;
        bool leaf;
    };
    const std::vector<Node>& nodes() const { return nodes_; }

private:
    std::vector<Node> nodes_;
};

struct Tables {
    VlcTree mba{all_tables()[0]}, type_i{all_tables()[1]}, type_p{all_tables()[2]}, type_b{all_tables()[3]},
        cbp{all_tables()[4]}, motion{all_tables()[5]}, dc_luma{all_tables()[6]}, dc_chroma{all_tables()[7]},
        dct0{all_tables()[8]}, dct1{all_tables()[9]};
};
const Tables& tables()
{
    static const Tables t;
    return t;
}

class BitReader {
public:
    BitReader(const std::vector<u8>& d, std::size_t byte_pos) : d_(d), bit_(byte_pos * 8) {}

    u32 peek(int n) const
    {
        u32 v = 0;
        for (int i = 0; i < n; ++i) {
            const std::size_t b = bit_ + static_cast<std::size_t>(i);
            const u32 bit = (b >> 3) < d_.size() ? (d_[b >> 3] >> (7 - (b & 7))) & 1 : 0;
            v = (v << 1) | bit;
        }
        return v;
    }
    u32 read(int n)
    {
        const u32 v = peek(n);
        bit_ += static_cast<std::size_t>(n);
        return v;
    }
    void skip(int n) { bit_ += static_cast<std::size_t>(n); }
    bool overrun() const { return (bit_ >> 3) > d_.size(); }
    std::size_t byte_pos() const { return (bit_ + 7) >> 3; }

    // Returns the decoded value, or INT32_MIN for a code not in the table.
    int vlc(const VlcTree& t)
    {
        const auto& nodes = t.nodes();
        int n = 0;
        for (int depth = 0; depth < 20; ++depth) {
            const int next = nodes[static_cast<std::size_t>(n)].child[read(1)];
            if (next < 0) return INT32_MIN;
            n = next;
            if (nodes[static_cast<std::size_t>(n)].leaf) return nodes[static_cast<std::size_t>(n)].value;
        }
        return INT32_MIN;
    }

private:
    const std::vector<u8>& d_;
    std::size_t bit_;
};

// Index of the next start code (00 00 01) at or after `pos`, or the end of the data.
std::size_t find_start_code(const std::vector<u8>& d, std::size_t pos)
{
    for (; pos + 3 <= d.size(); ++pos)
        if (d[pos] == 0 && d[pos + 1] == 0 && d[pos + 2] == 1) return pos;
    return d.size();
}

void alloc_frame(VideoFrame& f, u32 w, u32 h)
{
    f.width = w;
    f.height = h;
    f.y.assign(static_cast<std::size_t>(w) * h, 0);
    f.cb.assign(static_cast<std::size_t>(w / 2) * (h / 2), 128);
    f.cr.assign(static_cast<std::size_t>(w / 2) * (h / 2), 128);
}

// Half-pel prediction of a size x size block from `plane` (pw x ph) at full-pel (x, y) plus half-pel flags.
void predict(const std::vector<u8>& plane, int pw, int ph, int x, int y, int hx, int hy, int size, u8* out)
{
    auto at = [&](int px, int py) {
        px = std::clamp(px, 0, pw - 1);
        py = std::clamp(py, 0, ph - 1);
        return static_cast<int>(plane[static_cast<std::size_t>(py) * static_cast<std::size_t>(pw) +
                                      static_cast<std::size_t>(px)]);
    };
    for (int j = 0; j < size; ++j)
        for (int i = 0; i < size; ++i) {
            const int a = at(x + i, y + j);
            int v;
            if (!hx && !hy) v = a;
            else if (hx && !hy) v = (a + at(x + i + 1, y + j) + 1) >> 1;
            else if (!hx && hy) v = (a + at(x + i, y + j + 1) + 1) >> 1;
            else v = (a + at(x + i + 1, y + j) + at(x + i, y + j + 1) + at(x + i + 1, y + j + 1) + 2) >> 2;
            out[j * size + i] = static_cast<u8>(v);
        }
}

} // namespace

std::vector<u8> VideoFrame::to_rgba() const
{
    std::vector<u8> out(static_cast<std::size_t>(width) * height * 4);
    const u32 cw = width / 2;
    for (u32 j = 0; j < height; ++j)
        for (u32 i = 0; i < width; ++i) {
            const double yy = 1.164383 * (y[j * width + i] - 16.0);
            const double u = cb[(j / 2) * cw + i / 2] - 128.0;
            const double v = cr[(j / 2) * cw + i / 2] - 128.0;
            u8* p = &out[(static_cast<std::size_t>(j) * width + i) * 4];
            p[0] = static_cast<u8>(std::clamp(yy + 1.596027 * v + 0.5, 0.0, 255.0));
            p[1] = static_cast<u8>(std::clamp(yy - 0.391762 * u - 0.812968 * v + 0.5, 0.0, 255.0));
            p[2] = static_cast<u8>(std::clamp(yy + 2.017232 * u + 0.5, 0.0, 255.0));
            p[3] = 255;
        }
    return out;
}

Mpeg2Decoder::Mpeg2Decoder(std::vector<u8> es) : es_(std::move(es))
{
    std::memcpy(intra_matrix_.data(), kDefaultIntra, 64);
    non_intra_matrix_.fill(16);
}

bool Mpeg2Decoder::parse_sequence_header()
{
    BitReader br(es_, pos_ + 4);
    const u32 w = br.read(12), h = br.read(12);
    br.skip(4); // aspect ratio
    static const double rates[] = {0, 24000.0 / 1001, 24, 25, 30000.0 / 1001, 30, 50, 60000.0 / 1001, 60};
    const u32 rate = br.read(4);
    frame_rate_ = rate < 9 ? rates[rate] : 0;
    br.skip(18 + 1 + 10 + 1); // bit rate, marker, vbv buffer size, constrained parameters
    if (br.read(1)) {
        for (int i = 0; i < 64; ++i) intra_matrix_[kZigzag[i]] = static_cast<u8>(br.read(8));
    } else {
        std::memcpy(intra_matrix_.data(), kDefaultIntra, 64);
    }
    if (br.read(1)) {
        for (int i = 0; i < 64; ++i) non_intra_matrix_[kZigzag[i]] = static_cast<u8>(br.read(8));
    } else {
        non_intra_matrix_.fill(16);
    }
    if (w == 0 || h == 0 || w % 16 || h % 16) {
        error_ = "unsupported picture size " + std::to_string(w) + "x" + std::to_string(h);
        return false;
    }
    if (w != width_ || h != height_) {
        width_ = w;
        height_ = h;
        have_forward_ = have_backward_ = false;
    }
    pos_ = br.byte_pos();
    return true;
}

bool Mpeg2Decoder::parse_extension()
{
    BitReader br(es_, pos_ + 4);
    const u32 id = br.read(4);
    if (id == 1) { // sequence extension
        br.skip(8 + 1);
        if (br.read(2) != 1) {
            error_ = "only 4:2:0 video is supported";
            return false;
        }
    } else if (id == 3) { // quant matrix extension
        if (br.read(1))
            for (int i = 0; i < 64; ++i) intra_matrix_[kZigzag[i]] = static_cast<u8>(br.read(8));
        if (br.read(1))
            for (int i = 0; i < 64; ++i) non_intra_matrix_[kZigzag[i]] = static_cast<u8>(br.read(8));
    } else if (id == 8) { // picture coding extension
        for (auto& s : f_code_)
            for (int& f : s) f = static_cast<int>(br.read(4));
        intra_dc_precision_ = static_cast<int>(br.read(2));
        const u32 structure = br.read(2);
        br.skip(1); // top_field_first
        const bool frame_pred_frame_dct = br.read(1);
        concealment_vectors_ = br.read(1);
        q_scale_type_ = br.read(1);
        intra_vlc_format_ = br.read(1);
        alternate_scan_ = br.read(1);
        if (structure != 3 || !frame_pred_frame_dct) {
            error_ = "field pictures and field prediction are not supported";
            return false;
        }
    }
    pos_ += 4;
    return true;
}

// One slice: a run of macroblocks in one macroblock row (13818-2 §6.2.4).
struct Mpeg2SliceDecoder {
    Mpeg2Decoder& d;
    BitReader br;
    int mb_width;
    int qscale = 0;
    int dc_pred[3] = {};
    int pmv[2][2] = {}; // [forward/backward][x/y]
    int last_flags = 0;
    int last_mv[2][2] = {};

    int quantiser_scale(int code) const { return d.q_scale_type_ ? kNonLinearScale[code] : code * 2; }
    void reset_dc() { dc_pred[0] = dc_pred[1] = dc_pred[2] = 1 << (7 + d.intra_dc_precision_); }

    int motion_component(int f_code, int pred)
    {
        const int magnitude = br.vlc(tables().motion);
        if (magnitude == INT32_MIN) return INT32_MIN;
        int code = magnitude;
        if (magnitude && br.read(1)) code = -magnitude;
        const int r_size = f_code - 1;
        const int residual = (f_code != 1 && code != 0) ? static_cast<int>(br.read(r_size)) : 0;
        const int f = 1 << r_size;
        int delta = 0;
        if (code > 0) delta = (code - 1) * f + residual + 1;
        else if (code < 0) delta = -((-code - 1) * f + residual + 1);
        int v = pred + delta;
        const int low = -16 * f, high = 16 * f - 1, range = 32 * f;
        if (v < low) v += range;
        else if (v > high) v -= range;
        return v;
    }

    bool motion_vectors(int s)
    {
        for (int t = 0; t < 2; ++t) {
            const int v = motion_component(d.f_code_[s][t], pmv[s][t]);
            if (v == INT32_MIN) return false;
            pmv[s][t] = v;
        }
        return true;
    }

    // Reads one block's coefficients and returns them dequantised in natural order.
    bool block(int index, bool intra, int out[64])
    {
        int qf[64] = {};
        const u8* scan = d.alternate_scan_ ? kAlternate : kZigzag;
        int i = 0;
        if (intra) {
            const int cc = index < 4 ? 0 : index - 3;
            const int size = br.vlc(cc == 0 ? tables().dc_luma : tables().dc_chroma);
            if (size == INT32_MIN) return false;
            int diff = 0;
            if (size > 0) {
                const int bits = static_cast<int>(br.read(size));
                diff = (bits & (1 << (size - 1))) ? bits : bits - ((1 << size) - 1);
            }
            dc_pred[cc] += diff;
            qf[0] = dc_pred[cc];
            i = 1;
        }
        const VlcTree& table = (intra && d.intra_vlc_format_) ? tables().dct1 : tables().dct0;
        bool first = !intra;
        for (;;) {
            int run, level;
            if (first && br.peek(1) == 1) {
                br.skip(1);
                run = 0;
                level = br.read(1) ? -1 : 1;
            } else {
                const int v = br.vlc(table);
                if (v == INT32_MIN) return false;
                if (v == kEndOfBlock) break;
                if (v == kEscape) {
                    run = static_cast<int>(br.read(6));
                    level = static_cast<int>(br.read(12));
                    if (level >= 2048) level -= 4096;
                    if (level == 0 || level == -2048) return false;
                } else {
                    run = v >> 8;
                    level = v & 255;
                    if (br.read(1)) level = -level;
                }
            }
            first = false;
            i += run;
            if (i > 63) return false;
            qf[i] = level;
            ++i;
            if (br.overrun()) return false;
        }

        // Inverse quantisation (§7.4) with saturation and mismatch control.
        std::memset(out, 0, 64 * sizeof(int));
        const u8* w = intra ? d.intra_matrix_.data() : d.non_intra_matrix_.data();
        int sum = 0;
        for (int k = 0; k < 64; ++k) {
            if (!qf[k]) continue;
            const int pos = scan[k];
            int f;
            if (intra && k == 0) {
                f = qf[0] * (8 >> d.intra_dc_precision_);
            } else if (intra) {
                f = (qf[k] * w[pos] * qscale * 2) / 32;
            } else {
                const int sign = qf[k] > 0 ? 1 : -1;
                f = ((2 * qf[k] + sign) * w[pos] * qscale) / 32;
            }
            f = std::clamp(f, -2048, 2047);
            out[pos] = f;
            sum += f;
        }
        if ((sum & 1) == 0) out[63] += (out[63] & 1) ? -1 : 1;
        return true;
    }

    // Writes prediction (or zero for intra) plus residual for the 6 blocks of a macroblock.
    void reconstruct(int mbx, int mby, bool intra, int flags, const int mv[2][2], int cbp, int coeffs[6][64])
    {
        VideoFrame& cur = d.current_;
        const int w = static_cast<int>(d.width_), h = static_cast<int>(d.height_);
        u8 pred_y[256], pred_cb[64], pred_cr[64];
        if (!intra) {
            // P pictures predict from the newest anchor, B pictures forward from the older and backward from the
            // newer one.
            const bool b_picture = d.coding_type_ == 3;
            const VideoFrame* fwd_ref = b_picture ? &d.forward_ : &d.backward_;
            u8 tmp_y[256], tmp_cb[64], tmp_cr[64];
            bool have = false;
            auto one = [&](const VideoFrame& ref, const int v[2], u8* oy, u8* ocb, u8* ocr) {
                predict(ref.y, w, h, mbx * 16 + (v[0] >> 1), mby * 16 + (v[1] >> 1), v[0] & 1, v[1] & 1, 16, oy);
                const int cx = v[0] / 2, cy = v[1] / 2; // chroma vectors: halve, truncating toward zero
                predict(ref.cb, w / 2, h / 2, mbx * 8 + (cx >> 1), mby * 8 + (cy >> 1), cx & 1, cy & 1, 8, ocb);
                predict(ref.cr, w / 2, h / 2, mbx * 8 + (cx >> 1), mby * 8 + (cy >> 1), cx & 1, cy & 1, 8, ocr);
            };
            if ((flags & kMvForward) || !b_picture) {
                one(*fwd_ref, mv[0], pred_y, pred_cb, pred_cr);
                have = true;
            }
            if (flags & kMvBackward) {
                if (have) {
                    one(d.backward_, mv[1], tmp_y, tmp_cb, tmp_cr);
                    for (int i = 0; i < 256; ++i) pred_y[i] = static_cast<u8>((pred_y[i] + tmp_y[i] + 1) >> 1);
                    for (int i = 0; i < 64; ++i) {
                        pred_cb[i] = static_cast<u8>((pred_cb[i] + tmp_cb[i] + 1) >> 1);
                        pred_cr[i] = static_cast<u8>((pred_cr[i] + tmp_cr[i] + 1) >> 1);
                    }
                } else {
                    one(d.backward_, mv[1], pred_y, pred_cb, pred_cr);
                }
            }
        }
        for (int b = 0; b < 6; ++b) {
            const bool coded = cbp & (32 >> b);
            int* blk = coeffs[b];
            if (coded) idct8x8(blk);
            u8* plane;
            int stride, x0, y0;
            const u8* pred;
            int pstride;
            if (b < 4) {
                plane = cur.y.data();
                stride = w;
                x0 = mbx * 16 + (b & 1) * 8;
                y0 = mby * 16 + (b >> 1) * 8;
                pred = pred_y + (b >> 1) * 8 * 16 + (b & 1) * 8;
                pstride = 16;
            } else {
                plane = (b == 4 ? cur.cb : cur.cr).data();
                stride = w / 2;
                x0 = mbx * 8;
                y0 = mby * 8;
                pred = b == 4 ? pred_cb : pred_cr;
                pstride = 8;
            }
            for (int j = 0; j < 8; ++j)
                for (int i = 0; i < 8; ++i) {
                    const int base = intra ? 0 : pred[j * pstride + i];
                    const int res = coded ? blk[j * 8 + i] : 0;
                    plane[static_cast<std::size_t>(y0 + j) * static_cast<std::size_t>(stride) +
                          static_cast<std::size_t>(x0 + i)] = static_cast<u8>(std::clamp(base + res, 0, 255));
                }
        }
    }

    void skipped(int addr)
    {
        const int mbx = addr % mb_width, mby = addr / mb_width;
        reset_dc();
        int mv[2][2] = {};
        int flags = 0;
        if (d.coding_type_ == 2) { // P: zero vector from the reference, vector predictors reset
            pmv[0][0] = pmv[0][1] = 0;
            flags = kMvForward;
        } else { // B: same prediction as the previous macroblock
            flags = last_flags;
            std::memcpy(mv, last_mv, sizeof mv);
        }
        int coeffs[6][64];
        reconstruct(mbx, mby, false, flags, mv, 0, coeffs);
    }

    bool run(int vertical_position)
    {
        const VlcTree& type_table = d.coding_type_ == 1 ? tables().type_i
                                    : d.coding_type_ == 2 ? tables().type_p
                                                          : tables().type_b;
        qscale = quantiser_scale(static_cast<int>(br.read(5)));
        if (br.peek(1)) {
            br.skip(1 + 1 + 7);
            while (br.read(1)) br.skip(8);
        } else {
            br.skip(1);
        }
        reset_dc();
        const int mb_count = mb_width * static_cast<int>(d.height_ / 16);
        int prev = (vertical_position - 1) * mb_width - 1;
        bool first = true;
        for (;;) {
            int increment = 0;
            for (;;) {
                const int v = br.vlc(tables().mba);
                if (v == INT32_MIN) return false;
                if (v == kMbaEscape) {
                    increment += 33;
                    continue;
                }
                increment += v;
                break;
            }
            if (!first)
                for (int k = 1; k < increment; ++k) {
                    if (prev + k >= mb_count) return false;
                    skipped(prev + k);
                }
            const int addr = prev + increment;
            if (addr < 0 || addr >= mb_count) return false;
            first = false;
            prev = addr;

            const int flags = br.vlc(type_table);
            if (flags == INT32_MIN) return false;
            const bool intra = flags & kIntra;
            if (flags & kQuant) qscale = quantiser_scale(static_cast<int>(br.read(5)));
            if ((flags & kMvForward) || (intra && d.concealment_vectors_))
                if (!motion_vectors(0)) return false;
            if (flags & kMvBackward)
                if (!motion_vectors(1)) return false;
            if (intra && d.concealment_vectors_) br.skip(1);
            int cbp = intra ? 63 : 0;
            if (flags & kPattern) {
                cbp = br.vlc(tables().cbp);
                if (cbp == INT32_MIN) return false;
            }

            if (!intra) reset_dc();
            if (intra && !d.concealment_vectors_) std::memset(pmv, 0, sizeof pmv);
            if (d.coding_type_ == 2 && !intra && !(flags & kMvForward)) std::memset(pmv, 0, sizeof pmv); // no MC

            int coeffs[6][64];
            for (int b = 0; b < 6; ++b)
                if (cbp & (32 >> b))
                    if (!block(b, intra, coeffs[b])) return false;

            int mv[2][2] = {{pmv[0][0], pmv[0][1]}, {pmv[1][0], pmv[1][1]}};
            if (d.coding_type_ == 2 && !(flags & kMvForward)) mv[0][0] = mv[0][1] = 0;
            reconstruct(addr % mb_width, addr / mb_width, intra, flags, mv, cbp, coeffs);
            last_flags = flags & (kMvForward | kMvBackward);
            std::memcpy(last_mv, mv, sizeof mv);

            if (br.overrun()) return false;
            if (br.peek(23) == 0) return true; // next start code: end of slice
        }
    }
};

bool Mpeg2Decoder::decode_slice(int vertical_position)
{
    Mpeg2SliceDecoder s{*this, BitReader(es_, pos_ + 4), static_cast<int>(width_ / 16)};
    if (!s.run(vertical_position)) {
        error_ = "corrupt slice at stream offset " + std::to_string(pos_);
        return false;
    }
    pos_ = s.br.byte_pos();
    return true;
}

bool Mpeg2Decoder::decode_picture(VideoFrame& out, int* coding_type)
{
    if (!width_) {
        error_ = "picture before the sequence header";
        return false;
    }
    BitReader br(es_, pos_ + 4);
    br.skip(10); // temporal reference
    coding_type_ = static_cast<int>(br.read(3));
    if (coding_type_ < 1 || coding_type_ > 3) {
        error_ = "unsupported picture coding type " + std::to_string(coding_type_);
        return false;
    }
    if ((coding_type_ == 2 && !have_backward_) || (coding_type_ == 3 && !(have_forward_ && have_backward_))) {
        // Pictures referencing frames before the stream start (open GOP at the beginning): skip them.
        pos_ += 4;
        *coding_type = 0;
        return true;
    }
    pos_ += 4;
    alloc_frame(current_, width_, height_);
    for (;;) {
        pos_ = find_start_code(es_, pos_);
        if (pos_ + 4 > es_.size()) break;
        const u8 code = es_[pos_ + 3];
        if (code == 0xB5) {
            if (!parse_extension()) return false;
        } else if (code == 0xB2) {
            pos_ += 4;
        } else if (code >= 0x01 && code <= 0xAF) {
            if (!decode_slice(code)) return false;
        } else {
            break; // next picture, GOP or sequence code: leave it for next_frame()
        }
    }
    out = current_;
    *coding_type = coding_type_;
    return true;
}

std::optional<VideoFrame> Mpeg2Decoder::next_frame()
{
    if (!error_.empty()) return std::nullopt;
    for (;;) {
        pos_ = find_start_code(es_, pos_);
        if (pos_ + 4 > es_.size()) {
            if (!ended_ && have_backward_) { // flush the last anchor
                ended_ = true;
                have_backward_ = false;
                return backward_;
            }
            return std::nullopt;
        }
        const u8 code = es_[pos_ + 3];
        if (code == 0xB3) {
            if (!parse_sequence_header()) return std::nullopt;
        } else if (code == 0xB5) {
            if (!parse_extension()) return std::nullopt;
        } else if (code == 0x00) {
            VideoFrame decoded;
            int type = 0;
            if (!decode_picture(decoded, &type)) return std::nullopt;
            if (type == 3) return decoded; // B pictures are displayed at once
            if (type == 1 || type == 2) {
                // Anchors are displayed when the next anchor arrives.
                std::optional<VideoFrame> show;
                if (have_backward_) show = backward_;
                forward_ = std::move(backward_);
                have_forward_ = have_backward_;
                backward_ = std::move(decoded);
                have_backward_ = true;
                if (show) return show;
            }
        } else if (code == 0xB7) { // sequence end: show the last anchor
            pos_ += 4;
            if (have_backward_) {
                have_backward_ = false;
                have_forward_ = false;
                return backward_;
            }
        } else {
            pos_ += 4; // GOP header, user data, anything else
        }
    }
}

} // namespace txrd2r
