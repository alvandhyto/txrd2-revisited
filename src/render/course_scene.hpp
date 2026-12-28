// A whole course ready to be drawn: its sky, its scenery, the pictures on them and the order they are drawn in
// (docs/formats/course.md). gpu_course.cpp draws it.
#pragma once

#include "base/bytes.hpp"
#include "formats/course.hpp"
#include "formats/post_course.hpp"
#include "render/course_sight.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class Vfs;
struct ParkingLot;

// A picture as one use of it sees it: the part its GS CLAMP value lets through, so that the ordinary repeat and clamp of
// a graphics card do the rest.
struct CourseTile {
    u32 width = 0, height = 0;
    bool repeat_u = false, repeat_v = false;
    std::vector<u8> rgba;
};

struct CourseVertex {
    Vec3 pos{};
    std::array<float, 2> uv{};
    std::array<u8, 4> rgba{}; // as the GS takes them: 128 = 1
    // Scenery: from this corner to the triangle's other two; a triangle with a corner beyond the fog's end isn't drawn.
    // Sprites: `a` is the corner's place from the middle of the picture (right, up), metres; `b` starts with 1 for a glow.
    std::array<float, 3> a{}, b{};
};

enum class CourseBlend : u8 { Opaque, Mix, Add, Subtract };

// Triangles that are drawn together.
struct CourseDraw {
    int tile = -1;          // −1: no picture
    int slot = -1;          // scenery: its chunk's place in the group's visibility table
    CourseBlend blend = CourseBlend::Opaque;
    bool cut_out = false;   // alpha test: greater than half
    bool writes_depth = true;
    bool headlights = false; // lit by them
    bool one_sided = false; // only seen from the side on which its corners run anticlockwise
    u32 first = 0, count = 0; // vertices, three each triangle
    Vec3 min{}, max{};      // what it covers; for the sky from the camera
};

// Triangles of the moment. A batch without a picture lies on the road.
struct CourseEffects {
    struct Batch {
        int picture = -1; // of the effects' (CourseScene::effects)
        CourseBlend blend = CourseBlend::Mix; // Opaque: cut out by its alpha, and it hides what is behind it
        u32 first = 0, count = 0;
    };
    std::vector<CourseVertex> vertices;
    std::vector<Batch> batches; // in drawing order
};

struct CourseScene {
    std::vector<CourseTile> tiles;
    std::vector<CourseVertex> vertices;
    // In drawing order. The sky is centred on the camera; after `far` the depth is forgotten.
    std::vector<CourseDraw> sky, far;
    std::vector<CourseDraw> reflected_sky; // the sky in what cars reflect (docs/specs/race_camera.md §6)
    struct Group {
        std::vector<CourseDraw> early, late; // of draw order below 50, and the rest
        std::vector<CourseDraw> glows;       // sprites: lamps
        std::vector<CourseDraw> people;      // sprites: spectators
        // What a smaller picture shows of it: what cars reflect, and the mirror (docs/specs/race_camera.md §6, §7)
        struct Extra {
            std::vector<CourseDraw> meshes, glows, people;
        };
        Extra reflected, mirrored;
        VisibilityTable visibility;
        std::vector<ChunkGround> ground; // of each slot of the table; none in a lot
    };
    std::vector<Group> groups;
    // Models that stand on the course by themselves: corner signs, gates and posts (docs/formats/course.md §9.6, §9.7).
    struct Model {
        std::vector<CourseDraw> meshes, reflected, mirrored; // of the main picture and the smaller ones
        Vec3 centre{};
        std::vector<Vec3> marks; // of a corner sign: places on each of its marks (CourseThings::each_mark)
    };
    std::vector<Model> models;
    std::vector<Model> arrows;       // on the ground, one for each of a run's gates (docs/formats/post_course.md); one is shown at a time
    std::vector<CourseDraw> numbers; // sprites above the posts, without fog
    std::vector<HidingWalls> hiding;
    // The sun (docs/formats/course.md §9.8): the tiles of its picture, of a quarter of its glow and of the light in the lens.
    struct Sun {
        int sprite = -1, glow = -1; // -1: this course and weather have no sun, or a lot's has no glow
        std::array<int, 3> flares{-1, -1, -1};
    };
    Sun sun;
    std::vector<int> effects; // the tiles of the effects' pictures, by number (docs/specs/race_effects.md §1); -1: not drawn on the course
    CourseAtmosphere atmosphere;
    CourseTile beam; // the light of a car's headlights on the road (docs/formats/course.md §9.4)
};

// What a race puts on its course.
struct CourseThings {
    std::vector<int> gates; // archive entries (CourseGate::model); -1 for one without a model
    std::vector<int> signs; // the numbers of the corners whose signs stand there
    bool each_mark = false; // show a sign when either of its marks is in sight: the port's own (docs/formats/course.md §9.7)
    bool posts = false;     // the posts of the lot that has them
    PostRun run;            // the way through the posts, for its arrows
};

std::optional<CourseScene> build_course_scene(const Vfs& vfs, const ExeImage& exe, int course, int variant, const CourseThings& things,
                                              std::string* error);
// A parking lot (docs/formats/parking_lot.md): one group.
std::optional<CourseScene> build_lot_scene(const Vfs& vfs, const ParkingLot& lot, std::string* error);

} // namespace txrd2r
