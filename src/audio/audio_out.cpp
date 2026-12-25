#include "audio/audio_out.hpp"

#include "base/log.hpp"

#include <SDL3/SDL.h>

#include <algorithm>

namespace txrd2r {

AudioOutput::~AudioOutput()
{
    if (stream_) SDL_DestroyAudioStream(stream_);
}

bool AudioOutput::open()
{
    if (!SDL_WasInit(SDL_INIT_AUDIO) && !SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        TXRD2R_LOG_ERROR("audio: %s (continuing without sound)", SDL_GetError());
        return false;
    }
    const SDL_AudioSpec spec{SDL_AUDIO_F32, 2, kRate};
    stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, &AudioOutput::callback, this);
    if (!stream_) {
        TXRD2R_LOG_ERROR("audio: %s (continuing without sound)", SDL_GetError());
        return false;
    }
    SDL_ResumeAudioStreamDevice(stream_);
    TXRD2R_LOG_INFO("audio: %d Hz stereo", kRate);
    return true;
}

void AudioOutput::hold(bool on)
{
    if (!stream_) return;
    if (on) SDL_PauseAudioStreamDevice(stream_);
    else SDL_ResumeAudioStreamDevice(stream_);
}

void AudioOutput::play(std::shared_ptr<const std::vector<i16>> pcm, double rate, double pitch, float left,
                       float right)
{
    if (!pcm || pcm->empty()) return;
    std::lock_guard<std::mutex> lock(mutex_);
    Voice v;
    v.pcm = std::move(pcm);
    v.rate = rate * pitch;
    v.step = v.rate / kRate;
    v.left = left;
    v.right = right;
    voices_.push_back(std::move(v));
}

int AudioOutput::play_stereo(std::shared_ptr<const std::vector<i16>> pcm, double rate, float gain)
{
    if (!pcm || pcm->size() < 2) return 0;
    std::lock_guard<std::mutex> lock(mutex_);
    Voice v;
    v.pcm = std::move(pcm);
    v.rate = rate;
    v.step = rate / kRate;
    v.left = v.right = gain;
    v.channels = 2;
    v.id = next_id_++;
    voices_.push_back(std::move(v));
    return voices_.back().id;
}

int AudioOutput::play_live(std::shared_ptr<const LoopedSound> sound, double rate, float left, float right)
{
    if (!sound || sound->pcm.empty()) return 0;
    std::lock_guard<std::mutex> lock(mutex_);
    Voice v;
    v.live = true;
    v.loop = sound->loop;
    v.pcm = std::shared_ptr<const std::vector<i16>>(sound, &sound->pcm);
    v.rate = rate;
    v.step = v.next_step = rate / kRate;
    v.left = v.next_left = left;
    v.right = v.next_right = right;
    v.id = next_id_++;
    voices_.push_back(std::move(v));
    return voices_.back().id;
}

void AudioOutput::change(int id, double rate, float left, float right)
{
    std::lock_guard<std::mutex> lock(mutex_);
    for (Voice& v : voices_) {
        if (!id || v.id != id) continue;
        v.next_step = rate / kRate;
        v.next_left = left;
        v.next_right = right;
    }
}

void AudioOutput::release(int id, float seconds)
{
    std::lock_guard<std::mutex> lock(mutex_);
    for (Voice& v : voices_)
        if (id && v.id == id) v.fade_step = 1 / std::max(1.0f, seconds * kRate);
}

void AudioOutput::stop(int id)
{
    std::lock_guard<std::mutex> lock(mutex_);
    voices_.erase(std::remove_if(voices_.begin(), voices_.end(), [id](const Voice& v) { return id && v.id == id; }),
                  voices_.end());
}

void AudioOutput::set_echo_room(const Echo::Room* room)
{
    std::lock_guard<std::mutex> lock(mutex_);
    echo_gain_ = 0;
    if (room) echo_.set_room(*room);
    else echo_.clear();
}

void AudioOutput::set_echo_level(int level)
{
    std::lock_guard<std::mutex> lock(mutex_);
    echo_gain_ = static_cast<float>(level) / 0x8000;
}

double AudioOutput::position(int id)
{
    std::lock_guard<std::mutex> lock(mutex_);
    for (const Voice& v : voices_)
        if (id && v.id == id) return v.pos / v.rate;
    return -1;
}

void AudioOutput::music_queue(Stream s, const std::vector<i16>& frames, double rate)
{
    std::lock_guard<std::mutex> lock(mutex_);
    Queue& q = queue(s);
    // Drop what has been played before appending, so the queue stays short.
    const std::size_t done = static_cast<std::size_t>(q.pos);
    if (done > 0) {
        q.frames.erase(q.frames.begin(), q.frames.begin() + static_cast<std::ptrdiff_t>(std::min(done * 2, q.frames.size())));
        q.pos -= static_cast<double>(done);
    }
    q.rate = rate;
    q.frames.insert(q.frames.end(), frames.begin(), frames.end());
}

double AudioOutput::music_buffered_seconds(Stream s)
{
    std::lock_guard<std::mutex> lock(mutex_);
    const Queue& q = queue(s);
    const double left = static_cast<double>(q.frames.size() / 2) - q.pos;
    return left > 0 ? left / q.rate : 0.0;
}

