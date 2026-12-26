// Shared showroom car view and spec row (car_view.hpp).
#include "game/car_view.hpp"

#include "game/tuned_spec.hpp"

#include "base/log.hpp"
#include "formats/car_db.hpp"
#include "formats/text.hpp"
#include "game/modes.hpp"
#include "menu/screen_view.hpp"
#include "menu/text_draw.hpp"
#include "render/renderer2d.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <utility>

namespace txrd2r {

namespace {
// The part views [C: table 0x3CC1B0; car_model.md §12]: where the camera starts and where it eases to, with the car's
// turning speed (0: it stands still). `beside`: soft_raster.hpp part_view_camera.
struct PartView {
    CarViewPose from;
    float from_speed;
    CarViewPose to;
    float to_speed;
    bool beside;
};
constexpr float kPi = 3.14159265f;
const PartView& part_view(CarView::View v)
{
    static constexpr PartView kViews[] = {
        {{0.0f, 0.0f, 8.0f}, 30.0f, {0.2f, 0.0f, 0.0f}, 1.0f, false},  // 11 RALLY KIT
        {{0.4f, -1.0f, 0.0f}, 0.0f, {0.15f, -2.0f, 2.0f}, 0.0f, true}, // 6 CARBON BONNET
        {{0.4f, 1.0f, 0.0f}, 0.0f, {0.15f, 2.0f, 2.0f}, 0.0f, true},   // 7 CARBON TRUNKLID
        {{0.0f, 1.0f, -1.0f}, 0.0f, {0.0f, 2.0f, 2.0f}, 0.0f, true},   // 8 MUDFLAP
        {{0.4f, -1.0f, 0.0f}, 0.0f, {0.15f, -2.0f, 3.0f}, 0.0f, true}, // 10 CANARD
        {{0.0f, -kPi, 0.0f}, 0.0f, {0.0f, -kPi, 0.0f}, 0.0f, true},    // 5 BRAKE
        {{0.4f, -0.5f * kPi, 0.0f}, 0.0f, {0.05f, -2.0f, 2.5f}, 0.0f, false},     // 9 EYE-LINE KIT
        {{0.2f, 0.0f, 1.0f}, 0.0f, {0.2f, -0.25f * kPi, 6.0f}, 0.0f, true},       // 13 GT WING
        {{0.4f, -0.5f * kPi, 0.0f}, 0.0f, {0.0f, -0.5f * kPi, 3.5f}, 0.0f, true}, // 14 LIGHT
        {{0.0f, 0.0f, 0.0f}, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, false},              // 15 both wheels
        {{0.1f, -kPi / 6.0f, 0.0f}, 0.0f, {0.1f, -kPi / 6.0f, 5.0f}, 0.0f, false}, // 16 the front one, 17 the rear one:
        {{0.1f, kPi / 6.0f, 0.0f}, 0.0f, {0.1f, kPi / 6.0f, 5.0f}, 0.0f, false},   // forward from 0x367700, not the table
        {{-0.03f, -0.9f, -0.6f}, 0.0f, {-0.03f, -0.9f, 0.4f}, 0.0f, false}, // ours: how the front wheels stand, and the rear ones
        {{-0.03f, 0.9f, -0.6f}, 0.0f, {-0.03f, 0.9f, 0.4f}, 0.0f, false},
        {{0.0f, 0.0f, 0.0f}, 2.0f, {0.0f, 0.0f, 0.0f}, 1.0f, false},               // 0 the garage's, turning faster at first
        {{0.0f, -0.5f * kPi, 0.0f}, 0.0f, {0.0f, -0.5f * kPi, 0.0f}, 0.0f, false}, // 1 to 4, around the still car
        {{0.0f, 0.5f * kPi, 0.0f}, 0.0f, {0.0f, 0.5f * kPi, 0.0f}, 0.0f, false},
        {{0.0f, -kPi, 0.0f}, 0.0f, {0.0f, -kPi, 0.0f}, 0.0f, false},
        {{0.0f, 0.0f, 0.0f}, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, false},
    };
    return kViews[static_cast<int>(v) - 1];
}
// 0x368720: each frame the angles and the forward move cover a tenth of what is left, the speed a twentieth.
// 0x367700: with the car loaded, some views move to the part: the EYE-LINE KIT's by 0.5 toward the nose, the GT WING's to the
// car's wing mount less these.
// The wheels' views go to the wheel, 0.4 toward the middle of the car, and lower.
constexpr float kWheelX = 0.4f, kWheelY = -0.38f;
constexpr float kEyeLineX = 0.5f, kWingX = -0.15f, kWingY = -0.4f;
// [?] In both dumps of the GT WING list (EVO 2) the camera is this much lower than the code read so far says.
constexpr float kWingSag = 0.128f;
constexpr float kEase = 0.1f, kSpeedEase = 0.05f;
constexpr float kLookStep = 0.020944f, kMostLookDown = 0.392699f; // 0x367B2C: a frame's worth, and the pitch it stops at
float within_half_turn(float a) { return a < -kPi ? a + 2 * kPi : a > kPi ? a - 2 * kPi : a; }

constexpr u32 kValuePalette = 3, kCodePalette = 4, kUnitPalette = 4; // 3 orange-red, 4 navy (match the screenshots)
}

void CarView::show(GameContext& ctx, const CarDatabase& db, int id, int colour, const CarTuning& tuning)
{
    if (id == car_ && colour == colour_ && tuning == tuning_ && muffler_ < 0) return;
    tuning_ = tuning;
    muffler_ = -1;
    if (id < 0) {
        scene_.reset();
        car_ = id;
        colour_ = colour;
        return;
    }
    std::string error;
    scene_ = build_car_scene(ctx.vfs, db, id, 0, &error, colour, &tuning_, studio_);
    if (!scene_) TXRD2R_LOG_ERROR("car %d: %s", id, error.c_str());
    lit_[0] = lit_[1] = lit_[2] = 0;
    place_view();
    aim();
    upload(ctx);
    if (id != car_) yaw_ = 0;
    car_ = id;
    colour_ = colour;
}

void CarView::show_muffler(GameContext& ctx, int car, int design, bool titanium)
{
    const bool transverse = muffler_is_transverse(car);
    const int model = 4 * design + (titanium ? 2 : 0) + (transverse ? 1 : 0);
    if (model == muffler_) return;
    muffler_ = model;
    car_ = colour_ = -1;
    yaw_ = 0;
    std::string error;
    scene_ = build_muffler_scene(ctx.vfs, design, titanium, transverse, &error);
    if (!scene_) TXRD2R_LOG_ERROR("%s", error.c_str());
    else camera_ = muffler_camera(transverse, kDisplayAspect);
    upload(ctx);
}

void CarView::upload(GameContext& ctx)
{
    // the GPU path (dev/RENDER3D.md "GPU renderer") where SDL's GPU renderer runs; TXRD2R_SOFT_CAR forces the
    // software one (the reference)
    if (!gpu_tried_) {
        gpu_tried_ = true;
        if (!std::getenv("TXRD2R_SOFT_CAR")) gpu_ = GpuCarRenderer::create(ctx.renderer.gpu_device(), false, ctx.renderer.graphics());
    }
    if (gpu_ && scene_ && !gpu_->set_scene(*scene_)) {
        TXRD2R_LOG_ERROR("GPU car: upload failed; software car from now on");
        gpu_.reset();
    }
    relit_ = false;
}

void CarView::start_view(View view)
{
    view_ = view;
    yaw_ = 0;
    look_yaw_ = look_pitch_ = 0;
    speed_ = 1;
    if (view != View::Showroom) {
        pose_ = part_view(view).from;
        speed_ = part_view(view).from_speed;
    }
    place_view();
    aim();
}

void CarView::glide_to(View view)
{
    view_ = view;
    place_view();
}

void CarView::look_around(int across, int up)
{
    look_yaw_ = within_half_turn(look_yaw_ + kLookStep * static_cast<float>(across));
    look_pitch_ = std::clamp(look_pitch_ + kLookStep * static_cast<float>(up), 0.0f, kMostLookDown);
}

void CarView::place_view()
{
    to_x_ = to_y_ = 0;
    if (view_ == View::EyeLine) {
        to_x_ = kEyeLineX;
    } else if (view_ == View::GtWing && scene_ && scene_->wing_mount) {
        to_x_ = (*scene_->wing_mount)[0] + kWingX;
        to_y_ = (*scene_->wing_mount)[1] + kWingY - kWingSag;
    } else if ((view_ == View::FrontWheel || view_ == View::RearWheel) && scene_ && scene_->wheel_x) {
        const bool front = view_ == View::FrontWheel;
        to_x_ = front ? (*scene_->wheel_x)[0] - kWheelX : (*scene_->wheel_x)[1] + kWheelX;
        to_y_ = kWheelY;
    }
}

void CarView::aim()
{
    if (!scene_ || muffler_ >= 0) return;
    if (view_ == View::Showroom) {
        camera_ = showroom_camera(*scene_, kDisplayAspect);
        if (lit_[0] == 0 && lit_[1] == 0 && lit_[2] == 0) return; // build_car_scene() lit it for this camera
    } else {
        camera_ = part_view_camera(*scene_, pose_, part_view(view_).beside, kDisplayAspect);
    }
    float f[3], len = 0, moved = 0;
    for (int j = 0; j < 3; ++j) f[j] = camera_.target[j] - camera_.eye[j], len += f[j] * f[j];
    for (int j = 0; j < 3; ++j) {
        f[j] /= std::sqrt(len);
        moved = std::max(moved, std::fabs(f[j] - lit_[j]));
    }
    if (place_glows(*scene_, camera_.eye, f, yaw_)) glow_moved_ = true;
    if (moved < 1e-3f) return; // less than a tenth of a texel of the highlight picture
    std::copy(f, f + 3, lit_);
    light_environment(*scene_, f);
    relit_ = true;
}

void CarView::turn()
{
    if (!scene_ || muffler_ >= 0) return;
    yaw_ += kTurnPerFrame * speed_;
    if (yaw_ < -kPi) yaw_ += 2.0f * kPi;
    if (view_ == View::Showroom) return;
    const PartView& v = part_view(view_);
    pose_.pitch += (v.to.pitch + look_pitch_ - pose_.pitch) * kEase;
    pose_.yaw = within_half_turn(pose_.yaw + within_half_turn(v.to.yaw + look_yaw_ - pose_.yaw) * kEase); // the shorter way
    pose_.forward += (v.to.forward - pose_.forward) * kEase;
    pose_.x += (to_x_ - pose_.x) * kEase;
    pose_.y += (to_y_ - pose_.y) * kEase;
    speed_ += (v.to_speed - speed_) * kSpeedEase;
    aim();
}

void CarView::draw(GameContext& ctx, float x, float y, float w, float h)
{
    if (!scene_) return;
    Renderer2D& r = ctx.renderer;
    if (gpu_ && relit_) gpu_->set_environment(*scene_);
    relit_ = false;
    if (gpu_ && glow_moved_) gpu_->set_glows(*scene_);
    glow_moved_ = false;
    if (gpu_) {
        // drawn at the window's own resolution (up to 4× the game's), or as GRAPHICS says
        const float gppu = std::clamp(r.pixels_per_unit(), 1.0f, 4.0f) * static_cast<float>(r.graphics().resolution) / 100;
        const u32 gw = static_cast<u32>(std::lround(w * gppu));
        const u32 gh = static_cast<u32>(std::lround(w * gppu / kDisplayAspect));
        if (SDL_GPUTexture* t = gpu_->draw(camera_, yaw_, gw, gh, muffler_ < 0))
            if (const Texture* tex = r.wrap_gpu_texture(key_ + "-gpu", t, gw, gh)) {
                r.draw_scaled(*tex, x, y, w, h);
                return;
            }
    }
    // capped at 2× the game's size (1280 wide, 2×2 samples): sharper than the original, and cheap enough to turn
    // smoothly at 60 frames a second on the CPU path; the picture is scaled to the window
    const float ppu = std::clamp(r.pixels_per_unit(), 1.0f, 2.0f);
    const u32 pw = static_cast<u32>(std::lround(w * ppu)), ph = static_cast<u32>(std::lround(w * ppu / kDisplayAspect));
    if (target_.width != pw || target_.height != ph) target_.resize(pw, ph, 2); // 2×2 samples: smooth edges
    target_.clear();
    if (muffler_ < 0) raster_car_showroom(*scene_, camera_, yaw_, target_);
    else raster_car_scene(*scene_, camera_, yaw_, target_);
    target_.resolve();
    if (Texture* t = r.streaming_texture(key_, pw, ph)) {
        r.update_streaming_texture(*t, target_.rgba);
        r.draw_scaled(*t, x, y, w, h);
    }
}

void draw_car_spec_row(ScreenView& v, const CarSpec& c, int id, const TextBank& bank, Renderer2D& r, TextRenderer* tr,
                       const std::vector<u8>& record, const std::vector<u8>& with_part)
{
    const std::vector<u8>& shown = with_part.empty() ? record : with_part;
    // [I] palettes as in the screenshots: values orange-red, model code navy, names black
    auto text = [&](i32 item, const std::string& t, u32 pal = kValuePalette) {
        v.set_text(v.item_by_id(item), ascii_to_glyphs(t), pal);
    };
    auto bank_text = [&](i32 item, u32 sid, u32 pal = 0) { v.set_text(v.item_by_id(item), bank.string(sid), pal); };
    static constexpr int kDrivePicture[5] = {2, 3, 4, 5, 0}; // FF FR MR RR 4WD
    v.set_property(v.item_by_id(0), 0, static_cast<float>(kDrivePicture[std::min<int>(c.drive, 4)]));
    v.set_property(v.item_by_id(1), 0, c.aspiration || (shown.size() > 0x11 && shown[0x11]) ? 7.0f : 6.0f);
    bank_text(2, c.maker);
    bank_text(3, kCarNameFirstString + static_cast<u32>(id));
    bank_text(4, kCarModelFirstString + static_cast<u32>(id), kCodePalette);
    // 0x2238B0: values in palette 3 with string 806 ({number}), the torque with 763 ({number}.{1 digit}); the units
    // are strings in palette 4: 779 kg, 780 cc, 785 PS/, 784 kgm/, 782 rpm [C: screenshots, navy units]
    // A value the database has none of, or any of a kind-2 record (+0xC4), is "-----" (786).
    const bool secret = shown.size() > 0xC4 && shown[0xC4] == 2;
    const auto hidden = [&](i32 item, float stock) {
        if (stock >= 1.0f && !secret) return false;
        bank_text(item, 786, kValuePalette);
        return true;
    };
    const auto number = [&](i32 item, float stock, float value) {
        if (!hidden(item, stock)) text(item, std::to_string(static_cast<int>(value)));
    };
    const TunedSpec now = tuned_spec(c, shown);
    number(6, c.weight, now.weight);
    number(7, c.displacement, c.displacement);
    number(8, c.power, now.power);
    const int tenths = static_cast<int>(now.torque_tenths);
    if (!hidden(9, 10.0f * c.torque))
        v.set_text(v.item_by_id(9), format_text(bank.string(763), {TextArg::num(tenths / 10), TextArg::num(tenths % 10)}),
                   kValuePalette);
    number(10, c.power_rpm, now.power_rpm);
    number(11, c.torque_rpm, now.torque_rpm);
    // The marks (parts.md §6): 787 up, 788 down, 814 blank; palette 2 for a change to the better, 4 to the worse.
    const TunedSpec before = with_part.empty() ? now : tuned_spec(c, record);
    const auto mark = [&](i32 item, float was, float is, bool more_is_better) {
        if (is > was) bank_text(item, 787, more_is_better ? 2 : 4);
        else if (is < was) bank_text(item, 788, more_is_better ? 4 : 2);
        else bank_text(item, 814);
    };
    mark(18, before.weight, now.weight, false);
    mark(20, before.power, now.power, true);
    mark(21, before.torque_tenths, now.torque_tenths, true);
    static constexpr std::pair<i32, u32> kUnits[6] = {{12, 779}, {13, 780}, {14, 785}, {15, 784}, {16, 782}, {17, 782}};
    for (const auto& [item, sid] : kUnits) v.set_text(v.item_by_id(item), bank.string(sid), kUnitPalette);
    v.draw(r, tr);
}

} // namespace txrd2r
