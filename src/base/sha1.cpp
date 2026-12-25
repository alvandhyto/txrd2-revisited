#include "base/sha1.hpp"

#include <cstring>

namespace txrd2r {

namespace {

constexpr u32 rotl(u32 x, int n) { return (x << n) | (x >> (32 - n)); }

} // namespace

Sha1::Sha1() : h_{0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u} {}

void Sha1::block(const u8* p)
{
    u32 w[80];
    for (int i = 0; i < 16; ++i) w[i] = read_be32(p + 4 * i);
    for (int i = 16; i < 80; ++i) w[i] = rotl(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);

    u32 a = h_[0], b = h_[1], c = h_[2], d = h_[3], e = h_[4];
    for (int i = 0; i < 80; ++i) {
        u32 f, k;
        if (i < 20) {
            f = (b & c) | (~b & d);
            k = 0x5A827999u;
        } else if (i < 40) {
            f = b ^ c ^ d;
            k = 0x6ED9EBA1u;
        } else if (i < 60) {
            f = (b & c) | (b & d) | (c & d);
            k = 0x8F1BBCDCu;
        } else {
            f = b ^ c ^ d;
            k = 0xCA62C1D6u;
        }
        const u32 t = rotl(a, 5) + f + e + k + w[i];
        e = d;
        d = c;
        c = rotl(b, 30);
        b = a;
        a = t;
    }
    h_[0] += a;
    h_[1] += b;
    h_[2] += c;
    h_[3] += d;
    h_[4] += e;
}

void Sha1::update(ByteSpan data)
{
    total_bytes_ += data.size();
    std::size_t i = 0;
    if (buffered_) {
        const std::size_t take = std::min(data.size(), 64 - buffered_);
        std::memcpy(buffer_.data() + buffered_, data.data(), take);
        buffered_ += take;
        i = take;
        if (buffered_ < 64) return;
        block(buffer_.data());
        buffered_ = 0;
    }
    for (; i + 64 <= data.size(); i += 64) block(data.data() + i);
    buffered_ = data.size() - i;
    if (buffered_) std::memcpy(buffer_.data(), data.data() + i, buffered_);
}

std::array<u8, 20> Sha1::finish()
{
    const u64 bits = total_bytes_ * 8;
    u8 pad[128] = {0x80};
    const std::size_t pad_len = (buffered_ < 56) ? 56 - buffered_ : 120 - buffered_;
    for (int i = 0; i < 8; ++i) pad[pad_len + i] = static_cast<u8>(bits >> (56 - 8 * i));
    update(ByteSpan(pad, pad_len + 8));

    std::array<u8, 20> out{};
    for (int i = 0; i < 5; ++i)
        for (int j = 0; j < 4; ++j) out[4 * i + j] = static_cast<u8>(h_[i] >> (24 - 8 * j));
    return out;
}

std::string Sha1::hex(ByteSpan data)
{
    Sha1 s;
    s.update(data);
    const auto digest = s.finish();
    static const char* digits = "0123456789abcdef";
    std::string out;
    for (u8 b : digest) {
        out += digits[b >> 4];
        out += digits[b & 15];
    }
    return out;
}

} // namespace txrd2r
