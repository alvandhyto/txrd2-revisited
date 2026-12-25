#include "game/hud_sample.hpp"

#include "formats/car_db.hpp"
#include "formats/text.hpp"
#include "game/car_record.hpp"
#include "game/modes.hpp"
#include "render/renderer2d.hpp"

namespace txrd2r {

std::unique_ptr<HudSample> HudSample::load(GameContext& ctx, std::string* error)
{
    constexpr int kCar = 78, kCourse = 1, kAgainstTheClock = 2; // a car with a turbo, a course with a map, the race with most on the screen
    const auto db = CarDatabase::load(ctx.vfs, error);
    const CarSpec* const car = db ? db->car(kCar) : nullptr;
    if (!car) return nullptr;
    const std::vector<u8> record = new_car_record(*db, kCar);
    RaceHud::Setup setup;
    setup.car = car;
    setup.car_id = kCar;
    setup.record = &record;
    setup.kind = kAgainstTheClock;
    setup.course_bar = setup.sample = true;
    setup.metric = ctx.metric();
    auto hud = RaceHud::load(ctx.vfs, setup, error);
    if (!hud) return nullptr;
    RaceTally tally;
    tally.time = 83456;
    tally.time_limit = 150000;
    RaceHud::Values now;
    now.kmh = 120;
    now.rpm = 4500;
    now.gear = 3;
    now.share = 0.4f;
    now.brake_fade = now.tyre_wear = 0.5f;
    for (int i = 0; i < 60; ++i) hud->frame(now, true, &tally); // the needles take a while

    std::optional<CourseGuide> guide;
    if (ctx.exe) guide = CourseGuide::load(ctx.vfs, *ctx.exe, kCourse, error);
    if (guide) guide->frame(3200, ctx.metric());
    return std::unique_ptr<HudSample>(new HudSample(std::move(*hud), std::move(guide), TextRenderer(ctx.vfs, ctx.renderer, kRaceTextEntry)));
}

void HudSample::draw(Renderer2D& r)
{
    r.put(Renderer2D::Place::Middle);
    hud_.draw(r, text_);
    if (guide_ && !guide_->course().empty()) {
        Vec3 at = guide_->course().front()[0]; // of the map, on which 1 is 100 m
        for (float& v : at) v *= 100;
        guide_->draw(r, {{at, {0, 0, 1}}});
    }
    r.put(Renderer2D::Place::Screen);
}

} // namespace txrd2r
