// CAR_RUN: the cars on a course: a run by oneself, as TEST RUN starts it, a race of the Conquest, alone or against a rival, or one
// against another player over a network (docs/dev/ONLINE.md)
// (docs/dev/APP.md "Driving").
#include "audio/car_sound_player.hpp"
#include "audio/engine_player.hpp"
#include "audio/menu_sound.hpp"
#include "audio/music_player.hpp"
#include "base/log.hpp"
#include "disc/exe_image.hpp"
#include "formats/car_db.hpp"
#include "formats/course.hpp"
#include "formats/post_course.hpp"
#include "formats/rival_course.hpp"
#include "game/car_hearing.hpp"
#include "game/car_flames.hpp"
#include "game/car_lamps.hpp"
#include "game/car_record.hpp"
#include "game/car_setup.hpp"
#include "game/course_cars.hpp"
#include "game/course_echo.hpp"
#include "game/course_ground.hpp"
#include "game/course_guide.hpp"
#include "game/course_line.hpp"
#include "game/course_walls.hpp"
#include "game/driving_controls.hpp"
#include "game/engine_sound.hpp"
#include "game/front_end.hpp"
#include "game/modes.hpp"
#include "game/pause_menu.hpp"
#include "game/photo_mode.hpp"
#include "game/race_camera.hpp"
#include "game/race_car.hpp"
#include "game/race_hud.hpp"
#include "game/race_music.hpp"
#include "game/race_results.hpp"
#include "game/race_rules.hpp"
#include "game/race_session.hpp"
#include "game/race_sight.hpp"
#include "game/rival_driver.hpp"
#include "game/system_config.hpp"
#include "game/pad_shaking.hpp"
#include "game/tyre_effects.hpp"
#include "game/versus_lobby.hpp"
#include "game/versus_race.hpp"
#include "game/wall_fit.hpp"
#include "menu/text_draw.hpp"
#include "render/car_scene.hpp"
#include "render/course_scene.hpp"
#include "render/gpu_car.hpp"
#include "render/gpu_course.hpp"
#include "render/renderer2d.hpp"
#include "save/system_data.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace txrd2r {

