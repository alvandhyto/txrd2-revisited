#include "game/movie_player.hpp"

#include "audio/audio_out.hpp"
#include "base/log.hpp"
#include "formats/pss.hpp"
#include "render/renderer2d.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>

namespace txrd2r {

MoviePlayer::MoviePlayer(const Vfs& vfs, u32 entry, AudioOutput* audio, bool loop) : audio_(audio)
{
    // The whole file is read and demuxed up front. Simple, but it takes a moment for the 130 MB opening movie;
    // streaming playback is a known gap (docs/dev/APP.md).
    auto file = vfs.load(entry, &error_);
    if (!file) {
        TXRD2R_LOG_ERROR("movie %u: %s", entry, error_.c_str());
        finished_ = true;
        return;
    }
    auto streams = demux_pss(*file, &error_);
    if (!streams) {
        TXRD2R_LOG_ERROR("movie %u: %s", entry, error_.c_str());
        finished_ = true;
        return;
    }
    if (audio_ && !streams->audio.empty()) {
        std::string why;
        if (auto a = parse_pss_audio(streams->audio, &why)) {
            if (a->channels == 2) {
                audio_rate_ = a->rate;
                pcm_ = std::make_shared<const std::vector<i16>>(std::move(a->pcm));
            } else {
                TXRD2R_LOG_ERROR("movie %u: %u-channel audio not handled", entry, a->channels);
            }
        } else {
            TXRD2R_LOG_ERROR("movie %u audio: %s", entry, why.c_str());
        }
    }
    if (loop) loop_video_ = streams->video;
    decoder_ = std::make_unique<Mpeg2Decoder>(std::move(streams->video));
}

MoviePlayer::~MoviePlayer()
{
    if (audio_ && voice_) audio_->stop(voice_);
}

void MoviePlayer::tick()
{
    if (finished_ || !decoder_) return;
    if (pcm_ && !audio_started_) {
        // The sound starts with the first picture. [I] (pss.md §3: the streams' time stamps aren't read yet.)
        voice_ = audio_->play_stereo(pcm_, audio_rate_, 1.0f);
        audio_started_ = true;
    }
    // While the sound plays, the video follows it; otherwise 60 ticks a second.
    const double heard = voice_ ? audio_->position(voice_) : -1.0;
    if (heard >= 0) clock_ = std::max(clock_, heard);
    else clock_ += 1.0 / 60.0;
    while (clock_ >= next_frame_at_) {
        auto frame = decoder_->next_frame();
        if (!frame && decoder_->error().empty() && !loop_video_.empty()) {
            decoder_ = std::make_unique<Mpeg2Decoder>(loop_video_);
            frame = decoder_->next_frame();
        }
        if (!frame) {
            if (!decoder_->error().empty()) TXRD2R_LOG_ERROR("movie: %s", decoder_->error().c_str());
            finished_ = true;
            return;
        }
        width_ = frame->width;
        height_ = frame->height;
        rgba_ = frame->to_rgba();
        dirty_ = true;
        const double rate = decoder_->frame_rate() > 0 ? decoder_->frame_rate() : 30000.0 / 1001.0;
        next_frame_at_ += 1.0 / rate;
    }
}

Texture* MoviePlayer::texture(Renderer2D& r)
{
    if (rgba_.empty()) return nullptr;
    Texture* tex = r.streaming_texture(width_, height_);
    if (tex && dirty_) {
        r.update_streaming_texture(*tex, rgba_);
        dirty_ = false;
    }
    return tex;
}

void MoviePlayer::draw(Renderer2D& r)
{
    if (const Texture* tex = texture(r)) r.draw_scaled(*tex, 0, 0, kScreenWidth, kScreenHeight);
}

void MoviePlayer::draw_at(Renderer2D& r, float x, float y, float scale)
{
    if (const Texture* tex = texture(r)) r.draw_scaled(*tex, x, y, scale * static_cast<float>(width_), scale * static_cast<float>(height_));
}

} // namespace txrd2r
