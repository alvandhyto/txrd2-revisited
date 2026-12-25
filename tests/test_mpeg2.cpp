// MPEG-2 decoder and PSS demuxer tests. Synthetic data only, except the disc test at the end.

#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/iso9660.hpp"
#include "formats/mpeg2.hpp"
#include "formats/pss.hpp"

#include <cstdio>
#include <string>
#include <vector>

using namespace txrd2r;

namespace {
std::string bits_of(const char* code)
{
    std::string s;
    for (const char* c = code; *c; ++c)
        if (*c != ' ') s += *c;
    return s;
}
} // namespace

// The tables were typed in from the standard: make sure no code is a prefix of another (a typo almost always
// breaks this) and every code is made of 0s and 1s.
TXRD2R_TEST(mpeg2_vlc_tables_are_prefix_free)
{
    for (const auto& t : mpeg2_detail::all_tables()) {
        std::vector<std::string> codes;
        for (std::size_t i = 0; i < t.count; ++i) codes.push_back(bits_of(t.entries[i].code));
        bool ok = true;
        for (std::size_t a = 0; a < codes.size(); ++a) {
            if (codes[a].find_first_not_of("01") != std::string::npos) ok = false;
            for (std::size_t b = 0; b < codes.size(); ++b)
                if (a != b && codes[b].compare(0, codes[a].size(), codes[a]) == 0) {
                    std::fprintf(stderr, "    %s: %s is a prefix of %s\n", t.name, codes[a].c_str(), codes[b].c_str());
                    ok = false;
                }
        }
        CHECK(ok);
    }
}

TXRD2R_TEST(mpeg2_idct_dc_only)
{
    int block[64] = {};
    block[0] = 8 * 64; // DC of 64 -> every pixel 64 (scaling: DC/8)
    mpeg2_detail::idct8x8(block);
    bool flat = true;
    for (int v : block) flat = flat && v == 64;
    CHECK(flat);
}

TXRD2R_TEST(pss_demux_minimal)
{
    // One MPEG-2 pack header, one video PES with 3 payload bytes, one private-stream PES, end code.
    std::vector<u8> f = {0, 0, 1, 0xBA, 0x44, 0, 4, 0, 4, 1, 1, 0x89, 0xC3, 0xF8};
    const std::vector<u8> video = {0, 0, 1, 0xE0, 0, 6, 0x81, 0x00, 0, 0xAA, 0xBB, 0xCC};
    const std::vector<u8> audio = {0, 0, 1, 0xBD, 0, 8, 0x81, 0x00, 0, 0xFF, 0xA0, 0, 0, 0x11};
    f.insert(f.end(), video.begin(), video.end());
    f.insert(f.end(), audio.begin(), audio.end());
    f.insert(f.end(), {0, 0, 1, 0xB9});
    std::string err;
    const auto s = demux_pss(f, &err);
    REQUIRE(s.has_value());
    CHECK((s->video == std::vector<u8>{0xAA, 0xBB, 0xCC}));
    CHECK((s->audio == std::vector<u8>{0x11}));
    CHECK(s->packs == 1);
}

// pss.md §2: the title movie decodes cleanly, frame after frame, at its declared size.
TXRD2R_DISC_TEST(title_movie_decodes)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto entry = iso->find("MOV/MV0/01_TITLE.PSS");
    REQUIRE(entry.has_value());
    const auto file = iso->read_all(*entry);
    REQUIRE(file.has_value());
    auto streams = demux_pss(*file, &error);
    REQUIRE(streams.has_value());
    Mpeg2Decoder dec(std::move(streams->video));
    int frames = 0;
    while (frames < 300) {
        const auto f = dec.next_frame();
        if (!f) break;
        CHECK(f->width == 640 && f->height == 448);
        ++frames;
    }
    std::fprintf(stderr, "    %d frames decoded at %.3f fps%s%s\n", frames, dec.frame_rate(),
                 dec.error().empty() ? "" : ", error: ", dec.error().c_str());
    CHECK(dec.error().empty());
    CHECK(frames == 300);
}

// pss.md §3: the movies' audio is 48 kHz stereo 16-bit PCM, and lasts about as long as the video.
TXRD2R_DISC_TEST(movie_audio_parses)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    for (const char* path : {"MOV/MV0/00_OP.PSS", "MOV/MV0/01_TITLE.PSS"}) {
        const auto entry = iso->find(path);
        REQUIRE(entry.has_value());
        const auto file = iso->read_all(*entry);
        REQUIRE(file.has_value());
        auto streams = demux_pss(*file, &error);
        REQUIRE(streams.has_value());
        const auto a = parse_pss_audio(streams->audio, &error);
        if (!a) std::fprintf(stderr, "    %s: %s\n", path, error.c_str());
        REQUIRE(a.has_value());
        CHECK(a->rate == 48000 && a->channels == 2 && a->interleave == 0x200);
        const double seconds = static_cast<double>(a->pcm.size()) / 2 / a->rate;
        std::fprintf(stderr, "    %s: %.2f s of audio\n", path, seconds);
        CHECK(seconds > 5);
    }
}
