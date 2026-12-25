// A game for two over a network where each machine works out all of it and only what the players press travels
// (docs/dev/ONLINE.md "The race"). Nobody waits for the other's buttons: until they arrive the other is taken to go on as in the
// last frame known, and where that was wrong the frames since are worked out again.
#pragma once

#include "net/packet.hpp"

#include <array>
#include <map>
#include <optional>

namespace txrd2r::net {

class Rollback {
public:
    static constexpr std::size_t kInputSize = 6;
    using Input = std::array<u8, kInputSize>; // what one player asks for in one frame
    using Inputs = std::array<Input, 2>;

    // What is played. The same inputs have to lead to the same game on every machine.
    class Game {
    public:
        virtual ~Game() = default;
        virtual void step(const Inputs& inputs) = 0;
        virtual void keep(std::size_t slot) = 0;    // the game as it is now, in one of kSlots places
        virtual void back_to(std::size_t slot) = 0; // and as it was there
        virtual u32 checksum() const = 0;
        virtual Input idle() const { return {}; } // nothing pressed
        // What a player who did `last` is taken to do in the frames after it.
        virtual Input guess(const Input& last) const { return last; }
    };

    static constexpr int kMostAhead = 14; // frames worked out without the other's inputs, before the game waits
    static constexpr std::size_t kSlots = kMostAhead + 2;
    static constexpr int kCheckEvery = 30; // frames, for the checksums

    // `own`: which of the two this machine's player is. What they press counts `delay` frames later: that much of the way to the
    // other is hidden without any guess.
    Rollback(Game& game, std::size_t own, int delay);

    // Works out again what was guessed wrong. False while the game has to wait, for the other's inputs or for the other to catch up.
    bool ready();
    // One frame, after `ready`.
    void advance(const Input& own);

    // To be sent once a frame, also while waiting and for a while after the end: it repeats what the other hasn't confirmed.
    Bytes packet() const;
    void take(ByteSpan packet);

    int frame() const { return now_; }                    // the next one
    int known() const { return std::min(now_, theirs_known_); } // frames before this one are final
    bool apart() const { return apart_; }                 // the two machines no longer play the same game
    int redone() const { return redone_; }                // frames worked out again, for the log

private:
    static constexpr std::size_t kKept = 256; // inputs
    static std::size_t place(int frame) { return static_cast<std::size_t>(frame) % kKept; }
    static std::size_t slot(int frame) { return static_cast<std::size_t>(frame) % kSlots; }
    Inputs inputs(int frame);
    void run(int frame); // one frame, from a game that is there
    void compare();

    Game& game_;
    std::size_t own_;
    int now_ = 0;
    int mine_known_ = 0;     // own inputs that are settled: frames below this
    int theirs_known_ = 0;
    int confirmed_ = 0;      // of the own, by the other
    int wrong_from_ = -1;    // the first frame that was guessed wrong; -1: none
    int redone_ = 0;
    std::array<Input, kKept> mine_{}, theirs_{};
    std::array<Input, kSlots> guessed_{}; // what the frames since `theirs_known_` were worked out with

    // How far the two clocks are apart: each tells how far it sees itself ahead, and half of the difference is no delay of the line.
    float ahead_ = 0, others_ahead_ = 0;
    bool heard_ = false;
    int since_wait_ = 0;

    std::map<int, u32> own_sums_, their_sums_; // of the game before a frame, every kCheckEvery frames
    bool apart_ = false;
};

} // namespace txrd2r::net
