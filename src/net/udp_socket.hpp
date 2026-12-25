// UDP, the one part of the network that is the system's (besides SDL, dev/ONLINE.md "The connection").
#pragma once

#include "net/wire.hpp"

#include <memory>
#include <vector>

namespace txrd2r::net {

class UdpSocket final : public Wire {
public:
    // `port` 0: any that is free.
    static std::unique_ptr<UdpSocket> open(u16 port, std::string* error);
    ~UdpSocket() override;
    UdpSocket(const UdpSocket&) = delete;
    UdpSocket& operator=(const UdpSocket&) = delete;

    void send(const Address& to, ByteSpan bytes) override;
    std::optional<Datagram> receive() override;
    u16 port() const;

private:
    explicit UdpSocket(std::intptr_t handle) : handle_(handle) {}
    std::intptr_t handle_;
};

// This machine's own addresses, the ones others are most likely to reach first: a private network over the internet such as
// Tailscale (100.64.0.0/10), then the home network. Without the machine's address for itself.
std::vector<u32> own_addresses();
// The address of a name such as a Tailscale machine's or a dynamic DNS one. Waits for the answer: not for the main thread.
std::optional<u32> look_up(const std::string& name);

} // namespace txrd2r::net
