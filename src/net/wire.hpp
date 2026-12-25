// What carries packets from one machine to another, and may lose, double or reorder them.
#pragma once

#include "net/packet.hpp"

#include <optional>
#include <string>

namespace txrd2r::net {

struct Address { // IPv4
    u32 host = 0; // 127.0.0.1 is 0x7F000001
    u16 port = 0;
    bool operator==(const Address&) const = default;
};
std::string to_text(const Address& a); // 127.0.0.1:47624
// Four numbers with points between them, with or without a port after a colon.
std::optional<Address> address_from_text(const std::string& text, u16 default_port);

struct Datagram {
    Address from;
    Bytes bytes;
};

class Wire {
public:
    static constexpr std::size_t kLargest = 1200; // bytes: such a packet goes through every line in one piece

    virtual ~Wire() = default;
    virtual void send(const Address& to, ByteSpan bytes) = 0;
    virtual std::optional<Datagram> receive() = 0; // what has come, if anything; never waits
};

} // namespace txrd2r::net
