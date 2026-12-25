// Boot picture sequencer tests (specs/boot.md §3). Built only with the app (links the game library).

#include "test.hpp"

#include "game/boot.hpp"

#include <cmath>

using namespace txrd2r;

namespace {
// 31 fade-in frames, (frames - 29) hold frames, 31 fade-out frames, 1 frame to move to the next picture.
int expected_frames(const BootPicture& p) { return 31 + (p.frames - 29) + 31 + 1; }
} // namespace

TXRD2R_TEST(boot_sequence_frame_counts)
{
    BootPictureSequence seq;
    int total = 0, expected = 0;
    for (const auto& p : kBootPictures) expected += expected_frames(p);
    while (!seq.finished() && total < 10000) {
        seq.tick(false);
        ++total;
    }
    CHECK(seq.finished());
    CHECK(total == expected);
}

TXRD2R_TEST(boot_sequence_fade_values)
{
    BootPictureSequence seq;
    seq.tick(false);
    CHECK(seq.overlay() == 1.0f); // first frame fully black
    for (int i = 0; i < 15; ++i) seq.tick(false);
    CHECK(std::fabs(seq.overlay() - 0.5f) < 1e-6f); // 15/30 of the way in
    for (int i = 0; i < 15; ++i) seq.tick(false);
    CHECK(seq.overlay() == 0.0f);
    CHECK(seq.state() == BootPictureSequence::State::Show);
}

TXRD2R_TEST(boot_sequence_skip_reverses_fade)
{
    BootPictureSequence seq;
    for (int i = 0; i < 11; ++i) seq.tick(false); // fade-in at 10/30
    const float before = seq.overlay();
    seq.tick(true); // reversed: fade-out continues from the same brightness
    CHECK(seq.state() == BootPictureSequence::State::FadeOut);
    CHECK(std::fabs(seq.overlay() - (before - 1.0f / 30.0f)) < 1e-5f ||
          std::fabs(seq.overlay() - 20.0f / 30.0f) < 1e-5f);
    std::size_t index = seq.index();
    for (int i = 0; i < 40 && seq.index() == index; ++i) seq.tick(false);
    CHECK(seq.index() == index + 1); // moved on to the next picture
}
