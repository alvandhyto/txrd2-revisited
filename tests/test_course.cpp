// Course data (docs/formats/course.md).
#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/disc_id.hpp"
#include "disc/exe_image.hpp"
#include "disc/iso9660.hpp"
#include "formats/course.hpp"
#include "formats/pack.hpp"
#include "render/course_sight.hpp"

#include <set>
#include <string>

using namespace txrd2r;

TXRD2R_TEST(course_variants)
{
    CHECK(course_variant(4, 0, 0) == 0 && course_variant(4, 2, 0) == 1 && course_variant(4, 3, 1) == 6);
    CHECK(course_variant(4, 5, 1) == 7 && course_variant(13, 3, 1) == 0 && course_variant(7, 2, 1) == 2);
    std::set<int> numbers;
    for (int c = 0; c < kCourseCount; ++c) numbers.insert(course_number(c));
    CHECK(static_cast<int>(numbers.size()) == kCourseCount && *numbers.begin() == 0 && *numbers.rbegin() == kCourseCount - 1);
}

TXRD2R_TEST(course_rejects_short_data)
{
    std::string error;
    const std::vector<u8> d(64, 0xFF);
    for (std::size_t n = 0; n <= d.size(); n += 4) {
        const ByteSpan s = ByteSpan(d).first(n);
        CHECK(!decode_road(s, &error) && !decode_driving_line(s, &error) && !decode_visibility(s, &error));
        CHECK(!decode_course_materials(s, &error) && !decode_scenery_chunk(s, &error));
        CHECK(!decode_scenery_sprites(s, &error) && !decode_hiding_walls(s, &error));
    }
}

// course.md §9.5
TXRD2R_TEST(course_hiding_walls)
{
    const std::vector<HidingWalls> hiding{{{-10, 0, 20}, {10, 0, 20}, {{Vec3{10, 0, 20}, Vec3{-10, 0, 20}}}}};
    const Vec3 near_side{0, 5, 0}, far_side{0, 90, 100};
    const bool one = in_sight(hiding, near_side, far_side), other = in_sight(hiding, far_side, near_side);
    CHECK(one != other); // one way only
    const Vec3 &from = one ? far_side : near_side, &to = one ? near_side : far_side;
    CHECK(!in_sight(hiding, from, to));
    CHECK(in_sight(hiding, {40, 0, from[2]}, {40, 0, to[2]})); // past its end
    const float before = from[2] > 20 ? 1.0F : -1.0F;
    CHECK(in_sight(hiding, {0, 0, 20 + 5 * before}, to));
    CHECK(!in_sight(hiding, {0, 0, 20 + 7 * before}, to));
    CHECK(in_sight({}, from, to));
    // A bend's sign: one of its two marks is enough.
    const Vec3 seen{40, 0, to[2]}, past{40, 0, from[2]};
    CHECK(!in_sight(hiding, from, to, {}) && !in_sight(hiding, from, to, std::vector{to}));
    CHECK(in_sight(hiding, past, to, std::vector{to, seen}) && in_sight(hiding, past, seen, {}));
}

TXRD2R_TEST(course_chunks_in_sight)
{
    const auto box = [](float x0, float z0, float x1, float z1) {
        return VisibilityBox{{(x0 + x1) / 2, 0, (z0 + z1) / 2}, {Vec3{x0, 0, z0}, Vec3{x1, 0, z0}, Vec3{x1, 0, z1}, Vec3{x0, 0, z1}}, {x0, 0, z0}, {x1, 0, z1}};
    };
    const VisibilityTable t{box(0, 0, 1000, 100), {{0, 1, box(0, 0, 100, 100)}, {2, 1, box(400, 0, 500, 100)}}}; // no slot 1
    CHECK(distance_to_group(t.box, {50, 9, 50}, 300) == 0);
    CHECK(distance_to_group(t.box, {-100, 0, -100}, 300) == 150);
    CHECK(distance_to_group(t.box, {-300, 0, 0}, 300) == 300);
    CHECK((chunks_in_sight(t, {}, {50, 0, 50}, 300) == std::vector<bool>{true, false, false})); // 353 to slot 2's corner
    CHECK((chunks_in_sight(t, {}, {51, 0, 1}, 300) == std::vector<bool>{true, false, true}));
    CHECK(chunks_in_sight(t, {}, {-371, 0, 0}, 300).empty());
}

// Drawn farther than the game does: nothing may hang in the sky.
TXRD2R_TEST(course_farther_scenery)
{
    const auto box = [](float x0, float y, float x1) {
        return VisibilityBox{{(x0 + x1) / 2, y, 50}, {Vec3{x0, 0, 0}, Vec3{x1, 0, 0}, Vec3{x1, 0, 100}, Vec3{x0, 0, 100}}, {x0, y, 0}, {x1, y, 100}};
    };
    const ChunkGround flat{{0, 10000, 0}, 0};
    // By distance alone the game draws slot 0, and 500 m let all through.
    const VisibilityTable road{box(0, 0, 400), {{0, 1, box(0, 0, 100)}, {1, 1, box(200, 0, 300)}, {2, 1, box(300, 0, 400)}}};
    const std::vector<ChunkGround> level(3, flat);
    const Vec3 eye{0, 40, 50};
    const auto seen = [&](const VisibilityTable& t, std::span<const HidingWalls> hiding, float far) {
        const SceneryInSight one{t, level};
        return scenery_in_sight({&one, 1}, hiding, eye, 20, far)[0];
    };
    CHECK((seen(road, {}, 20) == std::vector<bool>{true, false, false}));
    CHECK((seen(road, {}, 500) == std::vector<bool>{true, false, false})); // a gap of 100 m
    VisibilityTable whole = road;
    whole.slots[1].box = box(101, 0, 300);
    CHECK((seen(whole, {}, 500) == std::vector<bool>{true, true, true}));
    CHECK((seen(whole, {}, 15) == std::vector<bool>{true, false, false}));
    VisibilityTable hill = whole;
    hill.slots[2].box = box(300, 60, 400); // seen from below
    CHECK((seen(hill, {}, 500) == std::vector<bool>{true, true, false}));
    hill = whole;
    hill.slots[1].box.centre[1] = 60; // and what lies behind such a piece
    CHECK((seen(hill, {}, 500) == std::vector<bool>{true, false, false}));
    CourseAtmosphere air;
    for (CourseFog& f : air.fog) f.draw_distance = 300;
    air.reach(2);
    CHECK(air.fog[CourseAtmosphere::MainView].draw_distance == 600 && air.own_distance(CourseAtmosphere::MainView) == 300);
    CHECK(air.own_distance(CourseAtmosphere::Mirror) == 300 && air.own_distance(CourseAtmosphere::Reflection) == 300);
}