namespace {

using Axes = std::array<std::array<float, 3>, 3>; // rows: where x, y and z go

constexpr float kCastor = 6 * 3.14159265f / 180; // of the front wheels (0x13BDE0)
constexpr std::size_t kCoursePictSwitch = 1, kCourseGuideSwitch = 2, kCourseBarSwitch = 3, kMeterSwitch = 4, kCautionBarSwitch = 5, kMirrorSwitch = 6; // rows of GAME CONFIG
constexpr std::size_t kVibrationSwitch = 0;       // another
constexpr float kMirrorX = 192, kMirrorY = 72, kMirrorWidth = 256; // on the screen; a quarter as high (0x18FB20)
constexpr int kFirstLot = 19, kGoalKind = 2, kNoGoalKind = 9; // of TEST RUN's courses and races (0x34E5D0)
constexpr int kClockKind = 2;                    // the last of the original's own for two players
constexpr int kCornerKind = 1;                   // of the races for points in the bends
constexpr int kWantedKind = 6;                   // and with points of its own for each
constexpr int kPostsCourse = 8;                  // the row of the lot with the posts
constexpr std::size_t kMudflaps = 0x34;          // of a car's record
constexpr int kRetired = 3, kAgain = 5;          // how a race ended: given up, by RETIRE or by RETRY
constexpr float kCatchUp = 0.85f, kLeap = 8;    // a frame's share of a wrong guess that stays in sight; m, more than that jumps
constexpr std::size_t kRemembered = 6;          // ticks, for the photo mode's longest exposure
constexpr int kRaceTyres = 5;                    // the compound a tuned car races on (0x3285D0)
// Whether a corner lies wholly between two gates (docs/formats/course.md §9.7).
bool between(const CourseCorner& c, const CoursePlace& a, const CoursePlace& b)
{
    const auto at = [](const CoursePlace& p) { return std::pair{p.area, p.segment}; };
    return std::min(at(c.start), at(c.end)) >= std::min(at(a), at(b)) && std::max(at(c.start), at(c.end)) <= std::max(at(a), at(b));
}

int table_row(int number)
{
    for (int row = 0; row < kCourseCount; ++row)
        if (course_number(row) == number) return row;
    return 0;
}

std::array<float, 3> plain(const physics::Vec3& v) { return {v.x.v, v.y.v, v.z.v}; }
Axes axes_of(const physics::Mat4& m) { return {plain(m.row(0)), plain(m.row(1)), plain(m.row(2))}; }

std::array<float, 3> along(const std::array<float, 3>& v, const Axes& m)
{
    std::array<float, 3> out{};
    for (std::size_t i = 0; i < 3; ++i) out[i] = v[0] * m[0][i] + v[1] * m[1][i] + v[2] * m[2][i];
    return out;
}
Axes then(const Axes& first, const Axes& second) { return {along(first[0], second), along(first[1], second), along(first[2], second)}; }

Axes about_z(float angle)
{
    const float c = std::cos(angle), s = std::sin(angle);
    return {{{c, s, 0}, {-s, c, 0}, {0, 0, 1}}};
}
Axes about_y(float angle)
{
    const float c = std::cos(angle), s = std::sin(angle);
    return {{{c, 0, -s}, {0, 1, 0}, {s, 0, c}}};
}

// The light on the road under a car's wheels
std::array<float, 3> road_light(const CarFooting& footing)
{
    std::array<float, 3> road{};
    for (std::size_t i = 0; i < 4; ++i)
        for (std::size_t k = 0; k < 3; ++k) road[k] += 0.25f * plain(footing.tracker[i].colour)[k];
    return road;
}

// Where the pieces of the car stand. (0x13BDE0)
std::array<PartPlace, kCarParts> places_of(const physics::Car& car, const CarFooting& footing, const CourseAtmosphere& air, bool night, int weather)
{
    std::array<PartPlace, kCarParts> parts;
    const Axes body = axes_of(car.frame);
    const auto origin = plain(car.frame.row(3));
    parts[kBodyPart] = {body, origin};
    for (std::size_t i = 0; i < 4; ++i) {
        const physics::Wheel& w = car.wheel[i];
        const physics::WheelPlace& p = car.spec.wheel[i];
        const bool front = i < 2;
        physics::Mat4 camber = physics::identity();
        physics::set_turn(camber, w.camber_turn);
        Axes hub = then(axes_of(camber), about_y(w.toe.v + (front ? car.steer_mean.v : 0)));
        if (front) hub = then(hub, about_z(kCastor));
        hub = then(hub, body);
        std::array<float, 3> at = along({p.hub.x.v, p.hub.y.v + w.travel.v, p.hub.z.v}, body);
        for (std::size_t k = 0; k < 3; ++k) at[k] += origin[k];
        parts[kWheelPart + i] = {then(about_z(w.angle.v), hub), at};
        parts[kCaliperPart + i] = {hub, at};
    }
    std::array<std::array<float, 3>, 4> ground;
    for (std::size_t i = 0; i < 4; ++i) ground[i] = plain(footing.tracker[i].place);
    const auto shadows = shadow_places(parts[kBodyPart], ground, air.to_sun());
    parts[kShadowPart] = shadows[0];
    parts[kSunShadowPart] = shadows[1];
    parts[kShadowPart].strength = parts[kSunShadowPart].strength = shadow_strength(road_light(footing), night, weather);
    parts[kSunShadowPart].shown = !night;
    return parts;
}

// What the tyres do to the road, for what they throw up. (0x374640)
std::array<TyreEffects::Tyre, 4> tyres_of(const physics::Car& car, const CarFooting& footing)
{
    std::array<TyreEffects::Tyre, 4> tyres;
    for (std::size_t i = 0; i < 4; ++i) {
        const RoadTracker& under = footing.tracker[i];
        tyres[i] = {car.wheel[i].grounded, under.surface, car.slide_speed(i).v, car.wheel[i].spin.v, plain(under.place), car.wheel[i].gap.v};
    }
    return tyres;
}

// The light on the car: as the road under its wheels is lit. (0x13AF20)
CarLight light_on(const CourseAtmosphere& air, bool night, const CarFooting& footing)
{
    return light_over(air, night, road_light(footing));
}

// The kind of tyre under a compound of its own, by the weather: tarmac, wet or snow. On row 11 it stays the first. (0x3285E0)
void choose_tyres(std::vector<u8>& record, int row, int weather)
{
    constexpr std::array<u8, 6> kKinds{1, 2, 3, 0, 2, 3};
    const u8 kind = row != 11 && weather >= 0 && weather < 6 ? kKinds[static_cast<std::size_t>(weather)] : u8{0};
    for (const std::size_t axle : {0x29, 0x2D})
        if (record[axle + 1] != 0) record[axle] = kind;
}

// What the headlights of `other` add to the light on a car at night: the third light. (0x13B0FC)
void light_from(CarLight& light, const physics::Car& car, const RaceCar& other, const std::vector<u8>& record)
{
    constexpr std::array<std::array<float, 3>, 4> kColours{{{1, 0.86f, 0.76f}, {0.78f, 0.74f, 0.54f}, {0.51f, 0.59f, 0.66f}, {1, 1, 1}}};
    constexpr std::array<float, 4> kLevels{0.7f, 0.8f, 0.9f, 1.0f};
    if ((other.lit & (RaceCar::kHeadLit | RaceCar::kHighLit)) == 0) return;
    const auto from = plain(other.car->frame.row(3)), at = plain(car.frame.row(3)), ahead = plain(other.car->frame.row(0));
    std::array<float, 3> way{at[0] - from[0], at[1] - from[1], at[2] - from[2]};
    const float far = std::hypot(way[0], way[1], way[2]);
    if (!(far > 0)) return;
    float facing = 0;
    for (std::size_t k = 0; k < 3; ++k) {
        way[k] /= far;
        facing += way[k] * ahead[k];
    }
    if (!(facing > 0)) return;
    const std::size_t level = std::min<std::size_t>(record[0x3D], 3), tint = level == 0 ? 0 : std::min<std::size_t>(record[0x3E] + 1u, 3);
    const float share = facing * facing * facing / std::max(1.0f, far / 5) * kLevels[level] * ((other.lit & RaceCar::kHighLit) != 0 ? 1.2f : 1.0f);
    for (std::size_t k = 0; k < 3; ++k) {
        light.to[2][k] = -way[k];
        light.colour[2][k] = kColours[tint][k] * share;
    }
}

// What the meters show of a car. (0x1DBB80)
RaceHud::Values on_meters(const RaceCar& racer, const DrivingControls& c)
{
    const physics::Car& car = *racer.car;
    RaceHud::Values v;
    v.kmh = car.speed.v * 3.6f;
    v.rpm = car.rpm_mean.v;
    v.boost = car.boost.v;
    v.gear = car.gear;
    v.throttle = c.throttle.v;
    v.side_brake = c.side_brake.v;
    v.brake_fade = car.brake_fade_now.v / 100;
    for (const physics::Wheel& w : car.wheel) v.tyre_wear += w.wear.v / 4;
    v.touched_wall = racer.touched_wall;
    return v;
}

class CarRunMode final : public Mode {
public:
    void enter(GameContext& ctx) override
    {
        if (!load(ctx, &trouble_)) {
            TXRD2R_LOG_ERROR("run: %s", trouble_.c_str());
            run_.reset();
        }
    }
    void tick(GameContext& ctx) override
    {
        if (ctx.system_data) ctx.system_data->state().count_frame(); // 0x1DACC0
        step(ctx);
        before_ = std::exchange(now_, run_ ? std::optional(sight(ctx)) : std::nullopt);
        if (now_ && ctx.extras && (past_.empty() || past_.front().moment != now_->moment)) {
            past_.push_front(*now_);
            if (past_.size() > kRemembered) past_.pop_back();
        }
    }
    void step(GameContext& ctx)
    {
        if (!run_) {
            if (ctx.pad.just_pressed(kPadStart) || ctx.pad.just_pressed(kPadCross)) modes().request(ModeId::HomeMenu);
            return;
        }
        if (photo_) {
            if (!photo_->frame(ctx)) photo_.reset();
            hud_->paused_frame();
            return;
        }
        const MenuCode code = menu_input_.next(ctx.pad);
        if (versus_) return tick_versus(ctx, code);
        if (pause_->paused()) {
            const auto event = pause_->frame(code);
            if (event == PauseMenu::Event::Retired) end_race(RaceResult{kRetired, 2});
            if (event == PauseMenu::Event::Again) end_race(RaceResult{kAgain, 2});
            if (event == PauseMenu::Event::Photo) take_photos(ctx);
            if (!pause_->paused()) pause_music(ctx, false);
            hud_->paused_frame();
            set_place_volume(ctx);
            return;
        }
        if (results_) {
            if (!results_->frame(code)) return;
            if (results_->choice() == RaceResults::Choice::Retry) start_over(ctx);
            else if (auto next = next_race(*race_)) go_on(ctx, std::move(*next));
            else modes().request(ModeId::HomeMenu);
            return;
        }
        if (over_ > RaceReferee::kAfterwards) {
            hush();
            end_music(ctx);
            if (again_) start_over(ctx);
            else if (!show_results(ctx)) modes().request(ModeId::HomeMenu);
            return;
        }
        // After the end the car brakes by itself (0x1BC6C0).
        const DrivingControls c = over_ > 0 ? run_->me.driver->after_goal(run_->me.racer)
                                            : input_.frame(ctx.pad, ctx.config ? ctx.config->players[0] : controls_, run_->me.car);
        const bool started = hud_->race_started(), racing = started && over_ == 0;
        std::optional<DrivingControls> theirs;
        if (Driven* rival = run_->rival.get()) // it sees the cars as the last contacts left them (race_place.md §1)
            theirs = over_ > 0 ? rival->driver->after_goal(rival->racer)
                     : started ? rival->driver->drive(rival->racer, &run_->me.racer)
                               : rival->driver->before_start(rival->racer);
        if (over_ > 0) ++over_;
        if (c.has(DrivingControls::kPause) && racing && !pause_->shown()) {
            pause_->open(ctx.config ? *ctx.config : own_config_);
            pause_->frame(MenuCode::None);
            hush();
            pause_music(ctx, true);
            return;
        }
        pause_->frame(MenuCode::None); // it closes over the running race
        const auto go = [&](Driven& d, const DrivingControls& controls) {
            drive(d.car, controls);
            d.on->step();
            run_->way->follow(d.racer);
            d.racer.obey(controls, ctx.test_run.night, ctx.test_run.weather);
        };
        go(run_->me, c);
        if (theirs) go(*run_->rival, *theirs);
        run_->field.contacts();
        for (Driven* d : run_->cars()) d->racer.feel_touches();
        tell(ctx, c);
        for (Driven* d : run_->cars()) d->car.held = !hud_->race_started();
        if (racing)
            if (const auto result = run_->referee->judge()) end_race(*result);
    }

