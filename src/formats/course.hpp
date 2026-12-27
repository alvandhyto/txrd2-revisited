// Course data (docs/formats/course.md): the course table of the boot executable, and the files it names: road
// surface, driving line, scenery group index with its materials, visibility boxes and scenery chunks.
//
// The table and the start and corner places are read from the player's own disc (NTSC-U executable).
#pragma once

#include "base/bytes.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class ExeImage;

using Vec3 = std::array<float, 3>;

// ---- the course table (course.md §1) ----

inline constexpr int kCourseCount = 21;
inline constexpr int kCourseVariants = 8;

// The table is in file order; the game numbers the courses in another order (course.md §1.1).
int course_number(int course);

// Which of a course's eight variants the settings of a race use. `weather` 0..5, `night` 0 or 1.
int course_variant(int course, int weather, int night);

struct CoursePlace { // a place along the driving line
    int area = 0;
    int segment = 0;
};
struct CourseGate { // a start or a goal
    CoursePlace place;
    int marker = 0;
    int model = 0; // archive entry of the gate's XVI0 model
};
struct CourseCorner {
    int number = 0;
    CoursePlace start, end;
};
struct SceneryGroup {
    int index = -1; // archive entry of the group's index file; -1 = the group has no files
    int first = 0;  // archive entries of its chunks
    int last = 0;
};
struct CourseVariant {
    u32 key = 0;  // tells variants that share their files apart from the others
    int hiding = 0; // archive entry of the hiding walls
    int road = 0; // archive entries
    int line = 0;
    int fixed = 0;
    int fixed_pictures = 0;
    int sun_set = 0, sun = -1; // the set of the fixed scenery and the first of the sun's six pictures in it; -1: no sun
    std::vector<SceneryGroup> groups;
    std::array<std::vector<CourseGate>, 4> gates; // direction A starts and goals, direction B starts and goals
    std::vector<CourseCorner> corners;
};

std::optional<CourseVariant> load_course_variant(const ExeImage& exe, int course, int variant, std::string* error);

// ---- the road surface (course.md §3) ----

struct RoadLink { // a block that continues in another area
    int from = -1; // -1: no link
    int area = 0;
    int block = 0;
};
struct RoadFace {
    std::array<u16, 4> vertex{}; // the fourth is 0xFFFF for a triangle
    u16 surface = 0;
    u16 flags = 0;
};
struct RoadWall {
    u16 a = 0, b = 0;
    u16 id = 0;
};
struct RoadBlock {
    u16 face_count = 0, first_face = 0;
    u16 wall_count = 0, first_wall = 0;
    std::array<u16, 4> outline{}; // 0xFFFF as the fourth: three corners
    float height = 0;
};
struct RoadArea {
    float reach = 0, middle = 0; // half its size, and the height of its middle
    float min_x = 0, min_z = 0, max_x = 0, max_z = 0;
    std::vector<std::array<float, 2>> outline; // x, z
    std::array<RoadLink, 6> links;
    std::vector<Vec3> vertices;
    std::vector<u16> colours; // per vertex, five bits each
    std::vector<RoadBlock> blocks;
    std::vector<RoadFace> faces;
    std::vector<RoadWall> walls;
};
std::optional<std::vector<RoadArea>> decode_road(ByteSpan data, std::string* error);

// ---- the driving line (course.md §4) ----

struct LineSegment {
    Vec3 centre{}, edge_a{}, edge_b{};
    u16 road_area = 0, road_block = 0; // under the centre; 0xFFFF both: no road there
};
struct LineArea {
    u16 type = 0;
    Vec3 min{}, max{};
    std::vector<CoursePlace> next, previous;
    std::vector<LineSegment> segments;
    // A car behind the first segment of a line that has nothing before it is at segment −1, and the game reads its points
    // from what lies there in the file: the last centre as edge a, the last edge a as edge b.
    LineSegment before_first;
};
struct DrivingLine {
    bool packed = false; // points stored as small offsets from a base; not read yet
    std::vector<LineArea> areas;
};
std::optional<DrivingLine> decode_driving_line(ByteSpan data, std::string* error);

// ---- scenery (course.md §5-§8) ----

struct VisibilityBox {
    Vec3 centre{};
    std::array<Vec3, 4> corners{}; // seen from above; the first has the lowest x and z, the third the highest
    Vec3 min{}, max{};
};
struct VisibilitySlot {
    int slot = 0;
    int meshes = 0;
    VisibilityBox box;
};
struct VisibilityTable {
    VisibilityBox box;
    std::vector<VisibilitySlot> slots;
};
std::optional<VisibilityTable> decode_visibility(ByteSpan data, std::string* error);

// Walls nobody sees that hide the scenery behind them (course.md §6.3). Only x and z count.
struct HidingWalls {
    Vec3 min{}, max{};
    std::vector<std::array<Vec3, 2>> walls;
};
std::optional<std::vector<HidingWalls>> decode_hiding_walls(ByteSpan file, std::string* error);

