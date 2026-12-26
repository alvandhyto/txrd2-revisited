#include "game/lot_view.hpp"

#include "base/log.hpp"
#include "game/car_lamps.hpp"
#include "game/modes.hpp"
#include "game/race_camera.hpp"
#include "render/course_scene.hpp"
#include "render/renderer2d.hpp"

#include <algorithm>
#include <cmath>

namespace txrd2r {

namespace {

constexpr int kSteps = 10;                       // frames from one place to the next (0x3CC440)
constexpr float kPixelShape = 0.9125f;           // a pixel's width as a share of its height
constexpr float kShadowLift = 0.02f;             // m, as the shadow lies in its own file
constexpr std::array<std::array<float, 3>, 3> kFacing{{{0, 0, 1}, {0, 1, 0}, {-1, 0, 0}}}; // a quarter turn (0x3657FC)

} // namespace

void LotView::show(GameContext& ctx, const CarDatabase& db, const LotSetting& setting, const Records& cars)
{
    if (!setting_ || !(*setting_ == setting)) {
        setting_ = setting;
        if (!load(ctx, setting)) lot_.reset();
        for (Car& c : cars_) { // nobody of the last lot stays, not on a place that is free here either
            c.record.clear();
            c.model.reset();
        }
        look_at(place_, true);
    }
    if (!lot_) return;
    for (std::size_t i = 0; i < kPlaces; ++i)
        if (cars_[i].record != cars[i]) put(ctx, db, i, cars[i]);
}

bool LotView::load(GameContext& ctx, const LotSetting& setting)
{
    std::string error;
    if (!gpu_) gpu_ = GpuCourseRenderer::create(ctx.renderer.gpu_device(), ctx.renderer.graphics());
    if (!gpu_ || !ctx.exe) {
        TXRD2R_LOG_ERROR("parking lot: %s", gpu_ ? "no program to read its light from" : "it needs SDL's GPU renderer");
        return false;
    }
    lot_ = load_parking_lot(ctx.vfs, *ctx.exe, setting, &error);
    const auto scene = lot_ ? build_lot_scene(ctx.vfs, *lot_, &error) : std::nullopt;
    if (!scene || !gpu_->set_scene(*scene)) {
        TXRD2R_LOG_ERROR("parking lot %d: %s", setting.entry(), scene ? "the graphics card has no room for it" : error.c_str());
        return false;
    }
    return true;
}

void LotView::put(GameContext& ctx, const CarDatabase& db, std::size_t place, const std::vector<u8>& record)
{
    Car& c = cars_[place];
    c.record = record;
    c.model.reset();
    if (record.size() < 10 || place >= lot_->places.size()) return;
    std::string error;
    CarTuning tuning = car_tuning(record);
    tuning.plate_lit = true; // at any time (0x3661AC)
    const int id = record[8] | record[9] << 8;
    c.model = build_car_scene(ctx.vfs, db, id, 0, &error, record[0] | record[1] << 8, &tuning, kGarageStudioEntry, CarUse::Parked);
    if (!c.gpu) c.gpu = GpuCarRenderer::create(ctx.renderer.gpu_device(), true, ctx.renderer.graphics());
    if (!c.model || !c.gpu || !c.gpu->set_scene(*c.model)) {
        TXRD2R_LOG_ERROR("parking lot: car %d: %s", id, c.model ? "the graphics card has no room for it" : error.c_str());
        c.model.reset();
        return;
    }
    const ParkingLot::Place& at = lot_->places[place];
    c.parts.fill({kFacing, at.at});
    c.parts[kShadowPart].at[1] += kShadowLift;
    c.light = light_over(lot_->air, setting_->night, at.light);
}

LotView::Look LotView::look_of(int place) const
{
    const auto i = static_cast<std::size_t>(place);
    return {lot_->cameras[i].eye, lot_->cameras[i].target, lot_->places[i].at};
}

void LotView::look_at(int place, bool at_once)
{
    place = std::clamp(place, 0, static_cast<int>(lot_ ? std::min({kPlaces, lot_->places.size(), lot_->cameras.size()}) : kPlaces) - 1);
    if (place == place_ && !at_once) return;
    place_ = place;
    step_ = at_once ? kSteps : 0;
    from_ = now_;
    if (at_once && lot_) now_ = look_of(place_);
}

void LotView::frame()
{
    if (!lot_ || step_ >= kSteps) return;
    const Look to = look_of(place_);
    const float share = static_cast<float>(++step_) / kSteps;
    for (std::size_t i = 0; i < 3; ++i) {
        now_.eye[i] = std::lerp(from_.eye[i], to.eye[i], share);
        now_.target[i] = std::lerp(from_.target[i], to.target[i], share);
        now_.car[i] = std::lerp(from_.car[i], to.car[i], share);
    }
}

LampLevels LotView::lamps() const // 0x365610
{
    LampLevels out{};
    if (setting_->night || setting_->weather > 0) {
        out[kHeadlamp] = 1;
        out[kHeadlampGlow] = setting_->night ? 1.0f : 0.5f;
    }
    if (setting_->weather >= 3) out[kSideLamp] = 1;
    return out;
}

bool LotView::draw(GameContext& ctx)
{
    if (!lot_) return false;
    CourseCamera camera;
    look(camera, now_.eye, now_.target, {0, 1, 0});
    camera.focal_x = 1 / std::tan(lot_->cameras[static_cast<std::size_t>(place_)].across() / 2);
    camera.focal_y = camera.focal_x * kPixelShape * 320 / 224;
    Renderer2D& r = ctx.renderer;
    camera = camera.widened(r.times_wide());

    std::vector<Car*> there;
    for (Car& c : cars_)
        if (c.model) there.push_back(&c);
    const CourseAtmosphere& air = lot_->air;
    CarReflection reflection{nullptr, air.reflected, air.shine, air.shine_power()};
    if (!there.empty()) reflection.picture = gpu_->draw_reflection(reflection_at(now_.car, camera));
    for (Car* c : there)
        if (place_road_glows(*c->model, glow_view(camera, c->parts[kBodyPart], air.fog[CourseAtmosphere::MainView].draw_distance)))
            c->gpu->set_glows(*c->model);

    for (Car* c : there) c->gpu->cast_shadow(c->parts, false);

    const auto [w, h] = r.picture_size(kScreenWidth * r.times_wide(), kScreenHeight);
    SDL_GPUTexture* made = gpu_->draw(camera, w, h, [&](SDL_GPUCommandBuffer* cmd, SDL_GPURenderPass* pass) {
        for (const Car* c : there) c->gpu->draw_on_road(cmd, pass, camera, c->parts, c->light, lamps(), reflection);
    });
    const Texture* picture = made ? r.wrap_gpu_texture("lot", made, w, h) : nullptr;
    if (picture) r.cover(*picture);
    r.put(Renderer2D::Place::Screen);
    return picture != nullptr;
}

} // namespace txrd2r
