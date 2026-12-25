#include "audio/system_sounds.hpp"

#include "base/log.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>

namespace txrd2r {

bool SystemSounds::load(const Vfs& vfs)
{
    std::string error;
    const auto hd = vfs.load(kSystemBankHeader, &error);
    const auto bd = hd ? vfs.load(kSystemBankBody, &error) : std::nullopt;
    if (bd) bank_ = SoundBank::decode(*hd, bd->size(), &error);
    if (!bank_) {
        TXRD2R_LOG_ERROR("system sound bank: %s", error.c_str());
        return false;
    }
    for (const BankVag& v : bank_->vags) {
        auto pcm = std::make_shared<std::vector<i16>>();
        if (v.offset < bd->size()) *pcm = decode_vag(bd->data() + v.offset, std::min<std::size_t>(v.size, bd->size() - v.offset));
        pcm_.push_back(std::move(pcm));
    }
    return true;
}

void SystemSounds::play(AudioOutput& out, int program, int note, int volume, int port) const
{
    if (!bank_ || program < 0 || static_cast<std::size_t>(program) >= bank_->programs.size()) return;
    const BankProgram& p = bank_->programs[static_cast<std::size_t>(program)];
    if (!p.present) return;
    for (const BankSplit& sp : p.splits) {
        if (note < sp.note_low || note > sp.note_high) continue;
        if (sp.sample_set < 0 || static_cast<std::size_t>(sp.sample_set) >= bank_->sample_sets.size()) continue;
        for (const i32 si : bank_->sample_sets[static_cast<std::size_t>(sp.sample_set)]) {
            if (si < 0 || static_cast<std::size_t>(si) >= bank_->samples.size()) continue;
            const BankSample& s = bank_->samples[static_cast<std::size_t>(si)];
            if (s.vag < 0 || static_cast<std::size_t>(s.vag) >= pcm_.size()) continue;
            const VoiceLevels level = voice_levels(p, sp, s, {volume, 127, 127, port});
            out.play(pcm_[static_cast<std::size_t>(s.vag)], bank_->vags[static_cast<std::size_t>(s.vag)].sample_rate, voice_pitch(sp, s, note),
                     static_cast<float>(level.left) / kFullLevel, static_cast<float>(level.right) / kFullLevel);
        }
    }
}

} // namespace txrd2r