struct CourseMaterialLayer {
    u16 file = 0;    // high byte: 0, 1 = the course's two picture sets, 2, 3 = the group's two
    u16 picture = 0;
    u64 prim = 0, alpha = 0, clamp = 0, test = 0; // GS register values

    bool textured() const { return (prim & 0x10) != 0; }
    bool blended() const { return (prim & 0x40) != 0; } // else `alpha` isn't used
};
struct CourseMaterial {
    static constexpr u32 kVertexColours = 0x02; // else `colour`
    static constexpr u32 kOneSided = 0x10;      // triangles seen from behind aren't drawn
    static constexpr u32 kTextured = 0x40;
    static constexpr u32 kHeadlights = 0x01000000; // the headlights shine on it
    static constexpr u32 kSecondLayer = 0x80; // on no material of the disc

    u32 order = 0; // 0-149, lower is drawn first; from the list in front of the records
    u32 flags = 0;
    std::array<float, 4> colour{}; // 1 = full
    std::array<CourseMaterialLayer, 2> layer;
};
std::optional<std::vector<CourseMaterial>> decode_course_materials(ByteSpan data, std::string* error);

struct SceneryVertex {
    Vec3 pos{};
    float u = 0, v = 0;
    std::array<u8, 4> rgba{255, 255, 255, 255}; // 255 = full; the game draws floor(c * 128 / 255), where 128 = 1
    bool no_triangle = false; // true for the first two vertices of a strip
};
struct SceneryMesh {
    u32 material = 0;
    u32 views = 0; // drawn in a view when this shares a bit with the view's mask; bit 0 is the main view
    Vec3 min{}, max{};
    std::vector<std::vector<SceneryVertex>> batches;
    // For each batch: false if its even triangles (corners 0 1 2, 2 3 4 …) show the side on which they run anticlockwise.
    std::vector<bool> reversed;
};
std::optional<std::vector<SceneryMesh>> decode_scenery_chunk(ByteSpan data, std::string* error);

// A gate: scenery in a file of its own, with a material for each mesh. It stands where its points say (course.md §8.1).
struct CourseModel {
    Vec3 min{}, max{};
    std::vector<CourseMaterial> materials;
    std::vector<SceneryMesh> meshes;
};
std::optional<CourseModel> decode_course_model(ByteSpan data, std::string* error);

// Flat pictures that turn to the camera: spectators and the glow of lamps (course.md §6.2).
struct ScenerySprite {
    Vec3 pos{};
    float size = 0;
    std::array<float, 4> rgba{}; // 128 = 1
};
struct ScenerySprites {
    u32 flags = 0;
    u8 file = 0; // picture set and picture, as in a material
    u16 picture = 0;
    u64 prim = 0, alpha = 0, clamp = 0, test = 0;
    Vec3 min{}, max{};
    std::vector<ScenerySprite> sprites;

    bool upright() const { return (flags & 0x40) != 0; } // stands on its point; else its point is the middle
};
std::optional<std::vector<ScenerySprites>> decode_scenery_sprites(ByteSpan data, std::string* error);

// ---- fog and light (course.md §9) ----

struct CourseFog {
    float draw_distance = 0;
    u32 clear = 0, colour = 0; // 0xRRGGBB
    float start = 0, end = 0;  // `end` as stored

    float effective_end() const { return end > 1.1F * draw_distance ? end : 1.1F * draw_distance; }
    // How much of a surface's own colour is left at a depth, 0-1. The rest is the fog colour.
    float weight(float depth) const;
};
struct CourseAtmosphere {
    enum Set { MainView = 0, FarScenery = 1, Reflection = 4, Sky = 6, Mirror = 7 };
    // Draws so many times as far, with the fog as much farther off. The port's own (docs/dev/APP.md "Graphics settings").
    void reach(float times)
    {
        for (const Set s : {MainView, Mirror})
            for (float* distance : {&fog[s].draw_distance, &fog[s].start, &fog[s].end}) *distance *= times;
        farther *= times;
    }
    float farther = 1; // what `reach` made of the two
    // How far the game itself draws, where `reach` made it farther.
    float own_distance(Set s) const { return farther > 1 && (s == MainView || s == Mirror) ? fog[s].draw_distance / farther : fog[s].draw_distance; }
    std::array<float, 2> sun{}; // degrees
    std::array<float, 2> sun_size{}; // of its picture, wide and high: 1 = as many pixels of 640 x 448 as it has
    float glow_size = 0;             // the same, of a quarter of its glow
    // What lights the cars there (§9): 1 = full. `sunlight` comes from the sun, `skylight` straight down.
    std::array<float, 3> ambient{}, sunlight{}, skylight{};
    std::array<float, 3> to_sun() const; // length 1
    // What the cars reflect there (specs/race_camera.md §6)
    float reflected = 0;     // how much of the scenery's own brightness, 1 = all
    float shine = 0;         // how strong the lights' highlights are, 1 = as the light
    int shine_exponent = 0;  // the file's
    float shine_power() const; // the one it amounts to
    std::array<CourseFog, 8> fog;
};
std::optional<CourseAtmosphere> load_course_atmosphere(const ExeImage& exe, int course, int variant, std::string* error);

} // namespace txrd2r
