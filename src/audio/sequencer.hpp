// Plays a sequence on its sound bank into sound, sample by sample (docs/formats/sequence.md §3).
#pragma once

#include "audio/echo.hpp"
#include "audio/note_player.hpp"
#include "formats/sequence.hpp"

#include <array>
#include <vector>

namespace txrd2r {

class Sequencer {
public:
    // `room`: what the bank's sounds echo in, null for nothing.
    Sequencer(Sequence song, LoadedBank bank, const Echo::Room* room);
    Sequencer(const Sequencer&) = delete; // its voices point into its bank
    Sequencer& operator=(const Sequencer&) = delete;

    void restart();
    // Adds the next `frames` stereo frames at AudioOutput::kRate to `out`, for the music's queue: at the level the game has with BGM VOLUME
    // right up, once the queue's own gain for that is on it. It never ends.
    void render(int frames, std::vector<i16>& out);

private:
    static constexpr std::size_t kChannels = 16;
    struct Channel {
        u8 program = 0;
        int volume = 127, pan = 0x40, bend = kBendCentre;
    };
    struct Voice {
        const LoopedSound* sound = nullptr;
        const BankSample* sample = nullptr;
        const BankSplit* split = nullptr;
        const BankProgram* program = nullptr;
        double rate = 0; // of the recording
        double at = 0, step = 1;
        u8 channel = 0, note = 0;
        int velocity = 127;
        float left = 0, right = 0;
        float level = 1, keep = 1, drop = 0; // of its envelope: times `keep` a frame while held, less `drop` afterwards
        bool held = true;
    };

    void play(const SequenceEvent& e);
    void start(u8 channel, u8 note, int velocity);
    void tune(Voice& v) const; // by its channel
    void mix(Voice& v, int frames);

    Sequence song_;
    LoadedBank bank_;
    Echo echo_;
    std::array<Channel, kChannels> channels_{};
    std::vector<Voice> voices_;
    std::size_t next_ = 0;      // event
    double tick_ = 0;           // where the song is
    double ticks_a_frame_ = 0;
    std::array<std::size_t, 128> loops_{}; // the event after each loop's start
    std::vector<float> dry_, wet_;
};

} // namespace txrd2r
