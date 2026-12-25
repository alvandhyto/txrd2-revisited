// Plays a music track from the stream on the disc, a few blocks at a time (docs/formats/music.md, dev/AUDIO.md).
#pragma once

#include "audio/audio_out.hpp"
#include "formats/music.hpp"

#include <optional>

namespace txrd2r {

class Vfs;

class MusicPlayer {
public:
    MusicPlayer(const Vfs& vfs, AudioOutput* audio, AudioOutput::Stream stream = AudioOutput::Stream::Music);

    bool ok() const { return index_.has_value(); }
    const MusicIndex* index() const { return index_ ? &*index_ : nullptr; }
    // Starts track `n` from the beginning; the same track again keeps playing. −1 stops.
    void play(int track);
    int track() const { return track_; }
    void pause(bool paused); // it goes on where it stopped; another track starts unpaused
    void set_gain(float gain);
    // Once per game tick: keeps about half a second decoded ahead of the device.
    void tick();

private:
    const Vfs& vfs_;
    AudioOutput* audio_;
    AudioOutput::Stream stream_;
    std::optional<MusicIndex> index_;
    int track_ = -1;
    std::size_t block_ = 0;
    AdpcmState left_, right_;
    std::vector<u8> buffer_;
    std::vector<i16> frames_;
};

} // namespace txrd2r
