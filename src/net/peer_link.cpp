#include "net/peer_link.hpp"

namespace txrd2r::net {

namespace {

constexpr u32 kMagic = 0x32445854; // TXD2
constexpr u64 kCallEvery = 250, kStatusEvery = 100, kUrgentEvery = 50, kStartedAgain = 1500; // ms
constexpr std::size_t kMostRace = 64; // packets kept for the game

u64 mixed(u64 v)
{
    v = (v ^ v >> 30) * 0xBF58476D1CE4E5B9ULL;
    v = (v ^ v >> 27) * 0x94D049BB133111EBULL;
    return v ^ v >> 31;
}
void put(Writer& w, u64 v) { w.word(static_cast<u32>(v)).word(static_cast<u32>(v >> 32)); }
u64 get(Reader& r)
{
    const u64 low = r.word();
    return low | u64{r.word()} << 32;
}

} // namespace

PeerLink::PeerLink(std::unique_ptr<Wire> wire, u32 build, u32 disc, u64 luck) : wire_(std::move(wire)), build_(build), disc_(disc), luck_(luck) {}

Writer PeerLink::start(Kind kind) const
{
    Writer w;
    w.word(kMagic).byte(static_cast<u8>(kind));
    put(w, session_);
    return w;
}

void PeerLink::listen()
{
    state_ = State::Listening;
    refusal_ = Refusal::None;
    session_ = 0;
}

void PeerLink::call(const Address& host)
{
    state_ = State::Calling;
    refusal_ = Refusal::None;
    peer_ = host;
    session_ = 0;
    nonce_ = luck_ = mixed(luck_ + 0x9E3779B97F4A7C15ULL);
    called_at_ = now_;
    last_sent_ = 0;
    if (timing_) send_hello();
}

void PeerLink::leave()
{
    if (state_ == State::Connected)
        for (int i = 0; i < 3; ++i) { // one of them may get lost
            Writer w = start(Kind::Bye);
            send(w);
        }
    if (state_ == State::Connected || state_ == State::Calling) state_ = State::Left;
}

void PeerLink::meet(const Address& peer, u64 session)
{
    peer_ = peer;
    session_ = session;
    state_ = State::Connected;
    last_heard_ = now_;
    last_sent_ = 0;
    their_status_.clear();
    their_number_ = confirmed_ = their_time_ = 0;
    ++status_number_;
    ping_ = -1;
    race_.clear();
}

void PeerLink::set_status(Bytes status)
{
    if (status == status_ || status.size() > kMostStatus) return;
    status_ = std::move(status);
    ++status_number_;
}

void PeerLink::send_hello()
{
    Writer w = start(Kind::Hello);
    put(w, nonce_);
    w.word(build_).word(disc_);
    send(w);
    last_sent_ = now_;
}

void PeerLink::send_status()
{
    Writer w = start(Kind::Status);
    w.word(static_cast<u32>(now_)).word(their_time_).word(static_cast<u32>(now_ - their_time_at_)).word(their_number_);
    const bool needed = confirmed_ != status_number_;
    w.word(status_number_).byte(needed ? 1 : 0);
    if (needed) w.block(status_);
    send(w);
    last_sent_ = now_;
}

void PeerLink::send_race(ByteSpan packet)
{
    if (state_ != State::Connected) return;
    Writer w = start(Kind::Race);
    w.raw(packet);
    send(w);
}

void PeerLink::tick(u64 now)
{
    if (!timing_) called_at_ = last_heard_ = now;
    now_ = now;
    timing_ = true;
    while (const auto d = wire_->receive()) take(*d);
    if (state_ == State::Calling) {
        if (now_ - called_at_ > kCallFor) state_ = State::NoAnswer;
        else if (last_sent_ == 0 || now_ - last_sent_ >= kCallEvery) send_hello();
    } else if (state_ == State::Connected) {
        if (silent_for() > kLostAfter) {
            state_ = State::Lost;
            return;
        }
        if (last_sent_ == 0 || now_ - last_sent_ >= (confirmed_ != status_number_ ? kUrgentEvery : kStatusEvery)) send_status();
    }
}

void PeerLink::take(const Datagram& d)
{
    Reader r(d.bytes);
    if (r.word() != kMagic) return;
    const auto kind = static_cast<Kind>(r.byte());
    const u64 session = get(r);
    if (!r.ok()) return;
    if (kind == Kind::Hello) return take_hello(d.from, r);
    if (kind == Kind::Welcome || kind == Kind::Refuse) {
        if (state_ != State::Calling || get(r) != nonce_) return;
        if (kind == Kind::Welcome) return meet(d.from, session);
        const u8 why = r.byte();
        refusal_ = why >= 1 && why <= 3 ? static_cast<Refusal>(why) : Refusal::Full;
        state_ = State::Refused;
        return;
    }
    if (state_ != State::Connected || session != session_) return;
    peer_ = d.from; // a router may have given it another port
    last_heard_ = now_;
    switch (kind) {
    case Kind::Bye: state_ = State::Left; break;
    case Kind::Status: take_status(r); break;
    case Kind::Race:
        if (race_.size() < kMostRace) race_.push_back(r.raw(r.left()));
        break;
    default: break;
    }
}

void PeerLink::take_hello(const Address& from, Reader& r)
{
    const u64 nonce = get(r);
    const u32 build = r.word(), disc = r.word();
    if (!r.ok()) return;
    if (state_ != State::Listening && state_ != State::Connected) return;
    const auto answer = [&](Kind kind, u64 session, Refusal why) {
        Writer w;
        w.word(kMagic).byte(static_cast<u8>(kind));
        put(w, session);
        put(w, nonce);
        w.byte(static_cast<u8>(why));
        wire_->send(from, w.take());
    };
    if (state_ == State::Connected) {
        // The answer to the same call again, if it got lost; one who listens has the nonce of the one it answered.
        if (nonce_ == nonce) return answer(Kind::Welcome, session_, Refusal::None);
        // Who has started again calls anew from the same place, while the old connection hasn't run out yet.
        if (from.host != peer_.host || silent_for() < kStartedAgain) return answer(Kind::Refuse, 0, Refusal::Full);
    }
    if (build != build_) return answer(Kind::Refuse, 0, Refusal::OtherBuild);
    if (disc != disc_) return answer(Kind::Refuse, 0, Refusal::OtherDisc);
    luck_ = mixed(luck_ ^ nonce);
    nonce_ = nonce;
    meet(from, luck_);
    answer(Kind::Welcome, session_, Refusal::None);
}

void PeerLink::take_status(Reader& r)
{
    const u32 sent = r.word(), echo = r.word(), held = r.word(), confirmed = r.word(), number = r.word();
    const bool with = r.byte() != 0;
    const Bytes status = with ? r.block() : Bytes{};
    if (!r.ok()) return;
    if (static_cast<i32>(sent - their_time_) > 0 || their_time_ == 0) {
        their_time_ = sent;
        their_time_at_ = now_;
    }
    if (echo != 0) {
        const int trip = static_cast<int>(static_cast<u32>(now_) - echo - held);
        if (trip >= 0 && trip < 10'000) ping_ = ping_ < 0 ? trip : (7 * ping_ + trip + 4) / 8;
    }
    if (static_cast<i32>(confirmed - confirmed_) > 0 && confirmed <= status_number_) confirmed_ = confirmed;
    if (with && static_cast<i32>(number - their_number_) > 0) {
        their_number_ = number;
        their_status_ = status;
    }
}

} // namespace txrd2r::net
