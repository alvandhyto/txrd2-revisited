// The engine's sound (docs/specs/race_sound.md §2, §3). Unit tests use made-up engines; the disc tests read TXRD2R_DISC.
#include "disc/disc_id.hpp"
#include "disc/exe_image.hpp"
#include "disc/iso9660.hpp"
#include "formats/car_db.hpp"
#include "game/engine_sound.hpp"
#include "test.hpp"

#include <algorithm>

using namespace txrd2r;

namespace {

EngineSound two_notes()
{
    EngineSound s;
    s.pulling = {100, {{60, {{0, 0}, {4000, 1}}, {{0, 8192}, {8000, 12192}}}}};
    s.turning = {90, {{61, {{2000, 0}, {4000, 0.5f}, {6000, 0}}, {{0, 4192}}}}};
    return s;
}

} // namespace

TXRD2R_TEST(engine_notes_follow_turns_and_pedal)
{
    EngineVoice v(two_notes());
    CHECK(v.frame(0, 8000, 0).empty());
    auto n = v.frame(4000, 8000, 0);
    REQUIRE(n.size() == 2);
    CHECK(n[0].program == 1 && n[0].note == 61 && n[0].volume == 34 && n[0].channel == 90); // 63 × 0.55
    CHECK(n[0].bend == 8192 - 3000);
    CHECK(n[1].program == 0 && n[1].volume == 69 && n[1].channel == 15 && n[1].bend == 8192 + 1500); // 100 × 0.5 × 0.3
    n = v.frame(4000, 8000, 1); // a quarter of the way to the pedal
    CHECK(n[1].channel == 23);
    for (int i = 0; i < 60; ++i) n = v.frame(4000, 8000, 1);
    CHECK(n[1].channel == 49 || n[1].channel == 50);
    n = v.frame(9000, 8000, 1); // past the rev limit: the curves' ends, and only the first gets louder
    REQUIRE(n.size() == 1);
    CHECK(n[0].program == 0 && n[0].bend == 8192 + 3000 && n[0].channel >= 111);
}

TXRD2R_TEST(engine_kind_and_tune)
{
    CarSpec c;
    c.displacement = 1300;
    CHECK(engine_kind(c) == 0);
    c.cylinder_layout = 7;
    CHECK(engine_kind(c) == 2); // whatever its size
    c.displacement = 2600;
    const int want[] = {3, 3, 4, 1, 1, 5, 5, 2, 0};
    for (int i = 0; i < 9; ++i) {
        c.cylinder_layout = static_cast<u8>(i);
        CHECK(engine_kind(c) == want[i]);
    }
    std::vector<u8> record(0x48);
    const auto with = [&](int a, int b, int d) {
        record[0x0B] = static_cast<u8>(a);
        record[0x0D] = static_cast<u8>(b);
        record[0x0F] = static_cast<u8>(d);
        return engine_tune(c, record);
    };
    CHECK(with(0, 0, 0) == 0 && with(1, 1, 0) == 0 && with(1, 1, 1) == 1 && with(3, 3, 2) == 2 && with(4, 4, 4) == 2);
    CHECK(with(5, 4, 4) == 3 && with(5, 5, 5) == 4);
    record[0x0B] = 0;
    c.record_state = 2;
    CHECK(engine_tune(c, record) == 4);
}

TXRD2R_DISC_TEST(engine_sounds_on_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto disc = identify_disc(*iso, &error);
    REQUIRE(disc);
    const auto exe = ExeImage::load(*iso, *disc, &error);
    REQUIRE(exe);
    std::vector<bool> used(142);
    for (int kind = 0; kind < kEngineKinds; ++kind)
        for (int tune = 0; tune < kEngineTunes; ++tune) {
            const auto s = EngineSound::load(*exe, kind, tune, &error);
            REQUIRE(s);
            for (const auto& b : {s->behind, s->driver}) {
                CHECK(b.body == b.header + 71 && b.header >= 2883 && b.header <= 2942);
                used.at(b.header - 2872) = true;
            }
            for (const auto* set : {&s->pulling, &s->turning}) {
                CHECK(set->volume > 0 && !set->layers.empty());
                for (const auto& l : set->layers) {
                    CHECK(l.note >= 60 && l.note <= 64);
                    for (const auto& p : l.volume) CHECK(p.value >= 0 && p.value <= 1);
                    for (const auto& p : l.bend) CHECK(p.value >= 0 && p.value < 16384);
                }
            }
        }
    CHECK(std::count(used.begin(), used.end(), true) == 60); // each has two banks of its own
}
