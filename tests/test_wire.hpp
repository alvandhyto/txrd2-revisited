// A network for tests: machines on it, a line that takes its time, and what gets lost on the way.
#pragma once

#include "test.hpp"

#include "net/wire.hpp"

#include <optional>
#include <vector>

namespace txrd2r::net {

struct Luck {
    u32 state = 1;
    u32 next(u32 below) { return ((state = state * 1103515245U + 12345U) >> 16 & 0x7FFF) % below; }
};

// Machines on a network that takes its time and loses things.
struct Network {
    struct Moving {
        u64 due;
        Address from, to;
        Bytes bytes;
    };
    std::vector<Moving> on_the_way;
    u64 now = 1000;
    u32 delay = 0, unsteady = 1, lost_of_100 = 0;
    bool cut = false;
    Luck luck;
};
class TestWire final : public Wire {
public:
    TestWire(Network& net, Address own) : net_(net), own_(own) {}
    void send(const Address& to, ByteSpan bytes) override
    {
        if (net_.cut || net_.luck.next(100) < net_.lost_of_100) return;
        net_.on_the_way.push_back({net_.now + net_.delay + net_.luck.next(net_.unsteady), own_, to, {bytes.begin(), bytes.end()}});
        CHECK(bytes.size() <= kLargest);
    }
    std::optional<Datagram> receive() override
    {
        for (auto it = net_.on_the_way.begin(); it != net_.on_the_way.end(); ++it) {
            if (!(it->to == own_) || it->due > net_.now) continue;
            Datagram d{it->from, std::move(it->bytes)};
            net_.on_the_way.erase(it);
            return d;
        }
        return std::nullopt;
    }

private:
    Network& net_;
    Address own_;
};

} // namespace txrd2r::net
