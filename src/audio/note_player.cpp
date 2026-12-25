#include "audio/note_player.hpp"

#include "vfs/vfs.hpp"

#include <algorithm>

namespace txrd2r {

std::optional<LoadedBank> LoadedBank::load(const Vfs& vfs, std::size_t header_file, std::size_t body_file, std::string* error)
{
    const auto header = vfs.load(header_file, error), body = vfs.load(body_file, error);
    if (!header || !body) return std::nullopt;
    auto bank = SoundBank::decode(*header, body->size(), error);
    if (!bank) return std::nullopt;
    LoadedBank b{std::move(*bank), {}};
    for (const BankVag& v : b.bank.vags) {
        const std::size_t from = std::min<std::size_t>(v.offset, body->size());
        b.sounds.push_back(std::make_shared<LoopedSound>(decode_looped_vag(body->data() + from, std::min<std::size_t>(v.size, body->size() - from))));
    }
    return b;
}

void NotePlayer::sound(const LoadedBank& b, const SoundNote& note, int port, Notes* before, Notes& now)
{
    const SoundNote n = hearing_.of(note);
    if (n.program >= b.bank.programs.size()) return;
    const BankProgram& program = b.bank.programs[n.program];
    for (std::size_t i = 0; i < program.splits.size(); ++i) {
        const BankSplit& split = program.splits[i];
        const auto set = static_cast<std::size_t>(split.sample_set);
        if (n.note < split.note_low || n.note > split.note_high || set >= b.bank.sample_sets.size() || b.bank.sample_sets[set].empty()) continue;
        const auto number = static_cast<std::size_t>(b.bank.sample_sets[set][0]);
        if (number >= b.bank.samples.size() || static_cast<std::size_t>(b.bank.samples[number].vag) >= b.sounds.size()) continue;
        const BankSample& sample = b.bank.samples[number];
        const auto vag = static_cast<std::size_t>(sample.vag);

        const Key key{&b, n.program, n.note, i};
        const auto was = before ? before->find(key) : Notes::iterator{};
        const bool goes_on = before && was != before->end();
        const int velocity = goes_on ? was->second.velocity : hearing_.loud(127);
        const VoiceLevels level = voice_levels(program, split, sample, {velocity, n.volume, n.channel, port, n.pan});
        const float left = static_cast<float>(level.left) / kFullLevel, right = static_cast<float>(level.right) / kFullLevel;
        const double rate = std::min(4.0 * AudioOutput::kRate, b.bank.vags[vag].sample_rate * voice_pitch(split, sample, n.note, n.bend));
        if (goes_on) {
            out_.change(was->second.id, rate, left, right);
            now[key] = was->second;
            before->erase(was);
            continue;
        }
        now[key] = {out_.play_live(b.sounds[vag], rate, left, right), velocity, release_time(sample).value_or(0)};
    }
}

void NotePlayer::hold(const LoadedBank& bank, const SoundNote& note, int port) { sound(bank, note, port, &held_, now_); }
void NotePlayer::strike(const LoadedBank& bank, const SoundNote& note, int port) { sound(bank, note, port, nullptr, struck_); }

void NotePlayer::end_frame()
{
    release(held_);
    held_.swap(now_);
}

void NotePlayer::stop()
{
    release(held_);
    release(now_);
    release(struck_);
}

void NotePlayer::release(Notes& notes)
{
    for (const auto& [key, playing] : notes) out_.release(playing.id, playing.release);
    notes.clear();
}

} // namespace txrd2r
