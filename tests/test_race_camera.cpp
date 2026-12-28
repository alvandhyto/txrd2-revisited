// What a race shows: the cameras (docs/specs/race_camera.md) and the courses as they are drawn (docs/formats/course.md).
#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/disc_id.hpp"
#include "disc/exe_image.hpp"
#include "disc/iso9660.hpp"
#include "formats/car_db.hpp"
#include "game/car_record.hpp"
#include "game/car_setup.hpp"
#include "game/course_walls.hpp"
#include "game/race_camera.hpp"
#include "render/course_scene.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <string>

using namespace txrd2r;

namespace {

using V = std::array<float, 3>;
V minus(const V& a, const V& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
float dot(const V& a, const V& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V plain(const physics::Vec3& v) { return {v.x.v, v.y.v, v.z.v}; }

} // namespace

// A car on the grid of the first course, from every view point and from the driver's seat, standing and turning.
TXRD2R_DISC_TEST(race_cameras)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto disc = identify_disc(*iso, &error);
    REQUIRE(disc && disc->release);
    if (std::string(disc->release->id) != "us") return;
    const auto exe = ExeImage::load(*iso, *disc, &error);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(exe && archive);
    const auto db_file = archive->read(2870, &error);
    REQUIRE(db_file);
    const auto db = CarDatabase::decode(*db_file, &error);
    REQUIRE(db);
    const auto v = load_course_variant(*exe, 1, 0, &error);
    REQUIRE(v);
    const auto road_file = archive->read(static_cast<std::size_t>(v->road), &error);
    const auto line_file = archive->read(static_cast<std::size_t>(v->line), &error);
    REQUIRE(road_file && line_file);
    auto road = decode_road(*road_file, &error);
    auto decoded = decode_driving_line(*line_file, &error);
    REQUIRE(road && decoded);
    const CourseGround ground(std::move(*road));
    const CourseLine line(std::move(*decoded));

    const CarSpec* spec = db->car(78);
    REQUIRE(spec);
    const auto record = new_car_record(*db, 78);
    physics::Car car;
    car.probe = [](const physics::Vec3&, std::uint32_t) { return physics::Ground{}; };
    car.set_up(physics_spec(*spec, record), true);
    CourseCar on(ground, car, &line);
    on.footing.fit_tyres(car, record, 0);
    StartOrder order;
    order.course = 1;
    on.start(start_grid(line, order, v->gates[2].back().place, v->gates[3].front().place).at(0));
    for (int i = 0; i < 60; ++i) on.frame();

    const V ahead = plain(car.frame.row(0)), body = plain(car.frame.row(3));
    float last = 0;
    for (int point = 0; point < 5; ++point) {
        RaceCamera behind(car, spec->size_mm, &line, RaceCamera::View::Behind, point, on.footing.tracker[4].line);
        for (int i = 0; i < 10; ++i) behind.frame();
        const CourseCamera& c = behind.camera();
        const V to_car = minus(body, c.eye);
        CHECK(dot(to_car, ahead) > 4.0F && dot(to_car, ahead) < 8.0F); // behind the car and looking at it
        CHECK(dot(c.forward, ahead) > 0.85F && std::fabs(dot(c.forward, c.right)) < 1e-4F && std::fabs(dot(c.right, c.up)) < 1e-4F);
        CHECK(-to_car[1] > last); // every view point is higher than the one before
        last = -to_car[1];
        const CourseCamera r = behind.reflection(); // from the car to just below the eye, left and right swapped
        const V back = minus(c.eye, r.eye);
        CHECK(r.mirrored && dot(r.forward, back) > 0.9F * std::sqrt(dot(back, back)));
        CHECK(dot(r.right, c.right) > 0.99F && dot(r.up, c.up) > 0.7F);
    }
    RaceCamera seat(car, spec->size_mm, &line, RaceCamera::View::Driver, 0, on.footing.tracker[4].line);
    seat.frame();
    CHECK(std::hypot(seat.camera().eye[0] - body[0], seat.camera().eye[2] - body[2]) < 1.0F);
    CHECK(dot(seat.camera().forward, ahead) > 0.99F);
    const CourseCamera m = seat.mirror(); // straight back; what is on the driver's right is on its right
    CHECK(m.mirrored && m.eye == seat.camera().eye && dot(m.forward, seat.camera().forward) < -0.9999F && m.right == seat.camera().right);
    CHECK(std::fabs(m.focal_x - 0.96045F) < 1e-4F && std::fabs(m.focal_y - 3.5056F) < 1e-3F); // 92.3 degrees across

    // BACK VIEW: from the driver's seat straight back, whatever the view was, and that one again.
    const CoursePlace beside = on.footing.tracker[4].line;
    for (const auto view : {RaceCamera::View::Driver, RaceCamera::View::Behind}) {
        RaceCamera c(car, spec->size_mm, &line, view, 0, beside);
        const V before = c.camera().forward;
        c.look_back(true, beside);
        for (int i = 0; i < 3; ++i) {
            CHECK(c.looking_back() && c.view() == RaceCamera::View::Driver);
            CHECK(dot(c.camera().forward, ahead) < -0.99F && dot(c.camera().right, seat.camera().right) < -0.99F && dot(c.camera().up, seat.camera().up) > 0.99F);
            CHECK(std::hypot(c.camera().eye[0] - seat.camera().eye[0], c.camera().eye[2] - seat.camera().eye[2]) < 0.01F);
            c.look_back(true, beside);
            c.frame();
        }
        c.look_back(false, beside);
        CHECK(!c.looking_back() && c.view() == view && dot(c.camera().forward, before) > 0.999F);
    }
}

// Where the road comes back beside itself, the eye stays over the leg the car is on.
TXRD2R_DISC_TEST(race_camera_in_hairpins)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto disc = identify_disc(*iso, &error);
    REQUIRE(disc && disc->release);
    if (std::string(disc->release->id) != "us") return;
    const auto exe = ExeImage::load(*iso, *disc, &error);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(exe && archive);
    const auto db_file = archive->read(2870, &error);
    const auto v = load_course_variant(*exe, 4, 0, &error);
    REQUIRE(db_file && v);
    const auto db = CarDatabase::decode(*db_file, &error);
    const auto road_file = archive->read(static_cast<std::size_t>(v->road), &error);
    const auto line_file = archive->read(static_cast<std::size_t>(v->line), &error);
    REQUIRE(db && road_file && line_file);
    auto road = decode_road(*road_file, &error);
    auto decoded = decode_driving_line(*line_file, &error);
    REQUIRE(road && decoded);
    const CourseGround ground(std::move(*road));
    const CourseLine line(std::move(*decoded));

