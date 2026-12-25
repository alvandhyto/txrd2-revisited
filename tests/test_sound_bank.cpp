// Sound bank tests (docs/formats/sound_bank.md). Unit tests use synthetic data; the disc test reads TXRD2R_DISC.

#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/iso9660.hpp"
#include "formats/sound_bank.hpp"

#include <cmath>
#include <cstring>


using namespace txrd2r;

TXRD2R_TEST(vag_decode_filters_and_end)
{
    // Two frames: filter 0 shift 12 nibbles 1 (= 1), then filter 1 with the end flag.
    std::vector<u8> d(32, 0);
    d[0] = 0x0C;
    for (int i = 2; i < 16; ++i) d[i] = 0x11;
    d[16] = 0x1C;
    d[17] = 0x01; // end
    const auto pcm = decode_vag(d.data(), d.size());
    CHECK(pcm.size() == 56);
    CHECK(pcm[0] == 1 && pcm[27] == 1);
    // Filter 1: s + s1 · 60/64, rounded: 1 · 60/64 → 1.
    CHECK(pcm[28] == 1);
    std::vector<u8> more = d;
    more.resize(48, 0);
    CHECK(decode_vag(more.data(), more.size()).size() == 56); // stops at the end flag
}

TXRD2R_TEST(looped_vag_settles)
{
    // Three frames: the loop is the last two, whose filter 1 carries on from what came before.
    std::vector<u8> d(48, 0);
    d[0] = 0x04;
    for (int i = 2; i < 16; ++i) d[i] = 0x77;
    d[16] = d[32] = 0x1C;
    d[17] = 4;      // the loop starts here
    d[33] = 3;      // and ends here
    const LoopedSound s = decode_looped_vag(d.data(), d.size());
    CHECK(s.pcm.size() == 5 * 28 && s.loop == 3 * 28);
    CHECK(s.pcm[28] != 0 && s.pcm[28] != s.pcm[84]);
    d[33] = 1; // an end alone
    CHECK(decode_looped_vag(d.data(), d.size()).loop == -1);
}

TXRD2R_TEST(voice_levels_and_pitch)
{
    BankProgram p;
    BankSplit sp;
    BankSample s;
    p.volume = sp.volume = s.volume = 128;
    VoiceLevels l = voice_levels(p, sp, s, {127, 127, 127, 0x100});
    CHECK(l.left == 16256 && l.right == 16256);
    l = voice_levels(p, sp, s, {127, 127, 127, 0x180});
    CHECK(l.left == kFullLevel);                        // no louder than that
    l = voice_levels(p, sp, s, {127, 69, 90, 0x180});   // an engine's
    CHECK(l.left == 9241 && l.right == 9241);
    l = voice_levels(p, sp, s, {127, 69, 90, 0x180, 0});  // a car far to the left
    CHECK(l.left == 9241 && l.right == 0);
    s.pan = 0x7F;
    l = voice_levels(p, sp, s, {127, 69, 90, 0x180});
    CHECK(l.left == 0 && l.right == 9241);
    sp.bend_down = 128;
    sp.bend_up = 2 * 128;
    CHECK(voice_pitch(sp, s, 60) == 1 && voice_pitch(sp, s, 72) == 2);
    CHECK(std::fabs(voice_pitch(sp, s, 60, 0) - std::exp2(-1 / 12.0)) < 1e-9);
    CHECK(std::fabs(voice_pitch(sp, s, 60, 8192 + 4096) - std::exp2(1 / 12.0)) < 1e-9);
    s.fade = 0x5FCB;
    CHECK(std::fabs(release_time(s).value() - 4096 / 48000.0f) < 1e-6f);
}

TXRD2R_TEST(sound_bank_rejects_garbage)
{
    std::vector<u8> d(64, 0);
    std::string error;
    CHECK(!SoundBank::decode(d, 0, &error));
}

TXRD2R_DISC_TEST(sound_banks_decode)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    // sound_bank.md §1: 71 headers, each with its body.
    for (std::size_t k = 0; k < 71; ++k) {
        const auto hd = archive->read(2872 + k, &error);
        const auto bd = archive->read(2943 + k, &error);
        REQUIRE(hd && bd);
        const auto bank = SoundBank::decode(*hd, bd->size(), &error);
        REQUIRE(bank);
        for (const BankVag& v : bank->vags) CHECK(v.offset <= bd->size());
    }
    // The system bank has the menu sounds (frontend.md §4.6).
    const auto hd = archive->read(2872, &error);
    const auto bd = archive->read(2943, &error);
    REQUIRE(hd && bd);
    const auto bank = SoundBank::decode(*hd, bd->size(), &error);
    REQUIRE(bank);
    for (const int id : {4, 5, 6, 7, 8, 15, 18, 21}) {
        CHECK(bank->programs[static_cast<std::size_t>(id)].present);
        const BankSplit& sp = bank->programs[static_cast<std::size_t>(id)].splits.at(0);
        const i32 s = bank->sample_sets.at(static_cast<std::size_t>(sp.sample_set)).at(0);
        const BankVag& v = bank->vags.at(static_cast<std::size_t>(bank->samples.at(static_cast<std::size_t>(s)).vag));
        CHECK(!decode_vag(bd->data() + v.offset, v.size).empty());
    }
}

#include "formats/music.hpp"

TXRD2R_TEST(music_index_offsets_and_blocks)
{
    std::vector<u8> d(16 + 2 * 80, 0);
    d[8] = 2;
    auto rec = [&](int i, u32 rate, u32 size, u32 alloc, const char* name) {
        u8* p = &d[16 + 80 * i];
        const u32 w[4] = {1, rate, size, alloc};
        for (int k = 0; k < 4; ++k)
            for (int b = 0; b < 4; ++b) p[4 * k + b] = static_cast<u8>(w[k] >> (8 * b));
        std::memcpy(p + 16, name, std::strlen(name));
    };
    rec(0, 48000, 0x5000, 0x8000, "A");
    rec(1, 44100, 0x2700, 0x8000, "B");
    std::string error;
    const auto idx = MusicIndex::decode(d, &error);
    REQUIRE(idx.has_value());
    CHECK(idx->tracks[1].offset == 0x8000 && idx->tracks[1].name == "B");
    CHECK(MusicIndex::block_count(idx->tracks[0]) == 2); // 0x4000 + a 0x1000 remainder
}

TXRD2R_DISC_TEST(music_index_matches_stream)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    const auto data = archive->read(kMusicIndexEntry, &error);
    REQUIRE(data.has_value());
    const auto idx = MusicIndex::decode(*data, &error);
    REQUIRE(idx.has_value());
    CHECK(idx->tracks.size() == 71);
    const MusicTrack& last = idx->tracks.back();
    // music.md §1: the allocations add up to the stream exactly.
    CHECK(last.offset + last.allocated == archive->entry(kMusicStreamEntry).size());
    CHECK(idx->tracks[1].name == "HOME_DAY");
    // The first block of HOME_DAY decodes to 14,336 stereo frames.
    std::vector<u8> block(2 * kMusicInterleave);
    REQUIRE(archive->read_range(kMusicStreamEntry, idx->tracks[1].offset, block.data(), block.size(), &error));
    AdpcmState l, r;
    std::vector<i16> frames;
    decode_music_block(block.data(), kMusicInterleave, l, r, frames);
    CHECK(frames.size() == 2 * 14336);
}