void AudioOutput::music_clear(Stream s)
{
    std::lock_guard<std::mutex> lock(mutex_);
    Queue& q = queue(s);
    q.frames.clear();
    q.pos = 0;
    q.paused = false;
}

void AudioOutput::music_pause(Stream s, bool paused)
{
    std::lock_guard<std::mutex> lock(mutex_);
    queue(s).paused = paused;
}

void AudioOutput::mix_queue(Queue& q, float* out, int frames)
{
    if (q.paused) return;
    const std::size_t n = q.frames.size() / 2;
    const double step = q.rate / kRate;
    const float gain = q.gain.load(std::memory_order_relaxed);
    for (int f = 0; f < frames; ++f) {
        const std::size_t i = static_cast<std::size_t>(q.pos);
        if (i + 1 >= n) break; // wait for more (an underrun is silence, not a crash)
        const float t = static_cast<float>(q.pos - static_cast<double>(i));
        for (std::size_t c = 0; c < 2; ++c) {
            const float a = q.frames[2 * i + c], b = q.frames[2 * (i + 1) + c];
            out[2 * f + static_cast<int>(c)] += (a + (b - a) * t) / 32768.0f * gain;
        }
        q.pos += step;
    }
}

void AudioOutput::mix_live(Voice& v, float* out, int frames)
{
    const std::vector<i16>& s = *v.pcm;
    const std::size_t n = s.size(), back = v.loop < 0 ? 0 : n - static_cast<std::size_t>(v.loop);
    const double step_on = (v.next_step - v.step) / frames;
    const float left_on = (v.next_left - v.left) / static_cast<float>(frames), right_on = (v.next_right - v.right) / static_cast<float>(frames);
    for (int f = 0; f < frames && v.fade > 0 && v.pos < static_cast<double>(n); ++f) {
        const std::size_t i = static_cast<std::size_t>(v.pos);
        const float a = s[i], b = i + 1 < n ? s[i + 1] : back > 0 ? s[i + 1 - back] : 0;
        const float x = (a + (b - a) * static_cast<float>(v.pos - static_cast<double>(i))) / 32768.0f * v.fade;
        out[2 * f] += x * v.left;
        out[2 * f + 1] += x * v.right;
        v.step += step_on;
        v.left += left_on;
        v.right += right_on;
        v.fade -= v.fade_step;
        v.pos += v.step;
        while (back > 0 && v.pos >= static_cast<double>(n)) v.pos -= static_cast<double>(back);
    }
    v.step = v.next_step; // exactly
    v.left = v.next_left;
    v.right = v.next_right;
}

void AudioOutput::mix(float* out, int frames)
{
    std::fill(out, out + 2 * frames, 0.0f);
    std::lock_guard<std::mutex> lock(mutex_);
    for (Queue& q : queues_) mix_queue(q, out, frames);
    live_.assign(static_cast<std::size_t>(2 * frames), 0.0f);
    for (Voice& v : voices_) {
        if (v.live) {
            mix_live(v, live_.data(), frames);
            continue;
        }
        const std::vector<i16>& s = *v.pcm;
        const std::size_t n = v.frames();
        const std::size_t ch = static_cast<std::size_t>(v.channels);
        for (int f = 0; f < frames; ++f) {
            const std::size_t i = static_cast<std::size_t>(v.pos);
            if (i >= n) break;
            const float t = static_cast<float>(v.pos - static_cast<double>(i));
            // Linear interpolation between neighbouring frames, per channel.
            auto at = [&](std::size_t frame, std::size_t c) { return frame < n ? static_cast<float>(s[frame * ch + c]) : 0.0f; };
            const float l0 = at(i, 0), l1 = at(i + 1, 0);
            const float r0 = at(i, ch - 1), r1 = at(i + 1, ch - 1);
            out[2 * f] += (l0 + (l1 - l0) * t) / 32768.0f * v.left;
            out[2 * f + 1] += (r0 + (r1 - r0) * t) / 32768.0f * v.right;
            v.pos += v.step;
        }
    }
    for (std::size_t i = 0; i < live_.size(); ++i) out[i] += live_[i];
    echo_.process(live_.data(), out, frames, echo_gain_);
    voices_.erase(std::remove_if(voices_.begin(), voices_.end(),
                                 [](const Voice& v) { return static_cast<std::size_t>(v.pos) >= v.frames() || v.fade <= 0; }),
                  voices_.end());
    for (int i = 0; i < 2 * frames; ++i) out[i] = std::clamp(out[i], -1.0f, 1.0f);
}

void AudioOutput::callback(void* user, SDL_AudioStream* stream, int additional, int /*total*/)
{
    auto* self = static_cast<AudioOutput*>(user);
    const int frames = additional / static_cast<int>(2 * sizeof(float));
    if (frames <= 0) return;
    self->scratch_.resize(static_cast<std::size_t>(2 * frames));
    self->mix(self->scratch_.data(), frames);
    SDL_PutAudioStreamData(stream, self->scratch_.data(), frames * static_cast<int>(2 * sizeof(float)));
}

} // namespace txrd2r
