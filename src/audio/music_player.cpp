#include "audio/music_player.hpp"

#include "base/log.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>

namespace txrd2r {

MusicPlayer::MusicPlayer(const Vfs& vfs, AudioOutput* audio, AudioOutput::Stream stream) : vfs_(vfs), audio_(audio), stream_(stream)
{
    std::string error;
    if (const auto data = vfs.load(kMusicIndexEntry, &error)) index_ = MusicIndex::decode(*data, &error);
    if (!index_) TXRD2R_LOG_ERROR("music index: %s", error.c_str());
}

bool MusicPlayer::load_song(int song)
{
    if (song == song_number_) {
        song_->restart();
        return true;
    }
    song_.reset();
    song_number_ = -1;
    const auto entry = static_cast<std::size_t>(song);
    std::string error;
    const auto data = vfs_.load(kSongEntries + 2 * kSongs + entry, &error);
    auto notes = data ? Sequence::decode(*data, &error) : std::nullopt;
    auto bank = notes ? LoadedBank::load(vfs_, kSongEntries + entry, kSongEntries + kSongs + entry, &error) : std::nullopt;
    if (!bank) {
        TXRD2R_LOG_ERROR("song %d: %s", song, error.c_str());
        return false;
    }
    song_ = std::make_unique<Sequencer>(std::move(*notes), std::move(*bank), room_ ? &*room_ : nullptr);
    song_number_ = song;
    return true;
}

void MusicPlayer::play(int track, int times)
{
    if (track == track_) return;
    const bool song = track >= kFirstSong && track < kFirstSong + static_cast<int>(kSongs);
    const bool streamed = index_ && track >= 0 && static_cast<std::size_t>(track) < index_->tracks.size();
    track_ = streamed || (song && load_song(track - kFirstSong)) ? track : -1;
    times_ = times;
    block_ = 0;
    left_ = right_ = AdpcmState{};
    if (audio_) audio_->music_clear(stream_);
    if (track_ >= 0) TXRD2R_LOG_INFO("music: %s", song ? ("song " + std::to_string(track - kFirstSong)).c_str() : index_->tracks[static_cast<std::size_t>(track_)].name.c_str());
}

void MusicPlayer::pause(bool paused)
{
    if (audio_) audio_->music_pause(stream_, paused);
}

void MusicPlayer::set_gain(float gain)
{
    if (audio_) audio_->set_music_gain(stream_, gain);
}

void MusicPlayer::tick()
{
    if (!audio_ || track_ < 0) return;
    if (track_ >= kFirstSong) {
        while (audio_->music_buffered_seconds(stream_) < 0.5) {
            frames_.clear();
            song_->render(AudioOutput::kRate / 10, frames_);
            audio_->music_queue(stream_, frames_, AudioOutput::kRate);
        }
        return;
    }
    const MusicTrack& t = index_->tracks[static_cast<std::size_t>(track_)];
    const std::size_t blocks = MusicIndex::block_count(t);
    // A block is 0x2000 bytes per channel: 14,336 samples, about a third of a second.
    for (int guard = 0; guard < 4 && audio_->music_buffered_seconds(stream_) < 0.5; ++guard) {
        if (block_ >= blocks) {
            if (times_ == 1) return;
            if (times_ > 1) --times_;
            // The whole track again, from its start (music.md §3).
            block_ = 0;
            left_ = right_ = AdpcmState{};
        }
        const u64 at = static_cast<u64>(block_) * 2 * kMusicInterleave;
        const std::size_t bytes = static_cast<std::size_t>(std::min<u64>(2 * kMusicInterleave, t.size - at));
        buffer_.resize(bytes);
        std::string error;
        if (!vfs_.load_range(kMusicStreamEntry, t.offset + at, buffer_.data(), bytes, &error)) {
            TXRD2R_LOG_ERROR("music: %s", error.c_str());
            track_ = -1;
            return;
        }
        frames_.clear();
        decode_music_block(buffer_.data(), bytes / 2, left_, right_, frames_);
        audio_->music_queue(stream_, frames_, t.rate);
        ++block_;
    }
}

} // namespace txrd2r
