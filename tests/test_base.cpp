#include "test.hpp"

#include "base/bytes.hpp"
#include "base/sha1.hpp"
#include "disc/disc_id.hpp"

#include <string>
#include <vector>

using namespace txrd2r;

namespace {
ByteSpan as_bytes(const std::string& s) { return ByteSpan(reinterpret_cast<const u8*>(s.data()), s.size()); }
} // namespace

TXRD2R_TEST(sha1_known_vectors)
{
    CHECK(Sha1::hex(as_bytes("")) == "da39a3ee5e6b4b0d3255bfef95601890afd80709");
    CHECK(Sha1::hex(as_bytes("abc")) == "a9993e364706816aba3e25717850c26c9cd0d89d");
    CHECK(Sha1::hex(as_bytes("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq")) ==
          "84983e441c3bd26ebaae4aa1f95129e5e54670f1");
    // One million 'a' fed in odd-sized pieces exercises the buffering path.
    Sha1 s;
    const std::string chunk(997, 'a');
    std::size_t left = 1000000;
    while (left) {
        const std::size_t n = left < chunk.size() ? left : chunk.size();
        s.update(ByteSpan(reinterpret_cast<const u8*>(chunk.data()), n));
        left -= n;
    }
    const auto d = s.finish();
    CHECK(d[0] == 0x34 && d[1] == 0xaa && d[19] == 0x6f);
}

TXRD2R_TEST(endian_readers)
{
    const u8 b[4] = {0x12, 0x34, 0x56, 0x78};
    CHECK(read_le32(b) == 0x78563412u);
    CHECK(read_be32(b) == 0x12345678u);
    CHECK(read_le16(b) == 0x3412u);
}

TXRD2R_TEST(system_cnf_parsing)
{
    const auto cnf = parse_system_cnf("BOOT2 = cdrom0:\\SLUS_999.99;1\r\nVER = 1.00\r\nVMODE = PAL\r\n");
    REQUIRE(cnf.has_value());
    CHECK(cnf->exe_name == "SLUS_999.99");
    CHECK(cnf->version == "1.00");
    CHECK(cnf->vmode == "PAL");
    CHECK(!parse_system_cnf("VER = 1.00\n").has_value());
}
