#include "net/room_code.hpp"

namespace txrd2r::net {

namespace {

constexpr char kSigns[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ"; // five bits each, without I, L, O and U
constexpr int kShort = 7, kLong = 10;

u64 check(u64 v, int bits) // of the bits before it
{
    v = (v ^ v >> 29) * 0xBF58476D1CE4E5B9ULL;
    return (v ^ v >> 32) & ((1ULL << bits) - 1);
}

int value_of(char c)
{
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    if (c == 'O') c = '0';
    if (c == 'I' || c == 'L') c = '1';
    for (int i = 0; i < 32; ++i)
        if (kSigns[i] == c) return i;
    return -1;
}

} // namespace

std::string room_code(const Address& a)
{
    const bool plain = a.port == kDefaultPort;
    const int length = plain ? kShort : kLong, bits = plain ? 3 : 2;
    u64 v = plain ? u64{a.host} : u64{a.host} << 16 | a.port;
    v = v << bits | check(v, bits);
    std::string out(static_cast<std::size_t>(length), '0');
    for (int i = length - 1; i >= 0; --i, v >>= 5) out[static_cast<std::size_t>(i)] = kSigns[v & 31];
    return out;
}

std::optional<Address> address_from_code(const std::string& code)
{
    u64 v = 0;
    int length = 0;
    for (const char c : code) {
        if (c == ' ' || c == '-') continue;
        const int part = value_of(c);
        if (part < 0 || ++length > kLong) return std::nullopt;
        v = v << 5 | static_cast<u64>(part);
    }
    if (length != kShort && length != kLong) return std::nullopt;
    const bool plain = length == kShort;
    const int bits = plain ? 3 : 2;
    const u64 rest = v >> bits;
    if ((v & ((1ULL << bits) - 1)) != check(rest, bits)) return std::nullopt;
    const Address a = plain ? Address{static_cast<u32>(rest), kDefaultPort} : Address{static_cast<u32>(rest >> 16), static_cast<u16>(rest)};
    return a.host == 0 || a.port == 0 ? std::nullopt : std::optional(a);
}

} // namespace txrd2r::net