    // What the player sees and hears of the frame the cars have just driven.
    void tell(GameContext& ctx, const DrivingControls& c)
    {
        ++moment_;
        const bool started = hud_->race_started();
        for (Driven* d : run_->cars()) {
            d->lamps->frame(d->racer.lit);
            d->flames.frame(d->car.gauge_paid, d->car.gauge_gain.v);
            d->thrown.frame(tyres_of(d->car, d->on->footing), {table_row(ctx.test_run.course), ctx.test_run.weather, d->record[kMudflaps] != 0, false,
                                                                          static_cast<float>(ctx.renderer.graphics().smoke) / 100});
        }
        if (started && over_ == 0) {
            const auto& under = run_->me.on->footing.tracker;
            const u8 shake = run_->shaking.frame(run_->me.racer, {under[0].surface, under[1].surface, under[2].surface, under[3].surface});
            if (!ctx.config || ctx.config->game_switches[kVibrationSwitch] != 0) ctx.shake = shake;
        }
        const CoursePlace beside = run_->me.on->footing.tracker[4].line;
        const bool back = c.has(DrivingControls::kBackView);
        if (back != run_->camera->looking_back())
            run_->camera->look_back(back, beside);
        else if (c.has(DrivingControls::kViewChange) && !back) // 0x131FA0
            run_->camera->set_view(run_->camera->view() == RaceCamera::View::Driver ? RaceCamera::View::Behind : RaceCamera::View::Driver, beside);
        else
            run_->camera->frame();
        RaceHud::Values now = on_meters(run_->me.racer, c);
        if (run_->rival) {
            now.gap = own_ == 0 ? run_->referee->gap().v : -run_->referee->gap().v;
            now.rival_life = run_->referee->tally(1 - own_).life;
            now.rival_score = run_->referee->tally(1 - own_).score;
            now.rival_touched_wall = run_->rival->racer.touched_wall;
            now.left = run_->left(run_->me);
            now.rival_left = run_->left(*run_->rival);
            now.rival_share = run_->share(*run_->rival);
        }
        now.share = run_->share(run_->me);
        now.looks_back = back;
        now.wrong_way = run_->me.racer.wrong_way && started && over_ == 0;
        if (now.wrong_way) {
            run_->corners.forget();
        } else {
            const CarPlace& at = run_->me.racer.place;
            now.corners = run_->corners.look(corner_place(at.number, at.share), now.kmh, run_->corners_up != run_->me.racer.wrong_way);
        }
        if (guide_) guide_->frame(run_->left(run_->me), ctx.metric());
        const auto beep = hud_->frame(now, run_->camera->view() == RaceCamera::View::Driver, &run_->referee->tally(own_));
        if (beep != Countdown::Beep::None) play_system_sound(beep == Countdown::Beep::Go ? 2 : 1);
        sound_cars(sound_port(ctx.config ? ctx.config->se_volume : 15));
    }
    TouchUse touch_use() const override
    {
        if (photo_) return photo_->touch_use();
        if (!run_ || !pause_ || pause_->paused() || results_) return TouchUse::Menu;
        return run_->me.car.automatic ? TouchUse::Drive : TouchUse::DriveManual;
    }
    void draw(GameContext& ctx) override
    {
        Renderer2D& r = ctx.renderer;
        if (!run_) {
            r.debug_text(40, 200, trouble_, {255, 255, 255, 255});
            return;
        }
        if (results_) {
            results_->draw(r, *text_);
            return;
        }
        if (photo_) return photo_->draw(r, *text_);
        r.put(Renderer2D::Place::Middle);
        const auto [w, h] = r.picture_size(kScreenWidth * r.times_wide(), kScreenHeight);
        if (!now_) return;
        const RaceSight seen = before_ ? part_way(*before_, *now_, ctx.between) : *now_;
        const float ago = before_ && before_->moment != now_->moment ? 1 - ctx.between : 0; // all stands still in a pause
        const CourseCamera camera = seen.camera.widened(r.times_wide());
        const bool shown = run_->camera->view() == RaceCamera::View::Behind;
        const bool mirror = with_mirror_ && !shown && !run_->camera->looking_back() && !r.hidden(HudPiece::Mirror);
        const auto [mirror_x, mirror_y, mirror_w, mirror_h] = r.moved(HudPiece::Mirror, kMirrorX, kMirrorY, kMirrorWidth, kMirrorWidth / 4);
        const std::vector<Drawn> drawn = cars_drawn(seen, shown);
        gpu_course_->point_at(run_->referee->tally(own_).shown_gate);
        const CarReflection reflection = reflection_on(drawn, seen, seen.camera);
        for (const Drawn& d : drawn) d.car->gpu->cast_shadow(d.parts, ctx.test_run.weather != 0);
        turn_to(camera, drawn, ago);
        const auto beam = run_->me.lamps->beam(seen.cars.front().parts[kBodyPart]); // only the first car's (0x13AA30)
        gpu_course_->covered = mirror ? std::array{r.margin() + mirror_x, mirror_y, mirror_w, mirror_h} : std::array<float, 4>{};
        if (SDL_GPUTexture* t = gpu_course_->draw(camera, w, h, cars_from(camera, drawn, reflection), beam ? &*beam : nullptr))
            if (const Texture* tex = r.wrap_gpu_texture("course", t, w, h)) r.cover(*tex);
        if (mirror) { // under its frame (0x18DE80)
            const u32 across = r.picture_size(mirror_w, mirror_h)[0];
            const CourseCamera back = mirror_of(seen.camera);
            turn_to(back, drawn, ago);
            r.put(Renderer2D::Place::Middle, HudPiece::Mirror);
            if (SDL_GPUTexture* t = gpu_course_->draw_mirror(back, across, cars_from(back, drawn, reflection)))
                if (const Texture* tex = r.wrap_gpu_texture("mirror", t, across, across / 4))
                    r.draw_scaled(*tex, kMirrorX, kMirrorY, kMirrorWidth, kMirrorWidth / 4);
            r.put(Renderer2D::Place::Middle);
        }
        hud_->draw(r, *text_, pause_->paused());
        if (guide_) {
            std::vector<CourseGuide::Car> on_map;
            for (const RaceSight::Car& c : seen.cars) on_map.push_back({c.parts[kBodyPart].at, c.parts[kBodyPart].axes[2]});
            guide_->draw(r, on_map);
        }
        if (versus_) draw_other(ctx);
        pause_->draw(r, *text_);
        if (hud_->darkness() > 0) r.cover(Rgba{0, 0, 0, static_cast<u8>(std::lround(255 * hud_->darkness()))});
        if (versus_) draw_waiting(ctx);
    }

private:
    // A car on its way. It stays where it is made: its parts hold on to each other.
    struct Driven {
        Driven() = default;
        Driven(const Driven&) = delete;
        Driven& operator=(const Driven&) = delete;
        std::vector<u8> record;
        const CarSpec* spec = nullptr; // only while the race is loaded
        Vec3 size{};                   // its length, height and width, m
        physics::Car car;
        physics::BodyOutline outline; // what walls stop, as the port has it
        std::optional<CourseCar> on; // once the car is set up
        RaceCar racer;
        std::optional<CarLamps> lamps;
        CarFlames flames;
        TyreEffects thrown;
        std::optional<RivalDriver> driver; // the player's only takes over once the race is over
        std::optional<CarScene> model;     // the glows of its lamps turn to the camera
        std::unique_ptr<GpuCarRenderer> gpu;
        std::unique_ptr<EnginePlayer> engine; // null without sound
        std::unique_ptr<CarSoundPlayer> sounds;
        std::array<float, 3> beside{}; // how far from its place it is shown, while a wrong guess is made good (dev/ONLINE.md)

        LampLevels lit() const
        {
            LampLevels levels = lamps->levels();
            flames.light(levels);
            return levels;
        }
        void hush()
        {
            if (engine) engine->stop();
            if (sounds) sounds->stop();
        }
        CarEcho echo;
    };
    struct Run {
        Run(std::vector<RoadArea> road, DrivingLine way) : ground(std::move(road)), line(std::move(way)) {}
        CourseGround ground;
        CourseLine line;
        Driven me;
        std::unique_ptr<Driven> rival; // of the races against one
        CourseCars field;
        std::optional<RivalCourse> known; // the rival's idea of the course
        std::optional<RaceCamera> camera;
        std::optional<RaceLine> way;
        std::optional<RaceReferee> referee;
        CornersAhead corners;
        PadShaking shaking;
        bool corners_up = true; // the way their list counts

        std::vector<Driven*> cars() { return rival ? std::vector<Driven*>{&me, rival.get()} : std::vector<Driven*>{&me}; }
        // Of the way from the start to the goal, 0 to 1. (0x1DBC84)
        float share(const Driven& d) const { return std::clamp((physics::Real(std::fabs(d.racer.place.gone.v)) / way->length()).v, 0.0f, 1.0f); }
        // To the goal, m. (0x1DBCE0)
        float left(const Driven& d) const { return std::max(0.0f, way->length().v - std::fabs(d.racer.place.gone.v)); }
    };

