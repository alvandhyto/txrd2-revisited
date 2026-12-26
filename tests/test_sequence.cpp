// The front end's songs and their player (docs/formats/sequence.md).
#include "audio/sequencer.hpp"
#include "disc/build_archive.hpp"
#include "disc/iso9660.hpp"
#include "formats/music.hpp"
#include "test.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <numbers>

using namespace txrd2r;

namespace {

// A song file around `notes`, a quarter note in 480 ticks.
std::vector<u8> song_file(std::initializer_list<int> notes)
{
    std::vector<u8> d(0x4A, 0);
    const auto text = [&](std::size_t at, const char* s) { std::copy(s, s + 8, d.begin() + static_cast<std::ptrdiff_t>(at)); };
    text(0, "IECSsreV");
    text(16, "IECSuqeS");
    d[0x24] = 0x30;
    text(0x30, "IECSidiM");
    d[0x40] = 0x14; // the first song
    d[0x44] = 6;    // its notes
    d[0x48] = 0xE0;
    d[0x49] = 0x01;
    for (const int b : notes) d.push_back(static_cast<u8>(b));
    return d;
}

// A bank of one program: a sound of 100 Hz that goes on, on the right.
LoadedBank tone_bank(u16 fade)
{
    LoadedBank b;
    b.bank.vags.push_back({0, 0, 48000, true});
    BankSample sample;
    sample.vag = 0;
    sample.fade = fade;
    b.bank.samples.push_back(sample);
    b.bank.sample_sets.push_back({0});
    BankProgram program;
    program.present = true;
    BankSplit split;
    split.sample_set = 0;
    split.pan = 0x7F;
    program.splits.push_back(split);
    b.bank.programs.push_back(program);
    LoopedSound sound;
    for (int i = 0; i < 480; ++i) sound.pcm.push_back(static_cast<i16>(std::lround(20000 * std::sin(2 * std::numbers::pi * i / 480))));
    sound.loop = 0;
    b.sounds.push_back(std::make_shared<LoopedSound>(sound));
    return b;
}

int loudest(const std::vector<i16>& pcm, int from, int to, int side)
{
    int most = 0;
    for (int f = from; f < to; ++f) most = std::max(most, std::abs(static_cast<int>(pcm[static_cast<std::size_t>(2 * f + side)])));
    return most;
}

} // namespace

TXRD2R_TEST(sequence_reads_events)
{
    std::string error;
    // The tempo; a program; two notes of which the first says that the second comes at once and the second goes without a status; a bend; the
    // end of the first; the end of the song after 0x81 0x00 = 128 ticks.
    const auto s = Sequence::decode(song_file({0x00, 0xFF, 0x51, 3, 0x07, 0xA1, 0x20, 0x00, 0xC1, 0x05, 0x0A, 0x91, 60, 0xE4, 64, 80, 0x02, 0xE1, 0x01, 0x40, 0x03, 0x81, 60,
                                               0x81, 0x00, 0xFF, 0x2F, 0x00}),
                                    &error);
    REQUIRE(s);
    CHECK(s->ticks_per_quarter == 480u);
    CHECK(s->events.size() == std::size_t{6});
    using Kind = SequenceEvent::Kind;
    CHECK(s->events[0].kind == Kind::Tempo);
    CHECK(s->events[0].value == 500000);
    CHECK(s->events[1].kind == Kind::Program);
    CHECK(static_cast<int>(s->events[1].number) == 5);
    CHECK(static_cast<int>(s->events[2].channel) == 1);
    CHECK(s->events[2].tick == 10u);
    CHECK(s->events[2].value == 100);
    CHECK(s->events[3].kind == Kind::NoteOn);
    CHECK(s->events[3].tick == 10u);
    CHECK(static_cast<int>(s->events[3].number) == 64);
    CHECK(s->events[4].kind == Kind::Bend);
    CHECK(s->events[4].value == 0x2001);
    CHECK(s->events[5].kind == Kind::NoteOff);
    CHECK(s->length == 143u);
}

