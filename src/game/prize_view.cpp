#include "game/prize_view.hpp"

#include "base/log.hpp"
#include "game/modes.hpp"
#include "game/race_camera.hpp"
#include "render/renderer2d.hpp"

#include <cmath>
#include <numbers>

namespace txrd2r {

void PrizeView::show(GameContext& ctx, int number)
{
    way_.reset();
    place_ = 0;
    turn_ = 0;
    std::string error;
    if (!gpu_) gpu_ = GpuPrizeRenderer::create(ctx.renderer.gpu_device(), ctx.renderer.graphics());
    auto prize = gpu_ ? Prize::load(ctx.vfs, number, &error) : std::nullopt;
    if (!prize || !gpu_->set_prize(*prize)) {
        TXRD2R_LOG_ERROR("prize %d: %s", number, !gpu_ ? "it needs SDL's GPU renderer" : prize ? "the graphics card has no room for it" : error.c_str());
        return;
    }
    way_ = std::move(prize->way);
}

void PrizeView::frame() // 0x363690
{
    if (!way_) return;
    if (place_ + 1 < way_->places.size()) {
        ++place_;
        return;
    }
    turn_ += kTurnPerFrame;
    if (turn_ > std::numbers::pi_v<float>) turn_ -= 2 * std::numbers::pi_v<float>;
}

void PrizeView::draw(GameContext& ctx)
{
    if (!way_) return;
    constexpr float kPixelShape = 0.9125f; // a pixel's width as a share of its height
    const CameraWay::Place& at = way_->places[place_];
    CourseCamera camera;
    look(camera, at.eye, at.target, at.up);
    camera.focal_x = 1 / std::tan(at.across / 2);
    camera.focal_y = camera.focal_x * kPixelShape * 320 / 224;

    Renderer2D& r = ctx.renderer;
    const auto [w, h] = r.picture_size(kScreenWidth, kScreenHeight);
    SDL_GPUTexture* made = gpu_->draw(camera, turn_, w, h);
    if (const Texture* picture = made ? r.wrap_gpu_texture("prize", made, w, h) : nullptr)
        r.draw_scaled(*picture, 0, 0, kScreenWidth, kScreenHeight);
}

} // namespace txrd2r