TXRD2R_TEST(course_shine_power)
{
    CourseAtmosphere air;
    for (const auto& [exponent, power] : {std::pair{0, 1.0F}, {2, 1.0F}, {3, 2.0F}, {6, 2.0F}, {7, 4.0F}, {64, 32.0F}}) {
        air.shine_exponent = exponent;
        CHECK(air.shine_power() == power);
    }
}

TXRD2R_TEST(course_fog_weight)
{
    CourseFog f;
    f.draw_distance = 100;
    f.start = 10;
    f.end = 90;
    CHECK(f.effective_end() > 109.9F && f.effective_end() < 110.1F); // never nearer than 1.1 times the draw distance
    CHECK(f.weight(0) == 1 && f.weight(10) == 1 && f.weight(200) == 0);
    CHECK(f.weight(60) > 0.49F && f.weight(60) < 0.51F);
    f.end = 210;
    CHECK(f.weight(110) > 0.49F && f.weight(110) < 0.51F);
}

// Every course of the disc: road, line, and the first chunk of each scenery group. `txrd2rtool course` reads all.
TXRD2R_DISC_TEST(course_files)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto disc = identify_disc(*iso, &error);
    REQUIRE(disc && disc->release);
    if (std::string(disc->release->id) != "us") return; // the table's address is only known there
    const auto exe = ExeImage::load(*iso, *disc, &error);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(exe && archive);
    const auto load = [&](int entry) {
        auto d = archive->read(static_cast<std::size_t>(entry), &error);
        return d ? std::move(*d) : std::vector<u8>();
    };
    for (int c = 0; c < kCourseCount; ++c) {
        const auto v = load_course_variant(*exe, c, 0, &error);
        REQUIRE(v);
        CHECK(v->sun_set == 0 && v->sun >= 0);
        const auto air = load_course_atmosphere(*exe, c, 0, &error);
        REQUIRE(air);
        for (const auto& f : air->fog) CHECK(f.draw_distance > 0 && f.start < f.effective_end() && f.colour <= 0xFFFFFF);
        CHECK(air->reflected > 0 && air->reflected <= 1 && air->shine >= 0 && air->shine <= 2);
        CHECK(air->shine_exponent >= 0 && air->shine_exponent < 256);
        CHECK(air->sun_size[0] == 1 && air->sun_size[1] == 1 && air->glow_size == 2);
        const auto road = decode_road(load(v->road), &error);
        const auto line = decode_driving_line(load(v->line), &error);
        REQUIRE(road && line);
        CHECK(!line->packed);
        for (const auto& a : line->areas)
            for (const auto& s : a.segments)
                CHECK(s.road_area == 0xFFFF || (s.road_area < road->size() && s.road_block < (*road)[s.road_area].blocks.size()));
        const auto hiding = decode_hiding_walls(load(v->hiding), &error);
        REQUIRE(hiding);
        for (const auto& h : *hiding) CHECK(!h.walls.empty() && h.min[0] <= h.max[0] && h.min[2] <= h.max[2]);
        for (const auto& list : v->gates)
            for (const auto& g : list) {
                REQUIRE(g.place.area >= 0 && g.place.area < static_cast<int>(line->areas.size()));
                const auto& segments = line->areas[static_cast<std::size_t>(g.place.area)].segments;
                REQUIRE(g.place.segment < static_cast<int>(segments.size()));
                if (g.model <= 0) continue; // none, or the unused end of a list
                const auto model = decode_course_model(load(g.model), &error);
                REQUIRE(model && !model->meshes.empty());
                CHECK(model->materials.size() == model->meshes.size());
                for (std::size_t i = 0; i < model->meshes.size(); ++i) {
                    CHECK(model->meshes[i].views == 11 && (model->materials[i].order == 50 || model->materials[i].order == 51));
                    for (std::size_t a = 0; a < 3; ++a)
                        CHECK(model->meshes[i].min[a] >= model->min[a] - 0.01F && model->meshes[i].max[a] <= model->max[a] + 0.01F);
                }
            }
        for (const auto& g : v->groups) {
            if (g.index < 0) continue;
            const auto index = load(g.index);
            const auto parts = parse_pack(index);
            REQUIRE(parts && parts->size() == 4);
            const auto materials = decode_course_materials(ByteSpan(index).subspan((*parts)[3].offset, (*parts)[3].size), &error);
            const auto chunk = decode_scenery_chunk(load(g.first), &error);
            REQUIRE(materials && chunk);
            for (const auto& m : *chunk) CHECK(m.material < materials->size());
            for (const auto& m : *materials) CHECK(m.order < 150);
        }
    }
}
