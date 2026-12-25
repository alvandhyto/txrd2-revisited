// The medals, shields and trophies in 3D (formats/prize_model.md).
#include "test.hpp"
#include "disc/build_archive.hpp"
#include "disc/iso9660.hpp"
#include "formats/pack.hpp"
#include "formats/prize.hpp"
#include "vfs/vfs.hpp"

#include <cmath>
#include <cstring>
#include <vector>

using namespace txrd2r;

namespace {

constexpr float kPi = 3.14159265f;

float dot(const std::array<float, 3>& a, const std::array<float, 3>& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

// A way of `frames` places where curve c has the value 100 c + frame, but for the turns.
std::vector<u8> made_up_way(u32 frames, const std::array<float, 3>& turn)
{
    constexpr u32 kCurves = 10, kHead = 48;
    std::vector<u8> out(kHead + kCurves * frames * 16);
    const auto word = [&](std::size_t at, u32 v) { std::memcpy(out.data() + at, &v, 4); };
    word(0, frames);
    for (u32 c = 0; c < kCurves; ++c) {
        word(4 + 4 * c, kHead + c * frames * 16);
        for (u32 f = 0; f < frames; ++f) {
            const float value = c >= 1 && c <= 3 ? turn[c - 1] : static_cast<float>(100 * c + f);
            std::memcpy(out.data() + kHead + (c * frames + f) * 16 + 4, &value, 4);
        }
    }
    return out;
}

} // namespace

TXRD2R_TEST(camera_way_reads_its_curves)
{
    std::string error;
    const auto way = CameraWay::decode(made_up_way(3, {0, 0, 90}), &error);
    REQUIRE(way.has_value());
    REQUIRE(way->places.size() == 3);
    const CameraWay::Place& last = way->places[2];
    CHECK(std::abs(last.across - 2 * kPi / 180) < 1e-6f);
    CHECK(last.eye[0] == 402 && last.eye[2] == 602);
    CHECK(last.target[0] == 702 && last.target[2] == 902);
    CHECK(std::abs(last.up[0] + 1) < 1e-6f && std::abs(last.up[1]) < 1e-6f);

    // about x first, then y
    const auto tilted = CameraWay::decode(made_up_way(1, {90, 90, 0}), &error);
    REQUIRE(tilted.has_value());
    CHECK(std::abs(tilted->places[0].up[0] - 1) < 1e-6f);
}

TXRD2R_TEST(camera_way_refuses_what_is_cut_off)
{
    std::string error;
    std::vector<u8> data = made_up_way(3, {});
    data.pop_back();
    CHECK(!CameraWay::decode(data, &error).has_value());
    CHECK(!CameraWay::decode(ByteSpan(data.data(), 12), &error).has_value());
    CHECK(!CameraWay::decode(made_up_way(0, {}), &error).has_value());
    CHECK(!error.empty());
}

TXRD2R_DISC_TEST(prizes_on_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso != nullptr);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive != nullptr);
    Vfs vfs(*archive);

    CHECK(!Prize::load(vfs, -1, &error).has_value());
    CHECK(!Prize::load(vfs, kPrizes, &error).has_value());
    for (int n = 0; n < kPrizes; ++n) {
        const auto prize = Prize::load(vfs, n, &error);
        REQUIRE(prize.has_value());
        const auto data = vfs.load(kFirstPrizeEntry + static_cast<u32>(n), &error);
        REQUIRE(data.has_value());
        const auto items = parse_pack(*data);
        REQUIRE(items.has_value());
        CHECK((*items)[0].size - prize->model.bytes_walked <= 0x50); // read to its end

        int along = 0, against = 0; // of the triangles' own sides and the normals of their corners
        for (const ModelPart& part : prize->model.parts)
            for (const ModelMesh& m : part.meshes) {
                CHECK(m.has_normals);
                CHECK((m.uv_pairs == 1) == ((m.flags & 0x40) != 0 && (m.flags & 0x100) == 0));
                CHECK((m.flags & 0x400) == 0 || (m.reflection >= 0.05f && m.reflection <= 0.7f));
                CHECK((m.test & 1) == 0 || (m.test >> 4 & 255) == 0x40);
                for (const auto& strip : m.batches)
                    for (std::size_t k = 2; k < strip.size(); ++k) {
                        if (strip[k].strip_start) continue;
                        const ModelVertex &a = strip[k - 2 + (k & 1)], &b = strip[k - 1 - (k & 1)], &c = strip[k];
                        std::array<float, 3> u{}, v{}, normal{};
                        for (std::size_t j = 0; j < 3; ++j) {
                            u[j] = b.pos[j] - a.pos[j];
                            v[j] = c.pos[j] - a.pos[j];
                            normal[j] = static_cast<float>(a.normal[j] + b.normal[j] + c.normal[j]);
                        }
                        const std::array<float, 3> side{u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
                        ++(dot(side, normal) >= 0 ? along : against);
                    }
            }
        constexpr int kTurnedInside = 24; // the normals of its ball and its feet point inwards on the disc
        CHECK(n == kTurnedInside || along > 100 * against);

        REQUIRE(prize->way.places.size() == 120);
        for (const CameraWay::Place& p : prize->way.places) { // its up stands upright on the way it looks
            std::array<float, 3> look{};
            for (std::size_t j = 0; j < 3; ++j) look[j] = p.target[j] - p.eye[j];
            CHECK(std::abs(dot(look, p.up)) < 0.02f * std::sqrt(dot(look, look)));
            CHECK(p.across > 0.7f && p.across < 1.1f);
        }
    }
}
