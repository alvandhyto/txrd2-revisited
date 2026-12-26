#include "audio/sequencer.hpp"

#include <algorithm>
#include <cmath>

namespace txrd2r {

namespace {

constexpr int kSongPort = 0x100;             // the level of the songs' channel with BGM VOLUME right up
constexpr float kMusicFull = 0x3998;         // what that setting is for the music's voices, which the queue's gain stands for
constexpr float kEcho = 4095.0f / 0x7FFF;    // of the effect while a song plays
constexpr int kMostAtOnce = 1024;            // frames
constexpr double kStartTempo = 500000;       // us of a quarter note until the song says

} // namespace

Sequencer::Sequencer(Sequence song, LoadedBank bank, const Echo::Room* room) : song_(std::move(song)), bank_(std::move(bank))
{
    if (room) echo_.set_room(*room);
    restart();
}

void Sequencer::restart()
{
    channels_.fill({});
    voices_.clear();
    next_ = 0;
    tick_ = 0;
    ticks_a_frame_ = song_.ticks_per_quarter * 1e6 / (kStartTempo * AudioOutput::kRate);
    loops_.fill(0);
}

void Sequencer::tune(Voice& v) const
{
    const Channel& c = channels_[v.channel];
    const VoiceLevels level = voice_levels(*v.program, *v.split, *v.sample, {v.velocity, 127, c.volume, kSongPort, c.pan});
    v.left = static_cast<float>(level.left) / kMusicFull;
    v.right = static_cast<float>(level.right) / kMusicFull;
    v.step = std::min(4.0, v.rate * voice_pitch(*v.split, *v.sample, v.note, c.bend) / AudioOutput::kRate);
}

void Sequencer::start(u8 channel, u8 note, int velocity)
{
    const SoundBank& b = bank_.bank;
    const std::size_t number = channels_[channel].program;
    if (number >= b.programs.size()) return;
    const BankProgram& program = b.programs[number];
    for (const BankSplit& split : program.splits) {
        const auto set = static_cast<std::size_t>(split.sample_set);
        if (note < split.note_low || note > split.note_high || set >= b.sample_sets.size() || b.sample_sets[set].empty()) continue;
        const auto sample = static_cast<std::size_t>(b.sample_sets[set][0]);
        if (sample >= b.samples.size() || static_cast<std::size_t>(b.samples[sample].vag) >= bank_.sounds.size()) continue;
        const auto vag = static_cast<std::size_t>(b.samples[sample].vag);
        Voice v;
        v.sound = bank_.sounds[vag].get();
        v.sample = &b.samples[sample];
        v.split = &split;
        v.program = &program;
        v.rate = b.vags[vag].sample_rate;
        v.channel = channel;
        v.note = note;
        v.velocity = velocity;
        if (const auto time = sustain_time(*v.sample)) v.keep = std::exp(-1.0f / (*time * AudioOutput::kRate));
        tune(v);
        voices_.push_back(v);
    }
}

void Sequencer::play(const SequenceEvent& e)
{
    using Kind = SequenceEvent::Kind;
    Channel& c = channels_[e.channel % kChannels];
    const auto let_go = [&] {
        for (Voice& v : voices_) {
            if (!v.held || v.channel != e.channel || v.note != e.number) continue;
            v.held = false;
            v.keep = 1;
            v.drop = 1.0f / (std::max(release_time(*v.sample).value_or(0), 0.001f) * AudioOutput::kRate);
        }
    };
    const auto retune = [&] {
        for (Voice& v : voices_)
            if (v.channel == e.channel) tune(v);
    };
    switch (e.kind) {
    case Kind::NoteOn:
        if (e.value > 0) return start(e.channel, e.number, e.value);
        return let_go();
    case Kind::NoteOff: return let_go();
    case Kind::Program: c.program = e.number; return;
    case Kind::Tempo: ticks_a_frame_ = song_.ticks_per_quarter * 1e6 / (static_cast<double>(e.value) * AudioOutput::kRate); return;
    case Kind::Bend: c.bend = e.value; return retune();
    case Kind::Control:
        if (e.number == Sequence::kVolume) c.volume = e.value;
        else if (e.number == Sequence::kPan) c.pan = e.value;
        else return;
        return retune();
    case Kind::LoopStart: loops_[e.number] = next_; return;
    case Kind::LoopEnd:
        if (const std::size_t from = loops_[e.number]; from > 0 && song_.events[from - 1].tick < e.tick) {
            tick_ -= e.tick - song_.events[from - 1].tick;
            next_ = from;
        }
        return;
    }
}

void Sequencer::mix(Voice& v, int frames)
{
    const std::vector<i16>& s = v.sound->pcm;
    const std::size_t n = s.size(), back = v.sound->loop < 0 ? 0 : n - static_cast<std::size_t>(v.sound->loop);
    for (std::size_t f = 0; f < static_cast<std::size_t>(frames) && v.level > 0; ++f) {
        while (back > 0 && v.at >= static_cast<double>(n)) v.at -= static_cast<double>(back);
        if (v.at >= static_cast<double>(n)) {
            v.level = 0;
            break;
        }
        const auto i = static_cast<std::size_t>(v.at);
        const float a = s[i], b = i + 1 < n ? s[i + 1] : back > 0 ? s[i + 1 - back] : 0;
        const float x = (a + (b - a) * static_cast<float>(v.at - static_cast<double>(i))) / 32768.0f * v.level;
        dry_[2 * f] += x * v.left;
        dry_[2 * f + 1] += x * v.right;
        if (v.sample->echoes) {
            wet_[2 * f] += x * v.left;
            wet_[2 * f + 1] += x * v.right;
        }
        v.level = v.level * v.keep - v.drop;
        v.at += v.step;
    }
}

void Sequencer::render(int frames, std::vector<i16>& out)
{
    while (frames > 0) {
        if (next_ >= song_.events.size() && tick_ >= song_.length) { // the whole song again
            const std::vector<Voice> ringing = std::move(voices_);
            restart();
            voices_ = ringing;
        }
        while (next_ < song_.events.size() && song_.events[next_].tick <= tick_) {
            const SequenceEvent& e = song_.events[next_++];
            play(e);
        }
        const double until = next_ < song_.events.size() ? song_.events[next_].tick : song_.length;
        const int part = static_cast<int>(std::clamp(std::ceil((until - tick_) / ticks_a_frame_), 1.0, static_cast<double>(std::min(frames, kMostAtOnce))));
        dry_.assign(static_cast<std::size_t>(2 * part), 0.0f);
        wet_.assign(static_cast<std::size_t>(2 * part), 0.0f);
        for (Voice& v : voices_) mix(v, part);
        std::erase_if(voices_, [](const Voice& v) { return v.level <= 0; });
        if (echo_.has_room()) echo_.process(wet_.data(), dry_.data(), part, kEcho);
        for (const float x : dry_) out.push_back(static_cast<i16>(std::lround(std::clamp(x, -1.0f, 1.0f) * 32767.0f)));
        tick_ += part * ticks_a_frame_;
        frames -= part;
    }
}

} // namespace txrd2r