    // A car of a picture
    struct Drawn {
        Driven* car;
        const std::array<PartPlace, kCarParts>& parts;
        const CarLight& light;
    };
    std::vector<Drawn> cars_drawn(const RaceSight& seen, bool own) const
    {
        std::vector<Drawn> drawn;
        const std::vector<Driven*> cars = run_->cars();
        for (std::size_t i = 0; i < cars.size(); ++i)
            if (cars[i] != &run_->me || own) drawn.push_back({cars[i], seen.cars[i].parts, seen.cars[i].light});
        return drawn;
    }
    CarReflection reflection_on(const std::vector<Drawn>& drawn, const RaceSight& seen, const CourseCamera& camera)
    {
        CarReflection reflection{nullptr, air_.reflected, air_.shine, air_.shine_power()};
        if (!drawn.empty()) reflection.picture = gpu_course_->draw_reflection(reflection_at(seen.centre, camera));
        return reflection;
    }
    // The glows of the lamps and what the tyres throw up turn to the camera; what they were made for is drawn before they turn again.
    void turn_to(const CourseCamera& to, const std::vector<Drawn>& drawn, float ago)
    {
        for (const Drawn& d : drawn) {
            const GlowView from = glow_view(to, d.parts[kBodyPart], air_.fog[CourseAtmosphere::MainView].draw_distance);
            const bool glows = place_road_glows(*d.car->model, from), flames = place_flames(*d.car->model, d.car->flames.squares(), from);
            if (glows || flames) d.car->gpu->set_glows(*d.car->model);
        }
        std::vector<const TyreEffects*> thrown;
        for (const Driven* d : run_->cars()) thrown.push_back(&d->thrown);
        gpu_course_->set_effects(effects_seen(thrown, to, ago));
    }
    static GpuCourseRenderer::Cars cars_from(const CourseCamera& from, const std::vector<Drawn>& drawn, const CarReflection& reflection)
    {
        return [&](SDL_GPUCommandBuffer* cmd, SDL_GPURenderPass* pass) {
            for (const Drawn& d : drawn) d.car->gpu->draw_on_road(cmd, pass, from, d.parts, d.light, d.car->lit(), reflection);
        };
    }

    // The photo mode's (dev/PHOTO.md): the moment of the pause and the ticks before it.
    RaceSight sight_ago(float ago) const
    {
        const auto back = std::min(static_cast<std::size_t>(std::max(ago, 0.0f)), past_.size() - 1);
        if (back + 1 >= past_.size()) return past_[back];
        return part_way(past_[back + 1], past_[back], 1 - (ago - static_cast<float>(back)));
    }
    std::optional<float> height_under(const Vec3& place) const
    {
        const auto exact = [](const Vec3& v) { return physics::Vec3{physics::Real(v[0]), physics::Real(v[1]), physics::Real(v[2])}; };
        RoadTracker under = run_->me.on->footing.tracker[4];
        physics::Vec3 at = exact(place);
        run_->ground.find_block(under, at);
        if (run_->ground.settle(at, under, nullptr, nullptr) >= 0) return at.y.v;
        return std::nullopt;
    }
    void take_photos(GameContext& ctx)
    {
        PhotoScene scene;
        scene.cars = static_cast<int>(run_->cars().size());
        scene.car = [this](int which, float ago) {
            const auto i = static_cast<std::size_t>(which);
            const PartPlace body = sight_ago(ago).cars[i].parts[kBodyPart];
            const Driven& d = *run_->cars()[i];
            Vec3 at = body.at; // as high as the wheels' middles
            for (std::size_t k = 0; k < 3; ++k) at[k] += body.axes[1][k] * d.car.spec.wheel[3].at.y.v;
            return PhotoScene::Car{at, body.axes, d.size};
        };
        scene.ground = [this](const Vec3& place) { return height_under(place); };
        scene.draw = [this, dull = ctx.test_run.weather != 0](const CourseCamera& camera, float ago, bool fresh, u32 w, u32 h) {
            const RaceSight seen = sight_ago(ago);
            const std::vector<Drawn> drawn = cars_drawn(seen, true);
            if (fresh) {
                reflected_ = reflection_on(drawn, seen, camera);
                for (const Drawn& d : drawn) d.car->gpu->cast_shadow(d.parts, dull);
            }
            turn_to(camera, drawn, std::min(ago, 1.0f));
            const auto beam = run_->me.lamps->beam(seen.cars.front().parts[kBodyPart]);
            gpu_course_->covered = {};
            return gpu_course_->draw(camera, w, h, cars_from(camera, drawn, reflected_), beam ? &*beam : nullptr);
        };
        photo_ = PhotoMode::open(ctx, std::move(scene));
        if (!photo_) TXRD2R_LOG_ERROR("run: no photo mode on this graphics card");
    }

    // The cars and the camera as the last tick left them.
    RaceSight sight(const GameContext& ctx) const
    {
        const bool night = ctx.test_run.night;
        RaceSight s;
        s.moment = moment_;
        s.camera = run_->camera->camera();
        s.view = 2 * static_cast<int>(run_->camera->view()) + (run_->camera->looking_back() ? 1 : 0);
        s.centre = plain(run_->me.car.body.origin);
        const std::vector<Driven*> cars = run_->cars();
        for (const Driven* d : cars) {
            s.cars.push_back({places_of(d->car, d->on->footing, air_, night, ctx.test_run.weather), light_on(air_, night, d->on->footing)});
            RaceSight::Car& c = s.cars.back();
            for (PartPlace& part : c.parts)
                for (std::size_t k = 0; k < 3; ++k) part.at[k] += d->beside[k];
            if (night)
                for (const Driven* other : cars)
                    if (other != d) light_from(c.light, d->car, other->racer, other->record);
        }
        return s;
    }

    // Against another player
    struct Versus {
        std::optional<VersusRace> race;
        std::optional<net::Rollback> rollback; // once both are there
        BattleMode mode{};
        bool gives_up = false;
        u16 late_presses = 0, late_gamepad = 0; // buttons of the frames that waited
        int waited = 0, alone = 0; // frames: for the other's inputs, and since the other left the race
    };

    void tick_versus(GameContext& ctx, MenuCode code)
    {
        constexpr int kPatience = 60, kGoodbye = 120; // frames
        constexpr int kSlowLine = 70;                  // ms there and back, from which a second frame of delay hides more than it costs
        Versus& v = *versus_;
        VersusLobby& lobby = *ctx.versus;
        if (!v.rollback) {
            if (!lobby.link().connected() || ctx.pad.just_pressed(kPadStart)) return leave_versus(ctx, true);
            if (!lobby.both_loaded()) return;
            v.rollback.emplace(*v.race, own_, lobby.link().ping() >= kSlowLine ? 2 : 1);
            TXRD2R_LOG_INFO("versus: race %d, %d ms", lobby.race(), lobby.link().ping());
        }
        for (const net::Bytes& packet : lobby.take_race()) v.rollback->take(packet);

        if (pause_->paused()) { // the race goes on under it
            if (pause_->frame(code) == PauseMenu::Event::Retired) v.gives_up = true;
            set_place_volume(ctx);
        } else {
            pause_->frame(MenuCode::None);
        }
        const auto place = [&] { return plain(run_->rival->car.frame.row(3)); };
        const auto shown = place();
        const bool goes_on = v.rollback->ready();
        for (std::size_t k = 0; k < 3; ++k) run_->rival->beside[k] += shown[k] - place()[k];
        if (over_ == 0 && v.race->result() && v.race->ended_at() < v.rollback->known()) end_versus(*v.race->result());

        PadState pad = ctx.pad;
        pad.pressed |= std::exchange(v.late_presses, u16{0});
        pad.gamepad_pressed |= std::exchange(v.late_gamepad, u16{0});
        if (goes_on) {
            DrivingControls c = input_.frame(pad, ctx.config ? ctx.config->players[0] : controls_, run_->me.car);
            if (c.has(DrivingControls::kPause) && hud_->race_started() && over_ == 0 && !pause_->shown() && !v.gives_up) {
                pause_->open(ctx.config ? *ctx.config : own_config_);
                pause_->frame(MenuCode::None);
            }
            c.buttons = static_cast<u16>(c.buttons & ~DrivingControls::kPause);
            if (pause_->paused()) c = DrivingControls{}; // the buttons are the menu's
            v.rollback->advance(v.gives_up ? VersusRace::giving_up() : c.pack());
            for (float& k : run_->rival->beside) k = std::fabs(k) > kLeap ? 0 : k * kCatchUp;
            tell(ctx, c);
            v.waited = 0;
        } else {
            v.late_presses = pad.pressed;
            v.late_gamepad = pad.gamepad_pressed;
            ++v.waited;
            if (over_ > 0) tell(ctx, DrivingControls{}); // it fades out all the same
        }
        lobby.send_race(v.rollback->packet());
        if (over_ > 0) {
            if (++over_ > RaceReferee::kAfterwards) leave_versus(ctx, false);
            return;
        }
        v.alone = lobby.other_left_race() ? v.alone + 1 : 0;
        if (v.rollback->apart()) TXRD2R_LOG_ERROR("versus: the two games are no longer the same, frame %d", v.rollback->frame());
        if (v.rollback->apart() || !lobby.link().connected() || v.alone > kGoodbye || (v.waited > kPatience && v.gives_up)) leave_versus(ctx, true);
        // Without the other's word there's no pause menu; START leaves.
        else if (v.waited > kPatience && !pause_->shown() && ctx.pad.just_pressed(kPadStart)) leave_versus(ctx, true);
    }

