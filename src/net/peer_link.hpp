// A connection between two copies of the game over a Wire (docs/dev/ONLINE.md "The connection").
//
// Each side has a status, a block of bytes that says all the other needs to know: whenever it changes the newest goes over until
// the other has it, so none of it can be lost or come in the wrong order. Beside it go the packets of a race, as they are.
#pragma once

#include "net/wire.hpp"

#include <memory>
#include <utility>
#include <vector>

namespace txrd2r::net {

class PeerLink {
public:
    enum class State : u8 {
        Listening, // for one to join
        Calling,   // the one who listens
        Connected,
        NoAnswer,  // to the call
        Refused,   // see `refusal`
        Lost,      // nothing came for too long
        Left,      // the other said goodbye
    };
    enum class Refusal : u8 { None, Full, OtherBuild, OtherDisc };
    static constexpr u64 kCallFor = 10'000, kLostAfter = 12'000; // ms
    static constexpr std::size_t kMostStatus = 1000;             // bytes

    // Both sides have to be built and to play alike: `build` is the network's own version, `disc` says what was read from the disc.
    // `luck` makes the connection one that a stranger can't guess.
    PeerLink(std::unique_ptr<Wire> wire, u32 build, u32 disc, u64 luck);

    void listen();
    void call(const Address& host);
    void leave(); // says goodbye; the state stays

    void tick(u64 now); // ms; often, also while nothing goes on

    State state() const { return state_; }
    Refusal refusal() const { return refusal_; }
    bool connected() const { return state_ == State::Connected; }
    const Address& peer() const { return peer_; }
    int ping() const { return ping_; }                    // ms there and back, −1: not known yet
    u64 silent_for() const { return now_ - last_heard_; } // ms

    void set_status(Bytes status);
    const Bytes& peer_status() const { return their_status_; } // empty until it has come

    void send_race(ByteSpan packet);
    std::vector<Bytes> take_race() { return std::exchange(race_, {}); }

private:
    enum class Kind : u8 { Hello = 1, Welcome, Refuse, Bye, Status, Race };
    Writer start(Kind kind) const;
    void send(Writer& w) { wire_->send(peer_, w.take()); }
    void send_hello();
    void send_status();
    void take(const Datagram& d);
    void take_hello(const Address& from, Reader& r);
    void take_status(Reader& r);
    void meet(const Address& peer, u64 session);

    std::unique_ptr<Wire> wire_;
    u32 build_, disc_;
    u64 luck_;
    State state_ = State::Listening;
    Refusal refusal_ = Refusal::None;
    Address peer_;
    u64 session_ = 0; // the host's choice
    u64 nonce_ = 0;   // the guest's, for this call
    u64 now_ = 0, called_at_ = 0, last_sent_ = 0, last_heard_ = 0;
    bool timing_ = false; // `now_` is set

    Bytes status_, their_status_;
    u32 status_number_ = 0, their_number_ = 0; // of the newest
    u32 confirmed_ = 0;                        // the newest of the own that has arrived
    u32 their_time_ = 0;                       // when they sent the latest, by their clock
    u64 their_time_at_ = 0;
    int ping_ = -1;
    std::vector<Bytes> race_;
};

} // namespace txrd2r::net
