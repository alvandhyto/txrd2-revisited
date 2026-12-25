// The picture of a course behind the course selection (page 11) and TEST RUN (page 42): its movie, going round, and the
// still while the movie isn't there yet (docs/specs/frontend.md §21.4).
#pragma once

#include "base/bytes.hpp"

#include <memory>

namespace txrd2r {

class MoviePlayer;
class Renderer2D;
struct GameContext;

class CoursePicture {
public:
    static constexpr int kCourses = 19, kLongCourses = 11;

    CoursePicture();
    ~CoursePicture();
    CoursePicture(const CoursePicture&) = delete;
    CoursePicture& operator=(const CoursePicture&) = delete;

    // Once a frame while a course is shown. Only the long courses have pictures by night.
    void tick(GameContext& ctx, int course, bool night);
    void hide();
    void draw(Renderer2D& r) const;
    // The middle of the same picture in a smaller frame, as wide as the frame.
    void draw_in(Renderer2D& r, int x, int y, int w, int h) const;

private:
    void draw_at(Renderer2D& r, float x, float y, float scale) const;

    std::unique_ptr<MoviePlayer> movie_;
    u32 entry_ = 0;
    int rest_ = 0, course_ = 0;
    bool night_ = false;
};

} // namespace txrd2r