    const CarSpec* spec = db->car(78);
    REQUIRE(spec);
    const auto record = new_car_record(*db, 78);
    physics::Car car;
    car.probe = [](const physics::Vec3&, std::uint32_t) { return physics::Ground{}; };
    car.set_up(physics_spec(*spec, record), true);
    CourseCar on(ground, car, &line);
    on.footing.fit_tyres(car, record, 0);
    for (int s = 13; s < line.segments(); s += 13) {
        StartPlace place;
        place.at = line.place_of(s);
        on.start(place);
        RaceCamera behind(car, spec->size_mm, &line, RaceCamera::View::Behind, 0, on.footing.tracker[4].line);
        for (int i = 0; i < 90; ++i) behind.frame();
        const V to_car = minus(plain(car.frame.row(3)), behind.camera().eye);
        CHECK(std::hypot(to_car[0], to_car[2]) < 10.0F);
    }
}

// Every course gives triangles, and a picture for every one that names one.
TXRD2R_DISC_TEST(course_scenes)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto disc = identify_disc(*iso, &error);
    REQUIRE(disc && disc->release);
    if (std::string(disc->release->id) != "us") return;
    const auto exe = ExeImage::load(*iso, *disc, &error);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(exe && archive);
    const Vfs vfs(*archive);
    std::size_t signs = 0, pairs = 0;
    for (int c = 0; c < kCourseCount; ++c) {
        const auto files = load_course_variant(*exe, c, 0, &error);
        REQUIRE(files);
        CourseThings things;
        things.each_mark = true;
        std::vector<int>& gates = things.gates;
        for (const CourseCorner& corner : files->corners) things.signs.push_back(corner.number);
        things.posts = c == 8;
        if (things.posts) things.run = {{20, 21}, {15, 16}, {21, 20}, {1, 6}, {11, 6}};
        for (const auto& list : files->gates)
            for (const CourseGate& g : list)
                if (g.model > 0) gates.push_back(g.model); // else none, or the unused end of a list
        const auto scene = build_course_scene(vfs, *exe, c, 0, things, &error);
        REQUIRE(scene);
        CHECK(scene->numbers.size() == (things.posts ? 9u : 0u) && scene->arrows.size() == things.run.size());
        signs += scene->models.size() - gates.size() - scene->numbers.size();
        if (things.posts) { // the arrows lie between their two posts, and point over the line between them
            CHECK(scene->arrows[0].meshes.empty());
            const auto spread = [&](std::size_t i, std::size_t axis) { return scene->arrows[i].meshes[0].max[axis] - scene->arrows[i].meshes[0].min[axis]; };
            CHECK(spread(1, 0) > spread(1, 2) && spread(2, 0) > spread(2, 2) && spread(3, 2) > spread(3, 0));
        }
        for (const auto& m : scene->models) { // every gate has its pictures, and is in all three views
            pairs += m.marks.size() == 10;
            CHECK(m.marks.empty() || m.marks.size() == 10 || m.marks.size() == 5);
            CHECK(!m.meshes.empty() && m.reflected.size() == m.meshes.size() && m.mirrored.size() == m.meshes.size());
            for (const CourseDraw& d : m.meshes) CHECK(d.tile >= 0 && d.slot < 0 && !d.headlights);
        }
        for (const int t : {scene->sun.sprite, scene->sun.glow, scene->sun.flares[0], scene->sun.flares[1], scene->sun.flares[2]}) {
            REQUIRE(t >= 0);
            const CourseTile& tile = scene->tiles[static_cast<std::size_t>(t)];
            CHECK(tile.width == 64 && tile.height == 64);
        }
        REQUIRE(scene->effects.size() == 17);
        for (const std::size_t i : {4, 5, 6, 7, 9, 13, 15}) CHECK(scene->effects[i] >= 0);
        CHECK(scene->effects[0] < 0 && scene->tiles[static_cast<std::size_t>(scene->effects[13])].width == 32);
        CHECK(scene->vertices.size() > 40000 && scene->vertices.size() % 3 == 0);
        CHECK(!scene->reflected_sky.empty() || c == 16); // that one's sky has none
        std::size_t reflected = 0, mirrored = 0;
        for (const auto& g : scene->groups) {
            reflected += g.reflected.meshes.size();
            mirrored += g.mirrored.meshes.size();
        }
        CHECK(reflected > 0 && mirrored > 0);
        std::size_t one_sided = 0, both = 0, road = 0, underside = 0;
        for (const auto& g : scene->groups) { // every chunk has its box
            std::set<int> boxes;
            for (const auto& s : g.visibility.slots) boxes.insert(s.slot);
            for (const auto* draws : {&g.early, &g.late, &g.reflected.meshes, &g.mirrored.meshes})
                for (const CourseDraw& d : *draws) CHECK(boxes.contains(d.slot));
        }
        for (const auto& g : scene->groups)
            for (const auto* draws : {&g.early, &g.late})
                for (const CourseDraw& d : *draws) {
                    (d.one_sided ? one_sided : both) += d.count;
                    if (!d.one_sided || !d.headlights) continue;
                    for (u32 i = d.first; i < d.first + d.count; i += 3) {
                        const auto& p = scene->vertices;
                        const V a = minus(p[i + 1].pos, p[i].pos), b = minus(p[i + 2].pos, p[i].pos);
                        const float x = a[1] * b[2] - a[2] * b[1], y = a[2] * b[0] - a[0] * b[2], z = a[0] * b[1] - a[1] * b[0];
                        if (std::fabs(y) > 0.9F * std::sqrt(x * x + y * y + z * z)) (y > 0 ? road : underside) += 1;
                    }
                }
        CHECK(one_sided > 0 && both > 0);
        CHECK(road > 200 * underside || c > 12); // the ground shows its upper side
    }
    CHECK(pairs == 368); // one on row 3 has its two marks side by side
    CHECK(signs == 369); // rows 2, 3 and 6 have nine more, for corners they don't list
}