    // It is decided, on both machines alike.
    void end_versus(const RaceResult& result)
    {
        over_ = 1;
        hud_->end(result.reason == VersusRace::kRetired ? RaceHud::End::GivenUp : RaceHud::End::Decided);
        TXRD2R_LOG_INFO("versus: race over, reason %d, winner %d, frame %d, %d worked out again", result.reason, result.winner,
                        versus_->race->ended_at(), versus_->rollback->redone());
    }

    // Back to the room, with what came of the race.
    void leave_versus(GameContext& ctx, bool broken_off)
    {
        Versus& v = *versus_;
        VersusLobby& lobby = *ctx.versus;
        VersusOutcome o;
        o.mode = v.mode;
        o.broken_off = broken_off;
        if (!broken_off) {
            o.winner = v.race->result()->winner;
            o.reason = v.race->result()->reason;
            for (std::size_t i = 0; i < 2; ++i) {
                const RaceTally& t = run_->referee->tally(i);
                o.time[i] = t.time;
                o.score[i] = t.score;
                o.life[i] = t.life;
            }
        }
        hush();
        if (v.rollback) lobby.keep_telling(v.rollback->packet());
        lobby.end_race(o);
        if (ctx.music) {
            ctx.place_sounds->play(RaceMusic::kNone);
            const int place = o.winner == 3 ? 3 : o.winner == static_cast<int>(own_) + 1 ? 1 : 2;
            ctx.music->play(broken_off ? RaceMusic::kNone : RaceMusic::result(o.reason, place));
        }
        modes().request(ModeId::HomeMenu);
    }

    // Who the other is, over the panel's own figures, and the one that counts against them. The port's own.
    void draw_other(GameContext& ctx)
    {
        const std::string& name = ctx.versus->racer(1 - own_).name;
        const RaceTally& t = run_->referee->tally(1 - own_);
        std::string line = name;
        int y = 200; // under the panel's clock
        switch (versus_->mode.kind) {
        case 1:
        case 6: line += "  " + std::to_string(t.score); break;
        case 5:
            y = 160;
            line += "  SP " + std::to_string(std::max(t.life, 0) * 100 / kFullSpirit) + "%";
            break;
        case 2: {
            const float gap = run_->left(*run_->rival) - run_->left(run_->me);
            char text[24];
            std::snprintf(text, sizeof text, "  %+.0f %s", static_cast<double>(ctx.metric() ? gap : gap * 1.0936f), ctx.metric() ? "m" : "yd");
            line += text;
            y = 104;
            break;
        }
        default: return; // the panel tells it all
        }
        TextBox box;
        box.x0 = 320, box.y0 = y, box.x1 = 628, box.y1 = y + 16;
        box.align = 0x14; // at the right
        box.palette = 1;  // white
        ctx.renderer.put(Renderer2D::Place::Right, HudPiece::Race);
        text_->draw(box, ascii_to_glyphs(line));
        ctx.renderer.put(Renderer2D::Place::Middle);
    }
    void draw_waiting(GameContext& ctx)
    {
        constexpr int kSoon = 30; // frames
        const bool loading = !versus_->rollback;
        if (!loading && (versus_->waited < kSoon || over_ > 0)) return;
        TextBox box;
        box.x0 = 70, box.y0 = 210, box.x1 = 570, box.y1 = 234;
        box.align = 0x22; // in the middle
        box.palette = 1;
        text_->draw(box, ascii_to_glyphs("Waiting for " + ctx.versus->player(1 - own_).name + "..."));
    }

    // The menu after a race; a run by oneself has none (docs/specs/race_results.md).
    bool show_results(GameContext& ctx)
    {
        if (!race_ || !race_->report) return false;
        std::string why;
        const SaveState* save = ctx.system_data ? &ctx.system_data->state() : nullptr;
        results_ = RaceResults::load(ctx.vfs, *race_, table_row(race_->run.course), save ? save->day() : 1, save ? save->money() : 0, &why);
        if (!results_) TXRD2R_LOG_ERROR("run: %s (going on without the results)", why.c_str());
        return results_.has_value();
    }

    // RETRY: the same race once more, from its loading on. (0x1D8830)
    void start_over(GameContext& ctx)
    {
        *this = CarRunMode{};
        if (ctx.race) ctx.race->report.reset();
        enter(ctx);
        step(ctx); // its first frame, as ModeManager does; drawn without it, the meters would be empty and the picture bright
    }

    // The next race of a row, without the front end in between.
    void go_on(GameContext& ctx, RaceSession next)
    {
        ctx.race = std::make_shared<RaceSession>(std::move(next));
        ctx.test_run = ctx.race->run;
        const ModeId to = begin_race(ctx, *ctx.race);
        if (to == ModeId::CarRun) start_over(ctx);
        else modes().request(to);
    }

    // A run of the RECORD CHALLENGE: beside the best one, its points, and its place in the lists. (0x1B3140)
    void keep_record(const RaceResult& result)
    {
        const RaceTally& t = run_->referee->tally(0);
        const RecordChoice& choice = *race_->record;
        const auto parts = [](const std::vector<int>& of) {
            RecordList::Parts p;
            p.count = static_cast<int>(std::min(of.size(), p.values.size()));
            std::copy_n(of.begin(), p.count, p.values.begin());
            return p;
        };
        TimeAttackRun run;
        run.course = race_->run.course;
        run.direction = choice.way;
        run.condition = choice.category;
        run.kind = race_->kind;
        run.car = choice.car[8] | choice.car[9] << 8;
        run.weather = race_->run.weather;
        run.night = race_->run.night ? 1 : 0;
        run.time = t.time;
        run.times = parts(t.times);
        run.times.penalty_time = t.penalty_time;
        run.times.wall_hits = run.wall_hits = t.penalties;
        run.scores = parts(t.scores);
        const auto way = static_cast<std::size_t>(race_->run.course == RecordBook::kPark ? 0 : choice.way);
        run.goal_frames = race_->record_goals.goal_frames[way];
        run.goal_score = race_->record_goals.goal_scores[way];
        run.goal_points = race_->record_goals.goal_points;
        run.best_bend = t.best_section;
        run.times_bettered = t.bettered;
        race_->record_outcome.own = choice.by_time() ? run.times : run.scores;
        race_->record_outcome.points = 0;
        if (result.reason == RaceResult::Goal && records_) race_->record_outcome.points = RecordBook(*records_).finish(run);
    }

