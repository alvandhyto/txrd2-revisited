// Bytes for the network, low byte first, and back. A reader never goes beyond the end: what isn't there reads as nothing, and
// `ok` says so.
#pragma once

#include "base/bytes.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace txrd2r::net {

using Bytes = std::vector<u8>;

class Writer {
public:
    Writer& byte(u8 v) { return out_.push_back(v), *this; }
    Writer& half(u16 v) { return byte(static_cast<u8>(v)).byte(static_cast<u8>(v >> 8)); }
    Writer& word(u32 v) { return half(static_cast<u16>(v)).half(static_cast<u16>(v >> 16)); }
    Writer& raw(ByteSpan v) { return out_.insert(out_.end(), v.begin(), v.end()), *this; }
    // With its length in front; at most 65,535 bytes.
    Writer& block(ByteSpan v) { return half(static_cast<u16>(v.size())).raw(v); }
    Writer& text(const std::string& v) { return block({reinterpret_cast<const u8*>(v.data()), v.size()}); }
    Bytes take() { return std::move(out_); }

private:
    Bytes out_;
};

class Reader {
public:
    explicit Reader(ByteSpan in) : in_(in) {}

    u8 byte() { return has(1) ? in_[at_++] : u8{0}; }
    u16 half()
    {
        const u8 low = byte();
        return static_cast<u16>(low | byte() << 8);
    }
    u32 word()
    {
        const u32 low = half();
        return low | static_cast<u32>(half()) << 16;
    }
    Bytes raw(std::size_t count)
    {
        if (!has(count)) return {};
        at_ += count;
        return {in_.begin() + static_cast<std::ptrdiff_t>(at_ - count), in_.begin() + static_cast<std::ptrdiff_t>(at_)};
    }
    Bytes block() { return raw(half()); }
    std::string text()
    {
        const Bytes b = block();
        return {b.begin(), b.end()};
    }
    std::size_t left() const { return in_.size() - at_; }
    bool ok() const { return ok_; }

private:
    bool has(std::size_t count)
    {
        if (count <= left()) return ok_;
        at_ = in_.size();
        return ok_ = false;
    }

    ByteSpan in_;
    std::size_t at_ = 0;
    bool ok_ = true;
};

} // namespace txrd2r::net
