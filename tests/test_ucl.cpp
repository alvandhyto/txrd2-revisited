// NRV2B (32-bit LE bit buffer) / UCL container tests against streams built by a small reference encoder written from
// docs/formats/ucl_nrv2b.md, so no game data or third-party test vectors are needed.

#include "test.hpp"

#include "formats/ucl.hpp"

#include <string>
#include <vector>

using namespace txrd2r;

namespace {

// Bits go MSB-first into 32-bit little-endian words; a word's 4 bytes are reserved in the output when its first
// bit is written, so they land exactly where the decoder will fetch them.
class Nrv2bWriter {
public:
    void bit(int b)
    {
        if (bits_used_ == 0) {
            bit_word_at_ = out_.size();
            out_.insert(out_.end(), 4, 0);
        }
        if (b) out_[bit_word_at_ + 3 - bits_used_ / 8] |= static_cast<u8>(0x80 >> (bits_used_ % 8));
        bits_used_ = (bits_used_ + 1) & 31;
    }
    void byte(u8 b) { out_.push_back(b); }

    // §3.2 / §3.3: value >= 2, binary digits after the leading 1, each followed by a "stop" flag.
    void gamma(u32 v)
    {
        int top = 31;
        while (!(v >> top)) --top;
        for (int i = top - 1; i >= 0; --i) {
            bit((v >> i) & 1);
            bit(i == 0);
        }
    }

    void literal(u8 b)
    {
        bit(1);
        byte(b);
    }

    void match(u32 offset, u32 count)
    {
        bit(0);
        if (offset == last_offset_) {
            gamma(2);
        } else {
            gamma(((offset - 1) >> 8) + 3);
            byte(static_cast<u8>((offset - 1) & 0xFF));
            last_offset_ = offset;
        }
        const u32 length = count - 1 - (offset > 0xD00 ? 1 : 0); // what the decoder must read
        if (length <= 3) {
            bit(length >> 1);
            bit(length & 1);
        } else {
            bit(0);
            bit(0);
            gamma(length - 2);
        }
    }

    void end()
    {
        bit(0);
        gamma(0x1000002);
        byte(0xFF);
    }

    std::vector<u8>& data() { return out_; }

private:
    std::vector<u8> out_;
    std::size_t bit_word_at_ = 0;
    int bits_used_ = 0;
    u32 last_offset_ = 1;
};

void put_be32(std::vector<u8>& v, u32 x)
{
    for (int s = 24; s >= 0; s -= 8) v.push_back(static_cast<u8>(x >> s));
}

std::vector<u8> wrap_container(const std::vector<u8>& block, u32 unpacked)
{
    std::vector<u8> c(kUclMagic, kUclMagic + 8);
    put_be32(c, 0);
    c.push_back(kUclMethodNrv2bTagged);
    c.push_back(10);
    put_be32(c, unpacked);
    put_be32(c, unpacked);
    put_be32(c, static_cast<u32>(block.size()));
    c.insert(c.end(), block.begin(), block.end());
    put_be32(c, 0);
    return c;
}

std::vector<u8> decode(const std::vector<u8>& stream, std::size_t size, bool* ok, std::size_t* used = nullptr)
{
    std::vector<u8> out(size);
    std::size_t u = 0, w = 0;
    *ok = nrv2b_le32_decode(stream, out, &u, &w);
    out.resize(w);
    if (used) *used = u;
    return out;
}

} // namespace

TXRD2R_TEST(nrv2b_literals_only)
{
    Nrv2bWriter w;
    const std::string text = "Wangan midnight";
    for (char c : text) w.literal(static_cast<u8>(c));
    w.end();
    bool ok = false;
    std::size_t used = 0;
    const auto out = decode(w.data(), text.size(), &ok, &used);
    CHECK(ok);
    CHECK(used == w.data().size());
    CHECK(std::string(out.begin(), out.end()) == text);
}

TXRD2R_TEST(nrv2b_matches_short_long_repeat_and_far)
{
    std::vector<u8> expect;
    Nrv2bWriter w;
    auto lit = [&](u8 b) {
        w.literal(b);
        expect.push_back(b);
    };
    auto copy = [&](u32 off, u32 n) {
        w.match(off, n);
        for (u32 i = 0; i < n; ++i) expect.push_back(expect[expect.size() - off]);
    };

    lit('a');
    lit('b');
    lit('c');
    copy(3, 2);    // shortest match, two-bit length
    copy(3, 40);   // overlapping copy with a gamma-coded length
    lit('x');
    copy(4, 5);    // new offset
    copy(4, 3);    // "same offset as last match" code
    for (int i = 0; i < 4000; ++i) lit(static_cast<u8>(i * 7));
    copy(3900, 6); // offset > 0xD00 gets the implicit extra byte
    copy(300, 300);
    w.end();

    bool ok = false;
    const auto out = decode(w.data(), expect.size(), &ok);
    CHECK(ok);
    CHECK(out == expect);
}

TXRD2R_TEST(nrv2b_rejects_bad_input)
{
    Nrv2bWriter w;
    w.literal('q');
    w.match(2, 3); // offset reaches before the start of the output
    w.end();
    bool ok = true;
    decode(w.data(), 64, &ok);
    CHECK(!ok);

    Nrv2bWriter t;
    for (int i = 0; i < 8; ++i) t.literal('z');
    t.end();
    auto truncated = t.data();
    truncated.resize(truncated.size() - 1); // cut the end marker
    decode(truncated, 64, &ok);
    CHECK(!ok);

    decode(t.data(), 4, &ok); // output buffer too small
    CHECK(!ok);
}

TXRD2R_TEST(ucl_container_roundtrip)
{
    Nrv2bWriter w;
    std::vector<u8> expect;
    for (int i = 0; i < 10; ++i) {
        w.literal(static_cast<u8>('0' + i));
        expect.push_back(static_cast<u8>('0' + i));
    }
    w.match(10, 30);
    for (int i = 0; i < 30; ++i) expect.push_back(expect[expect.size() - 10]);
    w.end();

    const auto container = wrap_container(w.data(), static_cast<u32>(expect.size()));
    std::string error;
    std::size_t used = 0;
    const auto out = ucl_unpack(container, expect.size(), &error, &used);
    REQUIRE(out.has_value());
    CHECK(*out == expect);
    CHECK(used == container.size());

    CHECK(!ucl_unpack(container, expect.size() + 1, &error).has_value()); // size check
    auto bad = container;
    bad[12] = 0x2D; // a different UCL method
    CHECK(!ucl_unpack(bad, 0, &error).has_value());
}

TXRD2R_TEST(ucl_stored_block)
{
    const std::vector<u8> payload = {1, 2, 3, 4, 5};
    const auto container = wrap_container(payload, 5); // in_len == out_len means stored
    std::string error;
    const auto out = ucl_unpack(container, 5, &error);
    REQUIRE(out.has_value());
    CHECK(*out == payload);
}
