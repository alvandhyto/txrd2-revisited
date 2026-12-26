// Plays a music track from the stream on the disc, a few blocks at a time, or one of the front end's songs, which are notes for a
// sound bank of their own (docs/formats/music.md, sequence.md, dev/AUDIO.md).
#pragma once

#include "audio/audio_out.hpp"
#include "audio/sequencer.hpp"
#include "formats/music.hpp"

#include <memory>
#include <optional>

namespace txrd2r {

class Vfs;

class MusicPlayer {
public:
    MusicPlayer(const Vfs& vfs, AudioOutput* audio, AudioOutput::Stream stream = AudioOutput::Stream::Music);

    bool ok() const { return index_.has_value(); }
    const MusicIndex* index() const { return index_ ? &*index_ : nullptr; }
    // The room the songs echo in; without it they don't.
    void set_room(const std::optional<Echo::Room>& room) { room_ = room; }
    // Starts track `n` from the beginning; the same track again keeps playing. −1 stops. A streamed track plays
    // `times` times, or on and on when that is 0; the songs always go on.
    void play(int track, int times = 0);
    int track() const { return track_; }
    void pause(bool paused); // it goes on where it stopped; another track starts unpaused
    void set_gain(float gain);
    // Once per game tick: keeps about half a second decoded ahead of the device.
    void tick();

private:
    bool load_song(int song);

    const Vfs& vfs_;
    AudioOutput* audio_;
    AudioOutput::Stream stream_;
    std::optional<MusicIndex> index_;
    std::optional<Echo::Room> room_;
    std::unique_ptr<Sequencer> song_; // the last one, kept for when it is asked for again
    int song_number_ = -1;
    int track_ = -1;
    int times_ = 0; // left, this one too; 0 for ever
    std::size_t block_ = 0;
    AdpcmState left_, right_;
    std::vector<u8> buffer_;
    std::vector<i16> frames_;
};

} // namespace txrd2r
