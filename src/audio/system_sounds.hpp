// The system sound bank (slot 0: header 2,872, body 2,943) and playing its programs (sound_bank.md §4).
#pragma once

#include "audio/audio_out.hpp"
#include "formats/sound_bank.hpp"

#include <memory>
#include <optional>
#include <vector>

namespace txrd2r {

class Vfs;

inline constexpr std::size_t kSystemBankHeader = 2872, kSystemBankBody = 2943;

class SystemSounds {
public:
    // Loads and decodes the bank. Returns false (and logs) on failure.
    bool load(const Vfs& vfs);
    // sound_bank.md §4: program `program` at `note`, request volume 0..127, the sound channels' level.
    void play(AudioOutput& out, int program, int note, int volume, int port = kSoundPort) const;

private:
    std::optional<SoundBank> bank_;
    std::vector<std::shared_ptr<const std::vector<i16>>> pcm_; // by VAG index
};

} // namespace txrd2r