    // At the goal or by RETIRE. The car rolls on for another 90 frames (race_hud.md §6).
    void end_race(const RaceResult& result)
    {
        over_ = 1;
        again_ = result.reason == kAgain;
        const bool failed = race_ && race_->kind == kWantedKind && result.reason == RaceResult::Beaten;
        hud_->end(again_ ? RaceHud::End::Again : result.reason == kRetired ? RaceHud::End::GivenUp
                         : failed ? RaceHud::End::Failed : RaceHud::End::Decided);
        if (!race_) return;
        run_->referee->settle(result);
        const RaceTally& t = run_->referee->tally(0);
        RaceReport& r = race_->report.emplace();
        r.kind = race_->kind;
        if (race_->driver >= 0) {
            r.terms = race_->terms();
            r.driver = race_->driver;
            if (run_->rival) r.torque_lead = run_->me.car.spec.engine.torque - run_->rival->car.spec.engine.torque;
        }
        r.reason = result.reason;
        r.winner = result.winner;
        r.time = t.time;
        r.score = t.score;
        r.life = t.life;
        r.score_wanted = t.score_wanted;
        r.best_bend = t.best_section;
        r.mean_bend = t.mean_section;
        r.bends = t.sections;
        r.mean_kmh = t.mean_kmh;
        r.seconds = t.seconds;
        r.top_kmh = t.top_kmh;
        r.fast_hit = t.fast_hit;
        r.wall_hits = t.penalties;
        r.km = t.km;
        r.wall_mark = t.wall_mark;
        if (race_->record) keep_record(result);
        TXRD2R_LOG_INFO("run: race over, reason %d, winner %d, time %d, points %d", result.reason, result.winner, t.time, t.score);
    }

    // What every car sounds like now from where the camera is. (0x1DE350)
    void sound_cars(int port)
    {
        const bool from_driver = run_->camera->view() == RaceCamera::View::Driver;
        const CourseCamera& camera = run_->camera->camera();
        const Listener from{camera.eye, camera.forward, camera.up, last_eye_.value_or(camera.eye)};
        last_eye_ = camera.eye;
        if (std::exchange(heard_from_driver_, from_driver) != from_driver) {
            hush();
            return;
        }
        for (Driven* d : run_->cars()) {
            const auto& body = d->car.body;
            const Hearing heard = hear_car(from, {body.origin.x.v, body.origin.y.v, body.origin.z.v},
                                           {body.velocity.x.v, body.velocity.y.v, body.velocity.z.v});
            if (heard.volume == 0) {
                hush(*d);
                continue;
            }
            // The rival's engine has a single bank, the one from behind (0x1CC860).
            if (d->engine) {
                d->engine->hear(heard);
                sound_engine(*d, from_driver && d == &run_->me, port);
            }
            if (d->sounds) {
                d->sounds->hear(heard);
                d->sounds->frame(d->racer, from_driver, port);
            }
            set_echo(d->echo.frame(echoes_at(d->on->footing.tracker[4].line)));
        }
    }
    // Each car turns the one echo up and down by where it is itself. (0x1CE300)
    bool echoes_at(CoursePlace p) const
    {
        const int at = run_->line.number_of(p);
        return std::any_of(echo_stretches_.begin(), echo_stretches_.end(),
                           [&](const EchoStretch& s) { return run_->line.number_of(s.from) <= at && at <= run_->line.number_of(s.to); });
    }
    void set_echo(std::optional<int> level)
    {
        if (level && audio_) audio_->set_echo_level(*level);
    }
    void load_echo(GameContext& ctx, int row)
    {
        audio_ = ctx.audio;
        audio_->set_echo_room(nullptr);
        auto stretches = echo_stretches(*ctx.exe, row);
        if (stretches.empty()) return;
        std::string why = "LIBSD.IRX is missing";
        const auto room = ctx.sound_library ? Echo::Room::load(*ctx.sound_library, CarEcho::kRoom, &why) : std::nullopt;
        if (!room) {
            TXRD2R_LOG_ERROR("run: %s (continuing without an echo)", why.c_str());
            return;
        }
        audio_->set_echo_room(&*room);
        echo_stretches_ = std::move(stretches);
    }
    // The engine as it runs now. (0x1D3030)
    static void sound_engine(Driven& d, bool from_driver, int port)
    {
        const physics::Car& car = d.car;
        const bool shifting = car.shift_time.v > 0 && car.last_gear != 0;
        const float pedal = car.cutting || shifting ? 0 : car.gear == -1 ? car.in.reverse.v : car.in.throttle.v;
        d.engine->frame(car.rpm_mean.v, car.spec.engine.limit_rpm.v, pedal, from_driver, port);
    }
    // The music of the race and the sounds of the place under it, from before the countdown (race_sound.md §7).
    void start_music(GameContext& ctx, int row)
    {
        if (!ctx.music) return;
        std::string why;
        u32 seed = static_cast<u32>(ctx.frame);
        const auto chosen = RaceMusic::choose(*ctx.exe, row, ctx.test_run.weather, ctx.test_run.night, seed, &why, race_ ? race_->rival_kind : 0);
        if (!chosen) {
            TXRD2R_LOG_ERROR("run: %s (continuing without)", why.c_str());
            return;
        }
        music_ = *chosen;
        ctx.music->play(music_.race);
        ctx.place_sounds->play(music_.driving);
        set_place_volume(ctx);
    }
    void set_place_volume(GameContext& ctx)
    {
        constexpr std::size_t kWeightLevel = 0x28; // of a car's record
        if (ctx.music) ctx.place_sounds->set_gain(bgm_gain(static_cast<u8>(place_volume(ctx.config ? ctx.config->bgm_volume : 15, run_->me.record[kWeightLevel]))));
    }
    // The music waits; the place has other sounds in the menu, and either begins anew. (0x1DF1C0, 0x1DED70)
    void pause_music(GameContext& ctx, bool paused)
    {
        if (!ctx.music) return;
        ctx.music->pause(paused);
        ctx.place_sounds->play(RaceMusic::kNone);
        ctx.place_sounds->play(paused ? music_.paused : music_.driving);
    }
    // The race has faded out: from here on it's the music of the result. (0x1DEE70)
    void end_music(GameContext& ctx)
    {
        const bool told = race_ && race_->report;
        if (ctx.music) {
            ctx.place_sounds->play(RaceMusic::kNone);
            ctx.music->play(told ? RaceMusic::result(race_->report->reason, race_->report->winner) : RaceMusic::kNone);
        }
        if (told && !race_->record && RaceMusic::in_first_place(race_->purse, *race_->report)) play_system_sound(RaceMusic::kFirstPlaceSound);
    }
    void hush(Driven& d)
    {
        d.hush();
        set_echo(d.echo.stop());
    }
    void hush()
    {
        for (Driven* d : run_->cars()) hush(*d);
    }
    void load_sounds(GameContext& ctx, int weather)
    {
        std::optional<CarSounds> mine;
        for (Driven* d : run_->cars()) {
            std::string why;
            auto engine = EngineSound::load(*ctx.exe, engine_kind(*d->spec), engine_tune(*d->spec, d->record), &why);
            if (engine) d->engine = EnginePlayer::load(ctx.vfs, std::move(*engine), *ctx.audio, &why);
            if (!d->engine) TXRD2R_LOG_ERROR("run: %s (continuing without an engine's sound)", why.c_str());
            auto others = CarSounds::load(*ctx.exe, weather, &why, d == &run_->me);
            if (others && mine) others->share_bangs(*mine);
            if (others && !mine) mine = others;
            if (others) d->sounds = CarSoundPlayer::load(ctx.vfs, std::move(*others), weather, *ctx.audio, &why);
            if (!d->sounds) TXRD2R_LOG_ERROR("run: %s (continuing without a car's other sounds)", why.c_str());
        }
    }

