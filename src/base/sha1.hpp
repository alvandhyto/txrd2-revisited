// SHA-1 (FIPS 180-4). Used only to identify disc releases by their executable, not for security.
#pragma once

#include "base/bytes.hpp"

#include <array>
#include <string>

namespace txrd2r {

class Sha1 {
public:
    Sha1();
    void update(ByteSpan data);
    std::array<u8, 20> finish();

    static std::string hex(ByteSpan data);

private:
    void block(const u8* p);

    std::array<u32, 5> h_;
    std::array<u8, 64> buffer_{};
    std::size_t buffered_ = 0;
    u64 total_bytes_ = 0;
};

} // namespace txrd2r
