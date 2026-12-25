// The connection between two players (docs/dev/ONLINE.md).
#include "test.hpp"
#include "test_wire.hpp"

#include "net/peer_link.hpp"
#include "net/rollback.hpp"
#include "net/room_code.hpp"
#include "net/udp_socket.hpp"

#include <map>
#include <memory>
#include <tuple>
#include <vector>

using namespace txrd2r;
using namespace txrd2r::net;

namespace {

constexpr Address kHost{0x64010203, kDefaultPort}, kGuest{0x64040506, 50000}, kThird{0x64070809, 50001};

struct Pair {
    Network net;
    PeerLink host{std::make_unique<TestWire>(net, kHost), 1, 7, 11}, guest{std::make_unique<TestWire>(net, kGuest), 1, 7, 22};
    void run(u64 ms)
    {
        for (const u64 end = net.now + ms; net.now < end; net.now += 16) {
            host.tick(net.now);
            guest.tick(net.now);
        }
    }
};

// Two numbers that only stay the same with the same inputs in the same order.
class Toy final : public Rollback::Game {
public:
    void step(const Rollback::Inputs& in) override
    {
        state_ = (state_ ^ in[0][0]) * 16777619U + in[1][0];
        ++frames_;
    }
    void keep(std::size_t slot) override { kept_[slot] = {state_, frames_}; }
    void back_to(std::size_t slot) override { std::tie(state_, frames_) = kept_[slot]; }
    u32 checksum() const override { return state_; }
    u32 state_ = 1;
    int frames_ = 0;

private:
    std::array<std::pair<u32, int>, Rollback::kSlots> kept_{};
};

} // namespace

TXRD2R_TEST(net_room_codes)
{
    Luck luck;
    for (int i = 0; i < 2000; ++i) {
        const Address a{luck.next(0x7FFF) << 17 ^ luck.next(0x7FFF) << 5 ^ 1U, i % 2 ? kDefaultPort : static_cast<u16>(1 + luck.next(30000))};
        const std::string code = room_code(a);
        CHECK(code.size() == (a.port == kDefaultPort ? 7U : 10U));
        CHECK(address_from_code(code) == a);
    }
    const std::string code = room_code(kHost);
    int noticed = 0, tried = 0;
    for (std::size_t at = 0; at < code.size(); ++at)
        for (const char c : std::string("0123456789ABCDEFGHJKMNPQRSTVWXYZ")) {
            std::string slip = code;
            if (slip[at] == c) continue;
            slip[at] = c;
            ++tried;
            noticed += address_from_code(slip) ? 0 : 1;
        }
    CHECK(noticed * 10 > tried * 7);
    std::string small = code.substr(0, 3) + "-" + code.substr(3) + " ";
    for (char& c : small) c = static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
    CHECK(address_from_code(small) == kHost);
    CHECK(!address_from_code("") && !address_from_code("0000000") && !address_from_code("ABC") && !address_from_code("12345678901"));
}

TXRD2R_TEST(net_addresses)
{
    CHECK(address_from_text("100.1.2.3", kDefaultPort) == kHost);
    CHECK(address_from_text("100.4.5.6:50000", kDefaultPort) == kGuest);
    CHECK(to_text(kGuest) == "100.4.5.6:50000");
    for (const char* wrong : {"", "100.1.2", "100.1.2.256", "1.2.3.4:", "1.2.3.4:0", "1.2.3.4:70000", "1.2.3.4x", "a.b.c.d", "1.2.3.4:5:6"})
        CHECK(!address_from_text(wrong, kDefaultPort));
}

TXRD2R_TEST(net_link_over_a_bad_line)
{
    Pair p;
    p.net.delay = 60, p.net.unsteady = 80, p.net.lost_of_100 = 30;
    p.host.set_status({1, 2, 3});
    p.guest.set_status({9});
    p.host.listen();
    p.guest.call(kHost);
    p.run(3000);
    CHECK(p.host.connected() && p.guest.connected());
    CHECK((p.guest.peer_status() == Bytes{1, 2, 3}) && p.host.peer_status() == Bytes{9});
    CHECK(p.host.ping() > 100 && p.host.ping() < 300 && p.guest.ping() > 100 && p.guest.ping() < 300);
    for (u8 i = 0; i < 40; ++i) { // the newest is what counts
        p.host.set_status(Bytes(900, i));
        p.run(30);
    }
    p.run(2000);
    CHECK(p.guest.peer_status() == Bytes(900, 39));
    p.host.send_race(Bytes{5, 6});
    p.guest.leave();
    p.run(500);
    CHECK(p.host.state() == PeerLink::State::Left && p.guest.state() == PeerLink::State::Left);
}