    bool load(GameContext& ctx, std::string* error)
    {
        race_ = ctx.race;
        const TestRun& run = ctx.test_run;
        if (race_ && race_->versus) {
            if (!ctx.versus) return fail(error, "the other player is gone");
            own_ = ctx.versus->own();
            versus_ = std::make_unique<Versus>();
            versus_->mode = battle_mode(ctx.versus->race_settings().mode);
        }
        if (race_ && race_->record) read_record(ctx);
        if (!ctx.exe) return fail(error, "the disc's program is missing");
        gpu_course_ = GpuCourseRenderer::create(ctx.renderer.gpu_device(), ctx.renderer.graphics());
        if (!gpu_course_) return fail(error, "driving needs a graphics card with Vulkan or Metal");

        const int row = table_row(run.course), variant = course_variant(row, run.weather, run.night);
        const auto files = load_course_variant(*ctx.exe, row, variant, error);
        if (!files) return false;
        const auto road_file = ctx.vfs.load(static_cast<std::size_t>(files->road), error);
        const auto line_file = ctx.vfs.load(static_cast<std::size_t>(files->line), error);
        if (!road_file || !line_file) return false;
        auto road = decode_road(*road_file, error);
        auto line = decode_driving_line(*line_file, error);
        if (!road || !line) return false;

        const auto db = CarDatabase::load(ctx.vfs, error);
        if (!db) return false;
        std::vector<u8> record;
        if (ctx.system_data) record = ctx.system_data->state().driven_record();
        if (!race_ && run.custom) record = run.custom->record;
        if (record.empty()) record = new_car_record(*db, 0); // without a garage, as --run may be: the first car
        const auto fit = [&](std::vector<u8>& r) {
            if (r[0xC4] == 2) r[0x2A] = r[0x2E] = kRaceTyres; // a tuned car's
            if (r[0xC4] == 2 || r[0xC4] == 3) choose_tyres(r, row, run.weather); // and one won from a rival (0x254724)
        };
        if (versus_) record = ctx.versus->racer(own_).record;
        if (race_ && !race_->own_record.empty()) {
            record = race_->own_record;
            choose_tyres(record, row, run.weather);
        }
        if (race_) fit(record);
        std::vector<u8> rivals_record;
        if (versus_) {
            rivals_record = ctx.versus->racer(1 - own_).record;
            fit(rivals_record);
        }
        DriverEntry rival;
        if (race_ && race_->rival >= 0) { // 0x254518
            const auto cars = PresetCars::load(ctx.vfs, error);
            const auto tables = RaceTables::load(ctx.vfs, error);
            if (!cars || !tables) return false;
            rivals_record = race_->rival_record.empty() ? cars->record(*db, race_->rival) : race_->rival_record;
            if (rivals_record.empty()) return fail(error, "no such rival: " + std::to_string(race_->rival));
            choose_tyres(rivals_record, row, run.weather);
            rival = tables->drivers[static_cast<std::size_t>(race_->rival)];
        }

        // Two gates of a direction are its start; the unused end of each list is a place at 0.0.
        const auto &starts = files->gates[run.direction ? 0 : 2], &goals = files->gates[run.direction ? 1 : 3];
        if (starts.empty() || goals.empty()) return fail(error, "this course can't be driven this way round");
        // A race names its two; a run goes from the first to the last.
        const auto gate = [&](const std::vector<CourseGate>& gates, int named, bool first) -> const CourseGate& {
            if (race_) return gates[std::min(static_cast<std::size_t>(std::max(named, 0)), gates.size() - 1)];
            return first ? gates.front() : gates.back();
        };
        const CourseGate& start = gate(starts, race_ ? race_->start_gate : 0, run.direction != 0);
        const CourseGate& goal = gate(goals, race_ ? race_->goal_gate : 0, run.direction == 0);
        CourseThings things;
        things.each_mark = ctx.extras != nullptr;
        things.gates = {start.model, goal.model};
        if (race_ && (race_->kind == kCornerKind || race_->kind == kWantedKind)) // 0x18B8C0
            for (const CourseCorner& c : files->corners)
                if (between(c, start.place, goal.place)) things.signs.push_back(c.number);
        std::vector<std::array<float, 3>> posts;
        if (row == kPostsCourse) {
            const auto fixed = ctx.vfs.load(static_cast<std::size_t>(files->fixed), error);
            if (!fixed) return false;
            posts = course_posts(*fixed);
            things.posts = true;
        }
        if (race_ && (race_->kind == RaceSession::kGymkhanaKind || race_->kind == RaceSession::kDriftKind)) {
            const auto ways = ctx.vfs.load(kPostRunsEntry, error);
            const auto runs = ways ? decode_post_runs(*ways, error) : std::nullopt;
            if (!runs) return false;
            if (race_->purse.index >= static_cast<int>(runs->size())) return fail(error, "no such way through the posts");
            things.run = (*runs)[static_cast<std::size_t>(std::max(race_->purse.index, 0))];
        }
        auto scene = build_course_scene(ctx.vfs, *ctx.exe, row, variant, things, error);
        if (!scene) return false;
        scene->atmosphere.reach(static_cast<float>(ctx.renderer.graphics().distance) / 100);
        StartOrder order;
        order.course = row;
        order.direction = run.direction;

        run_ = std::make_unique<Run>(std::move(*road), std::move(*line));
        if (ctx.extras) let_walls_out(run_->ground, *scene);
        if (!rivals_record.empty()) {
            order.kind = race_->kind;
            order.cars = 2;
            // The original's own three have the cars side by side; in the others they stand as in the Conquest's race of the kind.
            if (versus_) order.sort = race_->kind <= kClockKind ? RaceRules::TwoPlayers : RaceRules::Conquest;
            run_->rival = std::make_unique<Driven>();
        }
        const auto grid = start_grid(run_->line, order, start.place, goal.place);
        run_->way.emplace(run_->line, order, start.place, goal.place);
        const auto put = [&](Driven& d, std::vector<u8> of, const StartPlace& place, bool automatic) {
            d.record = std::move(of);
            const int id = d.record[8] | d.record[9] << 8;
            d.spec = db->car(id);
            if (!d.spec) return fail(error, "no such car: " + std::to_string(id));
            for (std::size_t k = 0; k < 3; ++k) d.size[k] = static_cast<float>(d.spec->size_mm[k]) / 1000;
            d.car.probe = [](const physics::Vec3&, std::uint32_t) { return physics::Ground{}; };
            d.car.set_up(physics_spec(*d.spec, d.record), automatic);
            take_aids(d.car, *d.spec, d.record);
            d.on.emplace(run_->ground, d.car, &run_->line);
            d.on->footing.fit_tyres(d.car, d.record, run.weather);
            d.on->start(place);
            d.car.held = true;
            d.racer.car = &d.car;
            d.racer.on = &*d.on;
            d.racer.layout = d.spec->drive;
            d.racer.light_up(run.night, run.weather);
            run_->way->put(d.racer);
            d.lamps.emplace(run.night, d.record[0x3D]);
            run_->field.add(*d.on);
            CarTuning tuning = car_tuning(d.record);
            tuning.plate_lit = run.night; // 0x13A284
            d.model = build_car_scene(ctx.vfs, *db, id, 0, error, d.record[0] | d.record[1] << 8, &tuning, kGarageStudioEntry, CarUse::Driven);
            if (!d.model) return false;
            if (ctx.extras) {
                d.outline = body_outline(*d.model);
                if (!d.outline.points.empty()) d.on->hull.outline = &d.outline;
            }
            d.gpu = GpuCarRenderer::create(ctx.renderer.gpu_device(), true, ctx.renderer.graphics());
            if (!d.gpu || !d.gpu->set_scene(*d.model)) return fail(error, "the graphics card has no room for the car");
            return true;
        };
        if (versus_) { // in the same order on both machines
            for (std::size_t i = 0; i < 2; ++i) {
                const bool mine = i == own_;
                if (!put(mine ? run_->me : *run_->rival, std::move(mine ? record : rivals_record), grid.at(i), ctx.versus->racer(i).automatic)) return false;
            }
            run_->field.pass_through(ctx.versus->race_settings().contact == 0);
        } else {
            if (!put(run_->me, std::move(record), grid.at(0), run.shift_assist)) return false;
            if (run_->rival && !put(*run_->rival, std::move(rivals_record), grid.at(1), true)) return false;
        }
        const Driven& me = run_->me;
        const int id = me.record[8] | me.record[9] << 8;
        const SystemConfig config = ctx.config ? *ctx.config : SystemConfig{};
        run_->camera.emplace(me.car, me.spec->size_mm, &run_->line, config.view ? RaceCamera::View::Behind : RaceCamera::View::Driver,
                             config.view_point, me.on->footing.tracker[4].line);

        RaceRules rules; // race_rules.md §2: the goal, no limit; the lots have no goal
        rules.sort = RaceRules::Conquest;
        rules.kind = run.course >= kFirstLot ? kNoGoalKind : kGoalKind;
        if (race_) {
            rules.kind = race_->kind;
            rules.terms = race_->terms();
            if (race_->record) rules.sort = RaceRules::Alone2;
            rules.time_limit = race_->time_limit;
            rules.score_wanted = race_->score_wanted;
            rules.section_table = race_->section_table;
            rules.early_end = race_->early_end;
            rules.life = race_->life;
            rules.start_gate = race_->start_gate;
            rules.goals = goals;
            rules.corners = files->corners;
            rules.posts = std::move(posts);
            rules.post_run = things.run;
        }
        std::vector<const RaceCar*> racers;
        for (const Driven* d : run_->cars()) racers.push_back(&d->racer);
        if (own_ != 0) std::reverse(racers.begin(), racers.end());
        if (versus_) rules.sort = RaceRules::TwoPlayers;
        run_->referee.emplace(std::move(rules), *run_->way, std::move(racers));
        RivalRace race;
        race.course = row;
        race.direction = run.direction;
        run_->me.driver.emplace(*run_->way, nullptr, race);
        if (versus_) {
            Driven& other = *run_->rival;
            other.driver.emplace(*run_->way, nullptr, race);
            const auto entrant = [](Driven& d) { return VersusRace::Entrant{&d.car, &*d.on, &d.racer, &*d.driver}; };
            versus_->race.emplace(own_ == 0 ? std::array{entrant(run_->me), entrant(other)} : std::array{entrant(other), entrant(run_->me)}, run_->field,
                                  *run_->way, *run_->referee, run.night, run.weather);
        } else if (run_->rival) {
            race.night = run.night;
            race.cars = 2;
            race.kind = race_->kind;
            race.pace = run.weather == 0 || run.weather == 3 ? rival.pace : rival.wet_pace; // 0x25453C
            if (race_->easier) race.pace = (race.pace == physics::Real(0.0f) ? physics::Real(1.0f) : race.pace) * physics::Real(0.8f); // 0x328BB0
            if (const int entry = rival_course_entry(*ctx.exe, row, run.direction); entry >= 0) {
                const auto file = ctx.vfs.load(static_cast<std::size_t>(entry), error);
                if (!file) return false;
                std::string why; // some of the files are of a kind the game doesn't take either (rival_course.md §1)
                run_->known = decode_rival_course(*file, &why);
                if (!run_->known) TXRD2R_LOG_INFO("run: %s; the rival follows the road", why.c_str());
            }
            run_->rival->driver.emplace(*run_->way, run_->known ? &*run_->known : nullptr, race, rival.traits, race_->rival);
        }

        RaceHud::Setup on_screen;
        on_screen.car = me.spec;
        on_screen.car_id = id;
        on_screen.record = &me.record;
        on_screen.night = run.night;
        on_screen.automatic = run.shift_assist;
        on_screen.voice = config.ca_sign;
        on_screen.metric = ctx.metric();
        if (race_) {
            on_screen.kind = race_->kind;
            on_screen.level = race_->purse.index;
            on_screen.practice = race_->practice;
            on_screen.driver = std::max(race_->driver, 0);
            if (ctx.system_data) on_screen.titles = ctx.system_data->state().titles();
            if (race_->record) {
                on_screen.attack = true;
                on_screen.best = race_->record_outcome.best;
            }
        }
        if (versus_) {
            // A guest is on the other side of a duel.
            if (own_ != 0 && (race_->kind == 3 || race_->kind == 4)) on_screen.kind = 7 - race_->kind;
            on_screen.versus = true;
            on_screen.players = {ctx.versus->racer(own_).name, ctx.versus->racer(1 - own_).name};
        }
        on_screen.meters = config.game_switches[kMeterSwitch] == 1;
        on_screen.caution_bars = config.game_switches[kCautionBarSwitch] == 1;
        on_screen.mirror = with_mirror_ = config.game_switches[kMirrorSwitch] == 1;
        if (row != kPostsCourse) { // 0x1FE300
            on_screen.course_bar = race_ && config.game_switches[kCourseBarSwitch] == 1;
            on_screen.arrows = config.game_switches[kCoursePictSwitch] == 1;
        }
        if (race_ && row != kPostsCourse && config.game_switches[kCourseGuideSwitch] == 1) { // 0x1FE480
            guide_ = CourseGuide::load(ctx.vfs, *ctx.exe, row, error);
            if (!guide_) return false;
        }
        on_screen.rival = run_->rival != nullptr;
        auto calls = load_corner_calls(*ctx.exe, row, run.direction, error);
        if (!calls) return false;
        run_->corners = CornersAhead(std::move(*calls));
        run_->corners_up = run.direction != 0;
        hud_ = RaceHud::load(ctx.vfs, on_screen, error);
        if (!hud_) return false;
        hud_->start_countdown();
        // The original has RETRY in practice alone. Against another player nobody can start over by themselves.
        pause_ = PauseMenu::load(ctx.vfs, versus_ == nullptr, ctx.extras != nullptr, error);
        if (!pause_) return false;
        text_ = std::make_unique<TextRenderer>(ctx.vfs, ctx.renderer, kRaceTextEntry);

        gpu_course_->people = race_ != nullptr; // none in a run by oneself (docs/formats/course.md §6.2)
        air_ = scene->atmosphere;
        if (!gpu_course_->set_scene(*scene)) return fail(error, "the graphics card has no room for the course");
        if (ctx.audio) {
            heard_from_driver_ = run_->camera->view() == RaceCamera::View::Driver;
            load_sounds(ctx, run.weather);
            load_echo(ctx, row);
        }
        start_music(ctx, row);
        if (versus_) ctx.versus->loaded();
        TXRD2R_LOG_INFO("run: course %d variant %d, car %d, %zu triangles", row, variant, id, scene->vertices.size() / 3);
        return true;
    }
    // What this run has to better: the best one so far, and for points the best bend.
    void read_record(GameContext& ctx)
    {
        records_ = ctx.system_data ? &ctx.system_data->state() : nullptr;
        race_->record_outcome = {};
        if (!records_) return;
        const RecordChoice& choice = *race_->record;
        RecordBook book(*records_);
        const auto list = (choice.by_time() ? book.times(race_->run.course, choice.way, choice.category) : book.scores(race_->run.course, choice.way, choice.category));
        if (list && !list->entries().empty()) race_->record_outcome.best = list->best_parts();
        if (race_->kind == RaceSession::kBendsKind) race_->score_wanted = book.best_bend();
    }
    static bool fail(std::string* error, std::string why)
    {
        *error = std::move(why);
        return false;
    }

