// Audio output: one SDL audio stream, a software mixer (docs/dev/AUDIO.md).
#pragma once

#include "audio/echo.hpp"
#include "base/bytes.hpp"
#include "formats/sound_bank.hpp"

#include <array>
#include <atomic>
#include <memory>
#include <mutex>
#include <vector>

struct SDL_AudioStream;

namespace txrd2r {

class AudioOutput {
public:
    static constexpr int kRate = 48000;

    AudioOutput() = default;
    ~AudioOutput();
    AudioOutput(const AudioOutput&) = delete;
    AudioOutput& operator=(const AudioOutput&) = delete;

    // Opens the default playback device. Returns false (and logs) when there's none; play() then does nothing.
    bool open();
    void hold(bool on); // all of it stands still, for while the app is out of sight
    bool is_open() const { return stream_ != nullptr; }

    // Plays `pcm` (mono, `rate` Hz) once, resampled by `pitch`, with per-channel gains. `pcm` must outlive the
    // voice; sound banks keep their decoded sounds for the whole run.
    void play(std::shared_ptr<const std::vector<i16>> pcm, double rate, double pitch, float left, float right);
    // Plays interleaved stereo `pcm` at `rate` Hz; returns an id for stop() and position(). Used for movie audio.
    int play_stereo(std::shared_ptr<const std::vector<i16>> pcm, double rate, float gain);
    void stop(int id);
    // Plays a sound that goes on from its end at `loop`, if it has one, until stop() or release(). It can be changed as
    // it plays.
    int play_live(std::shared_ptr<const LoopedSound> sound, double rate, float left, float right);
    void change(int id, double rate, float left, float right); // reached over the next bit of sound mixed
    void release(int id, float seconds);  // fades it out, `seconds` from full
    // The room those sounds echo in, if any; the others don't. The echo keeps silent until it gets a level, 0 to 0x7FFF.
    void set_echo_room(const Echo::Room* room);
    void set_echo_level(int level);
    // Seconds of the voice played so far, or −1 when it has ended or was stopped.
    double position(int id);

    // Music (music.md): for each stream a queue of interleaved stereo frames at `rate`, refilled by the game thread.
    enum class Stream : u8 { Music, Place }; // the music; a race's sounds of the place under it (race_sound.md §7)
    void music_queue(Stream s, const std::vector<i16>& frames, double rate);
    double music_buffered_seconds(Stream s);
    void music_clear(Stream s);
    void music_pause(Stream s, bool paused); // it goes on where it stopped
    // Read by the device thread while mixing.
    void set_music_gain(Stream s, float g) { queue(s).gain.store(g, std::memory_order_relaxed); }

    // Mixes `frames` stereo frames into `out` (interleaved floats). Public for tests; the device calls it.
    void mix(float* out, int frames);

private:
    struct Voice {
        std::shared_ptr<const std::vector<i16>> pcm;
        double pos = 0, step = 1; // in frames (one sample per channel)
        float left = 1, right = 1;
        int channels = 1;
        int id = 0;
        double rate = kRate;
        bool live = false;             // of play_live()
        std::ptrdiff_t loop = -1;
        double next_step = 1;          // where change() takes a live voice
        float next_left = 1, next_right = 1;
        float fade = 1, fade_step = 0; // of release(), a frame
        std::size_t frames() const { return pcm->size() / static_cast<std::size_t>(channels); }
    };
    struct Queue {
        std::vector<i16> frames; // interleaved, not yet played
        double pos = 0;          // in frames
        double rate = kRate;
        bool paused = false;
        std::atomic<float> gain{1.0f};
    };
    Queue& queue(Stream s) { return queues_[static_cast<std::size_t>(s)]; }
    static void mix_queue(Queue& q, float* out, int frames);
    static void mix_live(Voice& v, float* out, int frames);
    static void callback(void* user, SDL_AudioStream* stream, int additional, int total);

    SDL_AudioStream* stream_ = nullptr;
    std::mutex mutex_;
    std::vector<Voice> voices_;
    std::vector<float> scratch_;
    std::vector<float> live_; // the live voices of one mix()
    Echo echo_;
    float echo_gain_ = 0;
    int next_id_ = 1;
    std::array<Queue, 2> queues_; // by Stream
};

} // namespace txrd2r