TXRD2R_TEST(net_link_refuses_and_loses)
{
    {
        Pair p;
        PeerLink other(std::make_unique<TestWire>(p.net, kThird), 2, 7, 3);
        p.host.listen();
        other.call(kHost);
        for (int i = 0; i < 20; ++i) p.net.now += 16, p.host.tick(p.net.now), other.tick(p.net.now);
        CHECK(other.state() == PeerLink::State::Refused && other.refusal() == PeerLink::Refusal::OtherBuild);
        CHECK(p.host.state() == PeerLink::State::Listening);
        PeerLink third(std::make_unique<TestWire>(p.net, kThird), 1, 7, 3);
        p.guest.call(kHost);
        p.run(500);
        third.call(kHost);
        for (int i = 0; i < 40; ++i) p.run(16), third.tick(p.net.now);
        CHECK(third.state() == PeerLink::State::Refused && third.refusal() == PeerLink::Refusal::Full);
        CHECK(p.host.connected() && p.guest.connected());
        // The guest's game was closed and started again
        PeerLink again(std::make_unique<TestWire>(p.net, kGuest), 1, 7, 99);
        for (int i = 0; i < 125; ++i) p.net.now += 16, p.host.tick(p.net.now);
        again.call(kHost);
        for (int i = 0; i < 40; ++i) p.net.now += 16, p.host.tick(p.net.now), again.tick(p.net.now);
        CHECK(again.connected() && p.host.connected());
    }
    Pair p;
    p.host.listen();
    p.guest.call(kHost);
    p.run(500);
    p.net.cut = true;
    p.run(PeerLink::kLostAfter + 200);
    CHECK(p.host.state() == PeerLink::State::Lost && p.guest.state() == PeerLink::State::Lost);
    p.guest.call(kHost);
    p.run(PeerLink::kCallFor + 200);
    CHECK(p.guest.state() == PeerLink::State::NoAnswer);
}

// Whatever comes in, nothing but the true other side changes anything.
TXRD2R_TEST(net_link_takes_rubbish)
{
    Pair p;
    p.host.set_status({4});
    p.host.listen();
    p.guest.call(kHost);
    p.run(300);
    TestWire stranger(p.net, kThird);
    Luck luck;
    for (int i = 0; i < 20000; ++i) {
        Bytes b(luck.next(60));
        for (u8& v : b) v = static_cast<u8>(luck.next(256));
        if (b.size() > 5 && i % 2) b[0] = 'T', b[1] = 'X', b[2] = 'D', b[3] = '2', b[4] = static_cast<u8>(luck.next(8));
        stranger.send(i % 3 ? kHost : kGuest, b);
        if (i % 50 == 0) p.run(16);
    }
    p.run(300);
    CHECK(p.host.connected() && p.guest.connected() && p.host.peer() == kGuest && p.guest.peer() == kHost);
    CHECK(p.guest.peer_status() == Bytes{4});
    Toy toy;
    Rollback r(toy, 0, 1);
    for (int i = 0; i < 20000; ++i) {
        Bytes b(luck.next(120));
        for (u8& v : b) v = static_cast<u8>(luck.next(i % 2 ? 256 : 3));
        r.take(b);
        if (r.ready()) r.advance({static_cast<u8>(i)});
    }
    CHECK(r.frame() >= 0);
}

TXRD2R_TEST(net_udp_on_this_machine)
{
    std::string error;
    auto a = UdpSocket::open(0, &error), b = UdpSocket::open(0, &error);
    if (!a || !b) return; // a machine without a network
    CHECK(a->port() != 0 && a->port() != b->port());
    CHECK(!UdpSocket::open(a->port(), &error) && !error.empty());
    const Address to{0x7F000001, a->port()};
    PeerLink host(std::move(a), 1, 1, 5), guest(std::move(b), 1, 1, 6);
    host.set_status({1});
    host.listen();
    guest.call(to);
    for (u64 now = 0; now < 200000 && !(guest.connected() && !guest.peer_status().empty()); now += 16) host.tick(now), guest.tick(now);
    CHECK(guest.connected() && guest.peer_status() == Bytes{1});
    for (const u32 own : own_addresses()) CHECK(own >> 24 != 127);
}

TXRD2R_TEST(net_rollback_agrees)
{
    for (const u32 delay : {0U, 3U, 9U}) {
        Toy one, two, alone;
        Rollback a(one, 0, 1), b(two, 1, 3);
        std::vector<std::pair<int, Bytes>> to_a, to_b;
        Luck luck{delay + 1};
        constexpr int kFrames = 3000;
        int now = 0;
        for (; now < 4 * kFrames && (a.known() < kFrames || b.known() < kFrames); ++now) {
            const auto turn = [&](Rollback& r, std::vector<std::pair<int, Bytes>>& in, std::vector<std::pair<int, Bytes>>& out, int salt) {
                for (auto it = in.begin(); it != in.end();) {
                    if (it->first > now) { ++it; continue; }
                    r.take(it->second);
                    it = in.erase(it);
                }
                if (r.ready() && r.frame() < kFrames) r.advance({static_cast<u8>(r.frame() / 7 * salt)});
                if (luck.next(100) >= 15) out.emplace_back(now + static_cast<int>(delay + luck.next(3)), r.packet());
            };
            turn(a, to_a, to_b, 3);
            if (now > 40) turn(b, to_b, to_a, 5);
            CHECK(a.frame() - a.known() <= Rollback::kMostAhead && b.frame() - b.known() <= Rollback::kMostAhead);
        }
        a.ready(), b.ready();
        for (int f = 0; f < kFrames; ++f)
            alone.step({Rollback::Input{static_cast<u8>(f < 1 ? 0 : (f - 1) / 7 * 3)}, Rollback::Input{static_cast<u8>(f < 3 ? 0 : (f - 3) / 7 * 5)}});
        CHECK(a.known() == kFrames && b.known() == kFrames);
        CHECK(one.checksum() == alone.checksum() && two.checksum() == alone.checksum());
        CHECK(!a.apart() && !b.apart());
        CHECK(now < kFrames + kFrames / 5);
    }
}

TXRD2R_TEST(net_rollback_notices_different_games)
{
    Toy one, two;
    two.state_ = 2;
    Rollback a(one, 0, 0), b(two, 1, 0);
    for (int i = 0; i < 100; ++i) {
        if (a.ready()) a.advance({});
        if (b.ready()) b.advance({});
        a.take(b.packet());
        b.take(a.packet());
    }
    CHECK(a.apart() && b.apart());
}
