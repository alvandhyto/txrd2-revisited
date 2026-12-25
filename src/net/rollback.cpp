#include "net/rollback.hpp"

#include <cmath>
#include <iterator>

namespace txrd2r::net {

namespace {

constexpr int kMostSent = 60;       // inputs in a packet
constexpr float kNewest = 1.0f / 16; // the share of the newest measure in `ahead_`
constexpr float kTooFar = 0.75f;    // frames ahead of the other's clock before this one waits for a frame
constexpr int kBetweenWaits = 12;   // frames
constexpr std::size_t kSumsKept = 16;

} // namespace

Rollback::Rollback(Game& game, std::size_t own, int delay) : game_(game), own_(own), mine_known_(std::max(delay, 0))
{
    for (int f = 0; f < mine_known_; ++f) mine_[place(f)] = game.idle();
}

Rollback::Inputs Rollback::inputs(int frame)
{
    Inputs both;
    both[own_] = mine_[place(frame)];
    Input& other = both[1 - own_];
    if (frame < theirs_known_) other = theirs_[place(frame)];
    else other = theirs_known_ > 0 ? game_.guess(theirs_[place(theirs_known_ - 1)]) : game_.idle();
    guessed_[slot(frame)] = other;
    return both;
}

void Rollback::run(int frame)
{
    game_.keep(slot(frame));
    if (frame % kCheckEvery == 0) own_sums_[frame] = game_.checksum();
    game_.step(inputs(frame));
}

bool Rollback::ready()
{
    if (wrong_from_ >= 0) {
        game_.back_to(slot(wrong_from_));
        redone_ += now_ - wrong_from_;
        for (int f = wrong_from_; f < now_; ++f) run(f);
        wrong_from_ = -1;
    }
    compare();
    if (now_ - theirs_known_ >= kMostAhead) return false;
    if (now_ - confirmed_ >= static_cast<int>(kKept) / 2) return false;
    ++since_wait_;
    if (since_wait_ > kBetweenWaits && (ahead_ - others_ahead_) / 2 > kTooFar) {
        since_wait_ = 0;
        ahead_ -= 1;
        others_ahead_ += 1;
        return false;
    }
    return true;
}

void Rollback::advance(const Input& own)
{
    mine_[place(mine_known_)] = own;
    ++mine_known_;
    run(now_);
    ++now_;
}

Bytes Rollback::packet() const
{
    const int first = confirmed_, count = std::min(mine_known_ - first, kMostSent);
    Writer w;
    w.word(static_cast<u32>(now_)).word(static_cast<u32>(static_cast<i32>(std::lround(ahead_ * 256))));
    w.word(static_cast<u32>(theirs_known_)).word(static_cast<u32>(first)).byte(static_cast<u8>(count));
    for (int f = first; f < first + count; ++f) w.raw(mine_[place(f)]);
    // The newest checksum of a game that can't change any more
    auto sum = own_sums_.upper_bound(wrong_from_ >= 0 ? std::min(wrong_from_, known()) : known());
    if (sum == own_sums_.begin()) w.word(0).word(own_sums_.empty() ? 0 : own_sums_.begin()->second).byte(0);
    else {
        --sum;
        w.word(static_cast<u32>(sum->first)).word(sum->second).byte(1);
    }
    return w.take();
}

void Rollback::take(ByteSpan packet)
{
    Reader r(packet);
    const int their_now = static_cast<int>(r.word());
    const float their_ahead = static_cast<float>(static_cast<i32>(r.word())) / 256;
    const int confirmed = static_cast<int>(r.word()), first = static_cast<int>(r.word()), count = r.byte();
    const Bytes sent = r.raw(static_cast<std::size_t>(count) * kInputSize);
    const int sum_frame = static_cast<int>(r.word());
    const u32 sum = r.word();
    const bool with_sum = r.byte() != 0;
    if (!r.ok() || first < 0 || first > now_ + static_cast<int>(kKept) || their_now < 0) return;

    if (confirmed > confirmed_ && confirmed <= mine_known_) confirmed_ = confirmed;
    for (int i = 0; i < count; ++i) {
        const int frame = first + i;
        // Only the next one, and none so far ahead that one still needed would have to make room
        if (frame != theirs_known_ || frame >= now_ + static_cast<int>(kKept) / 2) continue;
        Input& in = theirs_[place(frame)];
        std::copy_n(sent.begin() + static_cast<std::ptrdiff_t>(i * static_cast<int>(kInputSize)), kInputSize, in.begin());
        if (frame < now_ && wrong_from_ < 0 && in != guessed_[slot(frame)]) wrong_from_ = frame;
        ++theirs_known_;
    }

    const auto measure = [&](float& mean, float value) { mean = heard_ ? mean + (value - mean) * kNewest : value; };
    measure(ahead_, std::clamp(static_cast<float>(now_ - their_now), -120.0f, 120.0f));
    if (std::isfinite(their_ahead)) measure(others_ahead_, std::clamp(their_ahead, -120.0f, 120.0f));
    heard_ = true;

    if (with_sum && sum_frame >= 0) {
        their_sums_[sum_frame] = sum;
        if (their_sums_.size() > kSumsKept) their_sums_.erase(their_sums_.begin());
    }
}

void Rollback::compare()
{
    const int final_before = known(); // the game before this frame can't change any more
    for (auto it = their_sums_.begin(); it != their_sums_.end() && it->first <= final_before;) {
        const auto mine = own_sums_.find(it->first);
        if (mine != own_sums_.end() && mine->second != it->second) apart_ = true;
        it = their_sums_.erase(it);
    }
    while (own_sums_.size() > kSumsKept) own_sums_.erase(own_sums_.begin());
}

} // namespace txrd2r::net
