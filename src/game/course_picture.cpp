#include "game/course_picture.hpp"

#include "game/modes.hpp"
#include "game/movie_player.hpp"
#include "render/renderer2d.hpp"

#include <array>

namespace txrd2r {

namespace {

// §21.4: the still and the movie of a course are numbered in another order (0x20FCB0); the movies' archive entries
// (0x3979B0 from 40 on, by day; from 59 on, by night, only for the long courses).
constexpr std::array<int, CoursePicture::kCourses> kPictureOfCourse{0, 4, 2, 1, 9, 7, 8, 6, 10, 3, 5, 11, 12, 13, 14, 15, 16, 18, 17};
constexpr std::array<u32, CoursePicture::kCourses> kDayMovie{3072, 3068, 3075, 3070, 3077, 3079, 3081, 3089, 3084, 3092,
                                                             3096, 3091, 3094, 3086, 3074, 3095, 3087, 3088, 3083};
constexpr std::array<u32, CoursePicture::kLongCourses> kNightMovie{3073, 3069, 3076, 3071, 3078, 3080,
                                                                   3082, 3090, 3085, 3093, 3097};
constexpr u32 kDayStills = 3099, kNightStills = 3100;
constexpr float kX = 353, kY = 0, kWidth = 288, kHeight = 400;
constexpr int kRest = 12; // ours: ticks the course stays put before its movie is read

int picture_of(int course) { return kPictureOfCourse[static_cast<std::size_t>(course)]; }
bool by_night(int course, bool night) { return night && picture_of(course) < CoursePicture::kLongCourses; }

} // namespace

CoursePicture::CoursePicture() = default;
CoursePicture::~CoursePicture() = default;

void CoursePicture::hide()
{
    movie_.reset();
    entry_ = 0;
}

void CoursePicture::tick(GameContext& ctx, int course, bool night)
{
    course_ = course;
    night_ = night;
    const auto p = static_cast<std::size_t>(picture_of(course));
    const u32 entry = by_night(course, night) ? kNightMovie[p] : kDayMovie[p];
    if (entry != entry_) {
        movie_.reset();
        entry_ = entry;
        rest_ = kRest;
    }
    if (!movie_ && rest_ > 0 && --rest_ == 0) movie_ = std::make_unique<MoviePlayer>(ctx.vfs, entry, nullptr, true);
    if (movie_) movie_->tick();
}

void CoursePicture::draw(Renderer2D& r) const { draw_at(r, kX, kY, 1); }

void CoursePicture::draw_in(Renderer2D& r, int x, int y, int w, int h) const
{
    const float scale = static_cast<float>(w) / kWidth;
    r.set_clip(x, y, x + w, y + h);
    draw_at(r, static_cast<float>(x), static_cast<float>(y) - (kHeight * scale - static_cast<float>(h)) / 2, scale);
    r.clear_clip();
}

void CoursePicture::draw_at(Renderer2D& r, float x, float y, float scale) const
{
    if (movie_ && movie_->has_picture()) {
        movie_->draw_at(r, x, y, scale);
        return;
    }
    const u32 stills = by_night(course_, night_) ? kNightStills : kDayStills;
    if (const Texture* t = r.texture({stills, 0, static_cast<u32>(picture_of(course_)), 0}, true)) r.draw_scaled(*t, x, y, scale * static_cast<float>(t->width), scale * static_cast<float>(t->height));
}

} // namespace txrd2r
