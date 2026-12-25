#include "game/course_map.hpp"

#include "disc/exe_image.hpp"
#include "formats/pack.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

namespace txrd2r {

namespace {

constexpr int kSections = kCoursePlaces - 1;
// Metres: for each long course nine sections on the way down and nine on the way up, then a pair for each of the others.
struct WayTable {
    u32 of_long, of_short;
};
constexpr WayTable kLengths{0x3DE640, 0x3DE960}, kClimbs{0x3DE9A0, 0x3DECC0};

constexpr u32 kEntries = 0x3CC5A0;                                            // an archive entry for each course, −1 for none
constexpr u32 kPartsOfLong = 0x3CC600, kPartsOfShort = 0x3CC6E0, kPartsOfHokkaido = 0x3CC700; // pairs: material, part; −1 ends them
constexpr int kHokkaido = 11, kFirstShort = 13; // in the order of the names
constexpr std::size_t kCourseItem = 0, kGroundItem = 1, kStartItem = 2, kGoalItem = 3, kLooksItem = 4, kPlacesItem = 5, kItems = 6;

constexpr int kSteps = 15;
constexpr float kAcross = 45, kPixelShape = 0.9125f; // degrees; a pixel's width as a share of its height
constexpr Rgba kDark{63, 63, 63, 255}, kRed{255, 0, 0, 255}, kWhite{255, 255, 255, 255}, kBlue{0, 100, 201, 255}, kOrange{201, 100, 0, 255};

float way(const ExeImage& exe, const WayTable& tables, int course, int from, int to)
{
    const auto value = [&](u32 table, int index) {
        const auto word = exe.word(table + 4 * static_cast<u32>(index));
        return word ? std::bit_cast<float>(*word) : 0.0f;
    };
    const bool up = from < to;
    if (course >= kLongCourses) return from == to ? 0.0f : value(tables.of_short, 2 * (course - kLongCourses) + (up ? 1 : 0));
    float sum = 0;
    for (int i = std::min(from, to); i < std::max(from, to); ++i) sum += value(tables.of_long, (2 * course + (up ? 1 : 0)) * kSections + i);
    return std::abs(sum);
}

// A count, then that many four-float headers, then the vectors.
std::vector<Vec3> vectors(ByteSpan d)
{
    std::vector<Vec3> out;
    if (d.size() < 16) return out;
    const auto f32 = [&](std::size_t at) { return std::bit_cast<float>(read_le32(&d[at])); };
    const std::size_t count = read_le32(&d[4]), first = 16 * (std::size_t{read_le32(&d[0])} + 1);
    for (std::size_t at = first; out.size() < 2 * count && at + 16 <= d.size(); at += 16) out.push_back({f32(at), f32(at + 4), f32(at + 8)});
    return out;
}

} // namespace

float way_length(const ExeImage& exe, int course, int from, int to) { return way(exe, kLengths, course, from, to); }
float way_climb(const ExeImage& exe, int course, int from, int to) { return way(exe, kClimbs, course, from, to); }

Rgba CourseMap::colour(int part, const Marks& marks)
{
    constexpr int kRoad = 1, kCorners = 10, kNight = 19, kLast = 26;
    const auto run = [&](int section) { return std::min(marks.from, marks.to) <= section && section < std::max(marks.from, marks.to); };
    if (part >= kLast) return kOrange;
    if (part >= kNight) {
        const int section = part - kNight + 1;
        return !run(section) ? kDark : (marks.night >> section & 1u) != 0 ? kOrange : kWhite;
    }
    if (part >= kCorners) return !run(part - kCorners) ? kDark : marks.corners ? kBlue : kWhite;
    if (part >= kRoad) return run(part - kRoad) ? kWhite : kDark;
    return kRed;
}

CourseMap::Model CourseMap::pieces(const CourseModel& model, const std::vector<std::pair<int, int>>& list)
{
    Model out;
    for (const auto& [material, part] : list) {
        if (material < 0 || static_cast<std::size_t>(material) >= model.materials.size()) continue;
        Piece piece{part, model.materials[static_cast<std::size_t>(material)].layer[0].blended(), {}};
        std::vector<SceneryVertex>& strip = piece.strip;
        for (const SceneryMesh& mesh : model.meshes) {
            if (mesh.material != static_cast<u32>(material)) continue;
            for (const auto& batch : mesh.batches) {
                bool going = false;
                for (std::size_t i = 2; i < batch.size(); ++i) {
                    if (batch[i].no_triangle) {
                        going = false;
                        continue;
                    }
                    if (!going) {
                        if (!strip.empty()) strip.push_back(strip.back());
                        strip.insert(strip.end(), {batch[i - 2], batch[i - 2], batch[i - 1]});
                    }
                    strip.push_back(batch[i]);
                    going = true;
                }
            }
        }
        out.push_back(std::move(piece));
    }
    return out;
}

std::optional<CourseMap> CourseMap::load(const Vfs& vfs, const ExeImage& exe, int course, std::string* error)
{
    const auto fail = [&](const char* what) {
        if (error) *error = what;
        return std::nullopt;
    };
    const int order = course >= 0 && course < static_cast<int>(kCourseOrder.size()) ? kCourseOrder[static_cast<std::size_t>(course)] : -1;
    const int entry = order < 0 ? -1 : static_cast<int>(exe.word(kEntries + 4 * static_cast<u32>(order)).value_or(~0u));
    if (entry < 0) return fail("course map: this course has none");
    const auto file = vfs.load(static_cast<std::size_t>(entry), error);
    if (!file) return std::nullopt;
    const auto items = parse_pack(*file);
    if (!items || items->size() < kItems) return fail("course map: not a pack of four models and two lists");
    const auto item = [&](std::size_t i) { return ByteSpan(*file).subspan((*items)[i].offset, (*items)[i].size); };

    std::vector<std::pair<int, int>> parts;
    const u32 list = order == kHokkaido ? kPartsOfHokkaido : order >= kFirstShort ? kPartsOfShort : kPartsOfLong;
    for (u32 at = list; at < list + 0x100; at += 8) {
        const int material = static_cast<int>(exe.word(at).value_or(~0u));
        if (material < 0) break;
        parts.emplace_back(material, static_cast<int>(exe.word(at + 4).value_or(~0u)));
    }

    CourseMap map;
    const auto read = [&](std::size_t i, Model& to, const std::vector<std::pair<int, int>>& order_of) {
        const auto model = decode_course_model(item(i), error);
        if (model) to = pieces(*model, order_of);
        return model.has_value();
    };
    const std::vector<std::pair<int, int>> ground{{0, -1}, {1, -1}}, marker{{1, -1}, {0, -1}};
    if (!read(kCourseItem, map.course_, parts) || !read(kGroundItem, map.ground_, ground) || !read(kStartItem, map.start_, marker) || !read(kGoalItem, map.goal_, marker))
        return std::nullopt;
    const std::vector<Vec3> looks = vectors(item(kLooksItem)), places = vectors(item(kPlacesItem));
    for (std::size_t i = 0; i + 1 < looks.size(); i += 2) map.looks_.emplace_back(looks[i], looks[i + 1]);
    for (std::size_t i = 0; i < places.size(); i += 2) map.places_.push_back(places[i]); // each has a direction too, not used
    if (map.looks_.empty() || map.places_.size() < 2) return fail("course map: no places");
    return map;
}

void CourseMap::look_at(int section)
{
    section_ = std::clamp(section, 0, static_cast<int>(looks_.size()) - 1);
    from_ = eye_;
    step_ = 0;
}

void CourseMap::frame()
{
    if (step_ >= kSteps) return;
    const float share = static_cast<float>(++step_) / kSteps;
    const Vec3& to = looks_[static_cast<std::size_t>(section_)].first;
    for (std::size_t i = 0; i < 3; ++i) eye_[i] = std::lerp(from_[i], to[i], share);
}

// The camera always looks straight down with −z at the top (§4), and nothing compares depths: what comes later covers.
void CourseMap::draw(Renderer2D& r, const Model& model, const Vec3& at, const Marks& marks) const
{
    const float focal = kScreenWidth / 2 / std::tan(kAcross / 2 * 3.14159265f / 180);
    std::vector<Vertex2D> strip;
    for (const Piece& piece : model) {
        strip.clear();
        const Rgba own = piece.part < 0 ? kWhite : colour(piece.part, marks);
        for (const SceneryVertex& v : piece.strip) {
            const float depth = std::max(eye_[1] - (v.pos[1] + at[1]), 0.01f);
            const Rgba c = piece.part < 0 ? Rgba{v.rgba[0], v.rgba[1], v.rgba[2], 255} : own;
            strip.push_back({kScreenWidth / 2 + focal * (v.pos[0] + at[0] - eye_[0]) / depth,
                             kScreenHeight / 2 + focal * kPixelShape * (v.pos[2] + at[2] - eye_[2]) / depth, 0, 0, c});
        }
        r.draw_strip(nullptr, strip.data(), strip.size(), piece.subtract ? Blend::Subtract : Blend::Opaque);
    }
}

void CourseMap::draw(Renderer2D& r, const Marks& marks) const
{
    draw(r, ground_, {}, marks);
    draw(r, course_, {}, marks);
    const auto place = [&](int n) { return places_[static_cast<std::size_t>(std::clamp(n, 0, static_cast<int>(places_.size()) - 1))]; };
    draw(r, start_, place(marks.from), marks);
    draw(r, goal_, place(marks.to), marks);
}

} // namespace txrd2r
