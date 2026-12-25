// Plays a PSS movie from the archive in step with the 60 Hz game loop (docs/formats/pss.md).
#pragma once

#include "base/bytes.hpp"
#include "formats/mpeg2.hpp"

#include <memory>
#include <string>
#include <vector>

namespace txrd2r {

class AudioOutput;
class Renderer2D;
struct Texture;
class Vfs;

class MoviePlayer {
public:
    // `entry`: archive index of the movie (an external entry, build_archive.md §2.4).
    // `audio` may be null (no device, muted): the movie then plays silently on the 60 Hz clock.
    // `loop`: start again from the first picture at the end, without finishing (silent movies only).
    MoviePlayer(const Vfs& vfs, u32 entry, AudioOutput* audio = nullptr, bool loop = false);
    ~MoviePlayer();
    MoviePlayer(const MoviePlayer&) = delete;
    MoviePlayer& operator=(const MoviePlayer&) = delete;

    bool ok() const { return decoder_ != nullptr; }
    const std::string& error() const { return error_; }

    // Advances one 60 Hz tick, decoding a frame whenever the video clock passes the next frame time.
    void tick();
    bool finished() const { return finished_; }
    // Draws the current frame over the whole 640x448 screen.
    void draw(Renderer2D& r);
    // Draws it with its top-left at (x, y), at `scale` times its own size.
    void draw_at(Renderer2D& r, float x, float y, float scale = 1);
    bool has_picture() const { return !rgba_.empty(); }

private:
    Texture* texture(Renderer2D& r);

    std::vector<u8> loop_video_; // the video stream again, for a looping movie
    std::unique_ptr<Mpeg2Decoder> decoder_;
    std::vector<u8> rgba_;
    u32 width_ = 0, height_ = 0;
    bool dirty_ = false;
    bool finished_ = false;
    double clock_ = 0; // seconds of video shown so far
    double next_frame_at_ = 0;
    std::string error_;
    // Movie audio (pss.md §3). While it plays, its position is the movie's clock.
    AudioOutput* audio_ = nullptr;
    std::shared_ptr<const std::vector<i16>> pcm_;
    u32 audio_rate_ = 0;
    int voice_ = 0;
    bool audio_started_ = false;
};

} // namespace txrd2r