TXRD2R_TEST(sequence_reads_a_loop)
{
    std::string error;
    const auto s = Sequence::decode(song_file({0x05, 0xB0, 99, 0, 0x01, 6, 0, 0x20, 0x90, 60, 100, 0x10, 0xB0, 99, 1, 0x01, 6, 0, 0x01, 38, 0, 0x20, 0xFF, 0x2F, 0x00}), &error);
    REQUIRE(s);
    CHECK(s->events.size() == std::size_t{3});
    CHECK(s->events[0].kind == SequenceEvent::Kind::LoopStart);
    CHECK(s->events[0].tick == 6u);
    CHECK(s->events[2].kind == SequenceEvent::Kind::LoopEnd);
    CHECK(s->events[2].tick == 56u);
}

TXRD2R_TEST(sequence_refuses_what_is_cut_short)
{
    std::string error;
    CHECK(!Sequence::decode(song_file({0x00, 0x90, 60}), &error).has_value());
    CHECK(!Sequence::decode(std::vector<u8>(16, 0), &error).has_value());
}

TXRD2R_TEST(sequencer_plays_and_loops)
{
    // 480 ticks a half second: 0.01 frames a tick. A note at tick 96 for as long, all in a loop of 480.
    std::string error;
    const auto song = Sequence::decode(song_file({0x00, 0xB0, 99, 0, 0x00, 6, 0, 0x60, 0x90, 60, 127, 0x60, 0x80, 60, 0x82, 0x20, 0xB0, 99, 1, 0x00, 6, 0, 0x00, 38, 0, 0x20, 0xFF, 0x2F,
                                                  0x00}),
                                       &error);
    REQUIRE(song);
    Sequencer player(*song, tone_bank(0x0000), nullptr);
    std::vector<i16> out;
    player.render(48000, out);
    CHECK(out.size() == std::size_t{96000});
    CHECK(loudest(out, 0, 4700, 1) == 0);
    CHECK(loudest(out, 4900, 9500, 1) > 5000);
    CHECK(loudest(out, 4900, 9500, 0) == 0); // it is on the right
    CHECK(loudest(out, 9700, 24000 + 4700, 1) == 0);
    CHECK(loudest(out, 24000 + 4900, 24000 + 9500, 1) > 5000); // the second time round
}

TXRD2R_TEST(sequencer_held_notes_fall)
{
    BankSample s;
    s.fade = 0x5FDE; // straight, hardly at all
    CHECK(!sustain_time(s).has_value());
    s.fade = 0xD04B; // 7 of 32,768 every 32 samples
    CHECK(sustain_time(s).has_value());
    CHECK(std::abs(sustain_time(s).value_or(0) - 3.12f) < 0.01f);

    std::string error;
    const auto song = Sequence::decode(song_file({0x00, 0x90, 60, 127, 0xFF, 0x7F, 0xFF, 0x2F, 0x00}), &error);
    REQUIRE(song);
    Sequencer player(*song, tone_bank(0xD04B), nullptr);
    std::vector<i16> out;
    player.render(4 * 48000, out);
    const float first = static_cast<float>(loudest(out, 0, 960, 1)), later = static_cast<float>(loudest(out, 149760, 150720, 1)); // 3.12 s on
    CHECK(std::abs(later / first - 0.368f) < 0.01f);
}

TXRD2R_DISC_TEST(sequence_songs_on_disc)
{
    std::string why;
    auto iso = IsoImage::open(test::disc_path(), &why);
    REQUIRE(iso);
    const auto archive = BuildArchive::open(*iso, &why);
    REQUIRE(archive);
    const Vfs vfs(*archive);
    constexpr int kEvents[] = {890, 3024, 921, 377}; // the marks of the loops are fewer than the controls that make them
    for (std::size_t i = 0; i < kSongs; ++i) {
        std::string error;
        const auto data = vfs.load(kSongEntries + 2 * kSongs + i, &error);
        const auto song = data ? Sequence::decode(*data, &error) : std::nullopt;
        CHECK(song.has_value());
        if (!song) continue;
        CHECK(static_cast<int>(song->events.size()) == kEvents[i]);
        auto bank = LoadedBank::load(vfs, kSongEntries + i, kSongEntries + kSongs + i, &error);
        CHECK(bank.has_value());
        if (!bank) continue;
        for (const SequenceEvent& e : song->events)
            if (e.kind == SequenceEvent::Kind::Program) CHECK(e.number < bank->bank.programs.size());
        Sequencer player(*song, std::move(*bank), nullptr);
        std::vector<i16> out;
        player.render(5 * 48000, out);
        CHECK(loudest(out, 0, 5 * 48000, 0) > 1000);
    }
}