    std::unique_ptr<GpuCourseRenderer> gpu_course_;
    std::unique_ptr<Run> run_;
    bool heard_from_driver_ = false;
    std::optional<Vec3> last_eye_;
    RaceMusic music_;
    AudioOutput* audio_ = nullptr; // null without sound
    std::vector<EchoStretch> echo_stretches_;
    std::optional<RaceHud> hud_;
    std::optional<CourseGuide> guide_; // with COURSE GUIDE, in races
    std::optional<PauseMenu> pause_;
    std::deque<RaceSight> past_;       // the last ticks that moved the cars, the newest first
    CarReflection reflected_{};
    std::unique_ptr<PhotoMode> photo_; // over the open pause menu
    std::optional<RaceResults> results_; // once the race is over and dark
    MenuCodeReader menu_input_;
    SystemConfig own_config_; // without the system data
    std::unique_ptr<TextRenderer> text_;
    CourseAtmosphere air_;
    int moment_ = 0; // counts the ticks that moved the cars
    std::optional<RaceSight> before_, now_; // after the last tick but one, and after the last
    DrivingInput input_;
    PlayerControls controls_;
    SaveState* records_ = nullptr;      // where the RECORD CHALLENGE keeps its lists
    std::shared_ptr<RaceSession> race_; // null for a run by oneself
    std::unique_ptr<Versus> versus_;     // against another player
    std::size_t own_ = 0;                // the player's place among the cars: a guest's is the second
    bool with_mirror_ = true, again_ = false;
    int over_ = 0; // frames since the end of the race, counted from 1
    std::string trouble_;
};

} // namespace

std::unique_ptr<Mode> make_car_run_mode() { return std::make_unique<CarRunMode>(); }

} // namespace txrd2r
