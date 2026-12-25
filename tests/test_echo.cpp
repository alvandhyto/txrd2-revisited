// The echo of the sound chip (docs/dev/AUDIO.md) and where the game turns it up (docs/specs/race_sound.md §8).
#include "audio/echo.hpp"
#include "disc/disc_id.hpp"
#include "disc/exe_image.hpp"
#include "disc/iso9660.hpp"
#include "game/course_echo.hpp"
#include "test.hpp"

#include <algorithm>
#include <cmath>

using namespace txrd2r;

namespace {

// How loud each tenth of a second of the echo of one click on the left is, by side.
std::vector<std::array<double, 2>> echo_of_a_click(Echo& echo, int tenths)
{
    constexpr int kFrames = 4800;
    std::vector<std::array<double, 2>> loud;
    std::vector<float> in(2 * kFrames), out(2 * kFrames);
    for (int t = 0; t < tenths; ++t) {
        std::fill(in.begin(), in.end(), 0.0f);
        std::fill(out.begin(), out.end(), 0.0f);
        if (t == 0)
            for (std::size_t i = 0; i < 100; ++i) in[2 * i] = 0.5f;
        echo.process(in.data(), out.data(), kFrames, 0.5f);
        std::array<double, 2> sum{};
        for (std::size_t i = 0; i < out.size(); ++i) sum[i % 2] += static_cast<double>(out[i]) * out[i];
        loud.push_back(sum);
    }
    return loud;
}

} // namespace

TXRD2R_TEST(echo_needs_a_room)
{
    Echo echo;
    std::array<float, 8> in{1, 1, 1, 1, 1, 1, 1, 1}, out{};
    echo.process(in.data(), out.data(), 4, 1);
    CHECK(std::all_of(out.begin(), out.end(), [](float x) { return x == 0; }));
}

// One comb and nothing else gives back what went in, once, as late as its place says.
TXRD2R_TEST(echo_of_one_comb)
{
    Echo::Room room;
    room.words[0] = 5;       // the spreaders hold it back, 5 units each
    room.words[1] = 5;
    room.words[2] = 0x7FFF;  // the walls take in everything
    room.words[3] = 0x7FFF;  // the first comb
    room.words[10] = 200;    // where the left side goes in, in units of 4
    room.words[11] = 300;
    room.words[12] = 100;    // and where the comb hears it
    room.words[13] = 250;
    room.words[16] = room.words[17] = 1; // the walls give nothing back
    room.words[18] = 400;
    room.words[19] = 500;
    room.words[26] = 20; // the places of the spreaders
    room.words[27] = 30;
    room.words[28] = 40;
    room.words[29] = 50;
    room.words[30] = room.words[31] = 0x7FFF;
    Echo echo;
    echo.set_room(room);
    std::vector<float> in(2 * 4800), out(2 * 4800);
    for (std::size_t i = 0; i < 100; ++i) in[2 * i] = 0.5f;
    echo.process(in.data(), out.data(), 1700, 1);
    echo.process(&in[2 * 1700], &out[2 * 1700], 3100, 1); // whole or in pieces is the same
    // 100 units are 400 steps or 800 samples, the spreaders have 40 samples each; the two filters take 19 each.
    const auto middle = [&](std::size_t c) {
        double sum = 0, at = 0;
        for (std::size_t i = 0; i < 4800; ++i) {
            const double x = out[2 * i + c];
            if (std::fabs(x) < 0.001) continue; // the chip rounds down, so silence isn't quite 0
            sum += x;
            at += x * static_cast<double>(i);
        }
        return std::array{sum, sum == 0 ? 0 : at / sum};
    };
    const auto left = middle(0);
    CHECK(std::fabs(left[0] - 50) < 1);
    CHECK(std::fabs(left[1] - (49.5 + 800 + 80 + 38)) < 2);
    CHECK(std::fabs(middle(1)[0]) < 0.1);
}

TXRD2R_TEST(car_echo_comes_and_goes)
{
    CarEcho e;
    CHECK(!e.frame(false));
    CHECK(e.frame(true) == 511);
    int frames = 1;
    while (const auto level = e.frame(true)) {
        ++frames;
        CHECK(*level <= CarEcho::kMostLevel);
    }
    CHECK(frames == 33); // about half a second
    CHECK(e.frame(false) == CarEcho::kMostLevel - 511);
    CHECK(e.stop() == 0);
    CHECK(!e.stop());
    CHECK(!e.frame(false));
}

TXRD2R_DISC_TEST(echo_on_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto disc = identify_disc(*iso, &error);
    REQUIRE(disc);
    const auto exe = ExeImage::load(*iso, *disc, &error);
    REQUIRE(exe);
    for (int row = 0; row < 21; ++row) {
        const auto s = echo_stretches(*exe, row);
        CHECK(s.size() == (row == 3 || row == 15 ? 1u : 0u));
        for (const EchoStretch& e : s) CHECK(e.from.area == e.to.area && e.from.segment < e.to.segment);
    }

    const auto file = iso->find("IRX/LIBSD.IRX");
    REQUIRE(file);
    auto bytes = iso->read_all(*file);
    REQUIRE(bytes);
    const auto library = ExeImage::from_bytes(std::move(*bytes), &error);
    REQUIRE(library);
    CHECK(!Echo::Room::load(*library, 0, &error));
    const auto room = Echo::Room::load(*library, CarEcho::kRoom, &error);
    REQUIRE(room);
    Echo echo;
    echo.set_room(*room);
    const auto loud = echo_of_a_click(echo, 40);
    std::fprintf(stderr, "    left, right by tenths:");
    for (int t = 0; t < 12; ++t) std::fprintf(stderr, " %.4f,%.4f", loud[static_cast<std::size_t>(t)][0], loud[static_cast<std::size_t>(t)][1]);
    std::fprintf(stderr, "\n");
    CHECK(loud[1][0] > 0);
    CHECK(loud[1][1] > 0);                     // it crosses over
    CHECK(loud[20][0] < loud[1][0] / 1000);    // and dies away
    CHECK(loud[39][0] + loud[39][1] < 1e-4);
}
