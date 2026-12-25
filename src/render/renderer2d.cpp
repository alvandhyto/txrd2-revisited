#include "render/renderer2d.hpp"

#include "base/log.hpp"
#include "base/png.hpp"
#include "menu/key_pictures.hpp"
#include "menu/metric_pictures.hpp"
#include "render/gpu_tools.hpp"
#include "vfs/vfs.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace txrd2r {

Renderer2D::~Renderer2D()
{
    if (streaming_.handle) SDL_DestroyTexture(streaming_.handle);
    for (auto& [key, tex] : textures_)
        if (tex.handle) SDL_DestroyTexture(tex.handle);
    for (auto& [key, tex] : named_textures_)
        if (tex.handle) SDL_DestroyTexture(tex.handle);
    for (auto& [key, wrapped] : gpu_textures_)
        if (wrapped.second.handle) SDL_DestroyTexture(wrapped.second.handle);
}

SDL_GPUDevice* Renderer2D::gpu_device() const
{
    SDL_GPUDevice* d = SDL_GetGPURendererDevice(renderer_);
    if (!d) SDL_ClearError();
    return d;
}

const Texture* Renderer2D::wrap_gpu_texture(const std::string& key, SDL_GPUTexture* gpu, u32 width, u32 height)
{
    auto it = gpu_textures_.find(key);
    if (it != gpu_textures_.end()) {
        if (it->second.first == gpu && it->second.second.width == width && it->second.second.height == height)
            return &it->second.second;
        SDL_DestroyTexture(it->second.second.handle);
        gpu_textures_.erase(it);
    }
    const SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_TEXTURE_CREATE_GPU_TEXTURE_POINTER, gpu);
    SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_FORMAT_NUMBER, SDL_PIXELFORMAT_RGBA32);
    SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_ACCESS_NUMBER, SDL_TEXTUREACCESS_STATIC);
    SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_WIDTH_NUMBER, width);
    SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_HEIGHT_NUMBER, height);
    SDL_Texture* t = SDL_CreateTextureWithProperties(renderer_, props);
    SDL_DestroyProperties(props);
    if (!t) {
        TXRD2R_LOG_ERROR("wrapping a GPU texture (%s): %s", key.c_str(), SDL_GetError());
        return nullptr;
    }
    SDL_SetTextureScaleMode(t, SDL_SCALEMODE_LINEAR);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND_PREMULTIPLIED);
    auto& slot = gpu_textures_[key];
    slot = {gpu, Texture{t, width, height}};
    return &slot.second;
}

const Texture* Renderer2D::find_texture(const std::string& key) const
{
    const auto it = named_textures_.find(key);
    return it != named_textures_.end() && it->second.handle ? &it->second : nullptr;
}

const Texture* Renderer2D::texture_from_rgba(const std::string& key, u32 width, u32 height, ByteSpan rgba)
{
    if (const Texture* t = find_texture(key)) return t;
    if (rgba.size() != static_cast<std::size_t>(width) * height * 4) return nullptr;
    SDL_Texture* t = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC,
                                       static_cast<int>(width), static_cast<int>(height));
    if (!t) {
        TXRD2R_LOG_ERROR("SDL_CreateTexture (%s): %s", key.c_str(), SDL_GetError());
        return nullptr;
    }
    SDL_UpdateTexture(t, nullptr, rgba.data(), static_cast<int>(width * 4));
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(t, SDL_SCALEMODE_LINEAR);
    Texture& slot = named_textures_[key];
    slot = {t, width, height};
    return &slot;
}

const Texture* Renderer2D::key_picture(u32 key, int width, int height)
{
    const std::string name = "key" + std::to_string(key) + "/" + std::to_string(width) + "x" + std::to_string(height);
    if (const Texture* t = find_texture(name)) return t;
    return texture_from_rgba(name, static_cast<u32>(width), static_cast<u32>(height), draw_key(key, width, height));
}

const Texture* Renderer2D::texture(const PictureRef& ref, bool ignore_alpha)
{
    const auto key = std::make_tuple(ref, ignore_alpha, metric_);
    if (auto it = textures_.find(key); it != textures_.end()) return it->second.handle ? &it->second : nullptr;
    Texture& slot = textures_[key]; // a failed load is remembered as an empty slot

    std::string error;
    const auto data = vfs_.load(ref.entry, &error);
    if (!data || ref.offset >= data->size()) {
        TXRD2R_LOG_ERROR("texture %u: %s", ref.entry, data ? "offset out of range" : error.c_str());
        return nullptr;
    }
    auto tim = decode_tim2(ByteSpan(*data).subspan(ref.offset), &error);
    if (!tim || ref.picture >= tim->pictures.size()) {
        TXRD2R_LOG_ERROR("texture %u+0x%x #%u: %s", ref.entry, ref.offset, ref.picture,
                         tim ? "no such picture" : error.c_str());
        return nullptr;
    }
    Tim2Picture& pic = tim->pictures[ref.picture];
    // Another palette than the first (screen.md §2.3 +0x5C): recolour from the indices.
    const u32 per_palette = pic.image_type == 4 ? 16 : pic.image_type == 5 ? 256 : 0;
    const u8 clut_format = pic.clut_type & 0x3F;
    const u32 bytes_per_colour = clut_format == 1 ? 2 : clut_format == 2 ? 3 : 4;
    if (ref.palette > 0 && per_palette && !pic.indices.empty()) {
        const u32 palettes = std::max<u32>(1, static_cast<u32>(std::min<std::size_t>(pic.clut_colors, pic.clut.size() / bytes_per_colour) / per_palette)); // padding may follow
        const u32 p = std::min(ref.palette, palettes - 1);
        const u8* clut = pic.clut.data() + static_cast<std::size_t>(p) * per_palette * bytes_per_colour;
        for (std::size_t i = 0; i < pic.indices.size(); ++i) tim2_clut_color(clut, clut_format, pic.indices[i], &pic.rgba[i * 4]);
    }
    if (metric_) make_metric(ref.entry, ref.picture, pic.width, pic.height, pic.rgba);
    if (ignore_alpha)
        for (std::size_t i = 3; i < pic.rgba.size(); i += 4) pic.rgba[i] = 255;

    SDL_Texture* t = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC,
                                       static_cast<int>(pic.width), static_cast<int>(pic.height));
    if (!t) {
        TXRD2R_LOG_ERROR("SDL_CreateTexture: %s", SDL_GetError());
        return nullptr;
    }
    SDL_UpdateTexture(t, nullptr, pic.rgba.data(), static_cast<int>(pic.width * 4));
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(t, SDL_SCALEMODE_LINEAR);
    slot = {t, pic.width, pic.height};
    return &slot;
}

Texture* Renderer2D::streaming_texture(u32 width, u32 height)
{
    if (streaming_.handle && streaming_.width == width && streaming_.height == height) return &streaming_;
    if (streaming_.handle) SDL_DestroyTexture(streaming_.handle);
    streaming_ = {};
    SDL_Texture* t = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING,
                                       static_cast<int>(width), static_cast<int>(height));
    if (!t) {
        TXRD2R_LOG_ERROR("SDL_CreateTexture (streaming): %s", SDL_GetError());
        return nullptr;
    }
    SDL_SetTextureScaleMode(t, SDL_SCALEMODE_LINEAR);
    streaming_ = {t, width, height};
    return &streaming_;
}

Texture* Renderer2D::streaming_texture(const std::string& key, u32 width, u32 height)
{
    auto it = named_textures_.find(key);
    if (it != named_textures_.end()) {
        if (it->second.width == width && it->second.height == height) return &it->second;
        SDL_DestroyTexture(it->second.handle);
        named_textures_.erase(it);
    }
    SDL_Texture* t = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING,
                                       static_cast<int>(width), static_cast<int>(height));
    if (!t) {
        TXRD2R_LOG_ERROR("SDL_CreateTexture (%s): %s", key.c_str(), SDL_GetError());
        return nullptr;
    }
    SDL_SetTextureScaleMode(t, SDL_SCALEMODE_LINEAR);
    // premultiplied alpha (the software 3D car, soft_raster.cpp resolve())
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND_PREMULTIPLIED);
    return &(named_textures_[key] = Texture{t, width, height});
}

void Renderer2D::update_streaming_texture(Texture& tex, ByteSpan rgba)
{
    if (rgba.size() != static_cast<std::size_t>(tex.width) * tex.height * 4) return;
    SDL_UpdateTexture(tex.handle, nullptr, rgba.data(), static_cast<int>(tex.width * 4));
}

void Renderer2D::draw_scaled(const Texture& tex, float x, float y, float w, float h)
{
    if (move_.hidden) return;
    const SDL_FRect dst{at_x(x), at_y(y), w * move_.scale, h * move_.scale};
    SDL_RenderTexture(renderer_, tex.handle, nullptr, &dst);
}

// The PS2 image is 640x448 shown on a 4:3 screen: use the largest centred 4:3 rectangle of the window.
void Renderer2D::update_view()
{
    int w = 0, h = 0;
    SDL_GetCurrentRenderOutputSize(renderer_, &w, &h);
    const float target = 4.0f / 3.0f;
    if (static_cast<float>(w) / static_cast<float>(h) > target) {
        view_h_ = static_cast<float>(h);
        view_w_ = view_h_ * target;
    } else {
        view_w_ = static_cast<float>(w);
        view_h_ = view_w_ / target;
    }
    // In whole screen units, as begin_frame() needs it: less than one unit off the middle.
    const float across = view_w_ / kScreenWidth, down = view_h_ / kScreenHeight;
    view_x_ = std::round((static_cast<float>(w) - view_w_) / 2 / across) * across;
    view_y_ = std::round((static_cast<float>(h) - view_h_) / 2 / down) * down;
    beside_ = std::round(view_x_ / across);
    margin_ = graphics_.wide ? beside_ : 0;
}

void Renderer2D::begin_frame(Rgba clear)
{
    update_view();
    drawn_over_ = clipped_ = false;
    SDL_SetRenderClipRect(renderer_, nullptr);
    SDL_SetRenderViewport(renderer_, nullptr);
    SDL_SetRenderScale(renderer_, 1.0f, 1.0f);
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255); // outside the 4:3 area
    SDL_RenderClear(renderer_);

    // SDL multiplies the viewport by the scale, whichever is set first: both count in screen units.
    const float across = view_w_ / kScreenWidth, down = view_h_ / kScreenHeight;
    SDL_SetRenderScale(renderer_, across, down);
    put(Place::Screen);
    fill(0, 0, kScreenWidth, kScreenHeight, clear);
}

void Renderer2D::put(Place where, HudPiece piece)
{
    if (!moves_ || piece == HudPiece::None) {
        place(sides_free_ && where != Place::Screen ? Place::Middle : where);
        return;
    }
    // It can be anywhere in the window, also where the picture isn't wide.
    const float margin = std::exchange(margin_, beside_);
    place(Place::Middle);
    margin_ = margin;
    move_ = (*moves_)[static_cast<std::size_t>(piece)];
}

std::array<float, 4> Renderer2D::moved(HudPiece piece, float x, float y, float w, float h) const
{
    if (!moves_ || piece == HudPiece::None) return {x, y, w, h};
    const HudMove& m = (*moves_)[static_cast<std::size_t>(piece)];
    return {x * m.scale + m.right, y * m.scale + m.down, w * m.scale, h * m.scale};
}

float Renderer2D::window_height() const
{
    int w = 0, h = 0;
    SDL_GetCurrentRenderOutputSize(renderer_, &w, &h);
    return static_cast<float>(std::max(h, 1));
}

std::array<float, 2> Renderer2D::to_screen(float x, float y) const
{
    const float h = window_height();
    return {(x * h - view_x_) * kScreenWidth / view_w_, (y * h - view_y_) * kScreenHeight / view_h_};
}

void Renderer2D::draw_over(const Texture& tex, float x, float y, float w, float h, float opacity)
{
    drawn_over_ = true;
    const float one = window_height();
    SDL_SetRenderScale(renderer_, 1.0f, 1.0f);
    SDL_SetRenderViewport(renderer_, nullptr);
    clear_clip();
    SDL_SetTextureAlphaModFloat(tex.handle, opacity);
    const SDL_FRect dst{x * one, y * one, w * one, h * one};
    SDL_RenderTexture(renderer_, tex.handle, nullptr, &dst);
    SDL_SetTextureAlphaModFloat(tex.handle, 1);
    SDL_SetRenderScale(renderer_, view_w_ / kScreenWidth, view_h_ / kScreenHeight);
    place(Place::Screen);
}

void Renderer2D::place(Place place)
{
    const float across = view_w_ / kScreenWidth, down = view_h_ / kScreenHeight;
    SDL_Rect vp{static_cast<int>(std::lround(view_x_ / across)), static_cast<int>(std::lround(view_y_ / down)),
                static_cast<int>(kScreenWidth), static_cast<int>(kScreenHeight)};
    shift_ = 0;
    move_ = {};
    if (place != Place::Screen && margin_ > 0) {
        vp.x = 0;
        vp.w += 2 * static_cast<int>(margin_);
        shift_ = place == Place::Left ? 0 : place == Place::Right ? 2 * margin_ : margin_;
    }
    SDL_SetRenderViewport(renderer_, &vp);
    clear_clip();
}

std::array<u32, 2> Renderer2D::picture_size(float w, float h) const
{
    constexpr float kLargest = 16384; // of what graphics cards take
    float each = static_cast<float>(graphics_.resolution) / 100;
    w *= view_w_ / kScreenWidth;
    h *= view_h_ / kScreenHeight;
    each = std::min(each, kLargest / std::max({w, h, 1.0f}));
    return {static_cast<u32>(std::max(std::lround(w * each), 1L)), static_cast<u32>(std::max(std::lround(h * each), 1L))};
}

int Renderer2D::most_samples() const
{
    if (most_samples_ == 0) {
        SDL_GPUDevice* d = gpu_device();
        most_samples_ = d ? 1 << static_cast<int>(GpuTools::most_samples(d, SDL_GPU_TEXTUREFORMAT_D16_UNORM, 8)) : 1;
    }
    return most_samples_;
}

void Renderer2D::cover(const Texture& tex)
{
    place(Place::Left);
    draw_scaled(tex, 0, 0, kScreenWidth + 2 * margin_, kScreenHeight);
    put(Place::Middle);
}

void Renderer2D::cover(Rgba color)
{
    place(Place::Left);
    fill(0, 0, kScreenWidth + 2 * margin_, kScreenHeight, color);
    put(Place::Middle);
}

void Renderer2D::draw(const Texture& tex, float x, float y)
{
    if (move_.hidden) return;
    const SDL_FRect dst{at_x(x), at_y(y), static_cast<float>(tex.width) * move_.scale, static_cast<float>(tex.height) * move_.scale};
    SDL_RenderTexture(renderer_, tex.handle, nullptr, &dst);
}

void Renderer2D::set_clip(int x0, int y0, int x1, int y1)
{
    const auto whole = [](float v) { return static_cast<int>(std::lround(v)); };
    const int left = whole(at_x(static_cast<float>(x0))), top = whole(at_y(static_cast<float>(y0)));
    const SDL_Rect r{left, top, std::max(0, whole(at_x(static_cast<float>(x1))) - left), std::max(0, whole(at_y(static_cast<float>(y1))) - top)};
    SDL_SetRenderClipRect(renderer_, &r);
    clipped_ = true;
}

// SDL's GPU renderer (3.4.22) goes from a clip rectangle back to the viewport of that moment and stays there when the viewport
// changes: what is drawn beside it later in the frame is lost. So after the first one there is always one, as large as the viewport.
void Renderer2D::clear_clip()
{
    if (!clipped_) return;
    SDL_Rect all{};
    SDL_GetRenderViewport(renderer_, &all);
    all.x = all.y = 0;
    SDL_SetRenderClipRect(renderer_, &all);
}

void Renderer2D::draw_strip(const Texture* tex, const Vertex2D* vertices, std::size_t count, Blend blend,
                            float color_scale)
{
    if (count < 3 || move_.hidden) return;
    std::vector<SDL_Vertex> v(count);
    for (std::size_t i = 0; i < count; ++i) {
        const Vertex2D& s = vertices[i];
        v[i].position = {at_x(s.x, s.y), at_y(s.y, s.x)};
        v[i].tex_coord = {s.u, s.v};
        v[i].color = {s.color.r / 255.0f, s.color.g / 255.0f, s.color.b / 255.0f, s.color.a / 255.0f};
    }
    std::vector<int> indices;
    indices.reserve((count - 2) * 3);
    for (std::size_t i = 0; i + 2 < count; ++i)
        for (std::size_t k = 0; k < 3; ++k) indices.push_back(static_cast<int>(i + k));
    SDL_BlendMode mode = SDL_BLENDMODE_BLEND;
    if (blend == Blend::Add) mode = SDL_BLENDMODE_ADD;
    else if (blend == Blend::Opaque) mode = SDL_BLENDMODE_NONE;
    else if (blend == Blend::Subtract)
        mode = SDL_ComposeCustomBlendMode(SDL_BLENDFACTOR_SRC_ALPHA, SDL_BLENDFACTOR_ONE, SDL_BLENDOPERATION_REV_SUBTRACT,
                                          SDL_BLENDFACTOR_ZERO, SDL_BLENDFACTOR_ONE, SDL_BLENDOPERATION_ADD);
    SDL_SetRenderDrawBlendMode(renderer_, mode);
    if (tex) SDL_SetTextureBlendMode(tex->handle, mode);
    if (color_scale != 1.0f) SDL_SetRenderColorScale(renderer_, color_scale);
    SDL_RenderGeometry(renderer_, tex ? tex->handle : nullptr, v.data(), static_cast<int>(v.size()), indices.data(),
                       static_cast<int>(indices.size()));
    if (color_scale != 1.0f) SDL_SetRenderColorScale(renderer_, 1.0f);
}

void Renderer2D::fill(float x, float y, float w, float h, Rgba c)
{
    if (move_.hidden) return;
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer_, c.r, c.g, c.b, c.a);
    const SDL_FRect r{at_x(x), at_y(y), w * move_.scale, h * move_.scale};
    SDL_RenderFillRect(renderer_, &r);
}

void Renderer2D::debug_text(float x, float y, const std::string& text, Rgba c)
{
    SDL_SetRenderDrawColor(renderer_, c.r, c.g, c.b, c.a);
    SDL_RenderDebugText(renderer_, x + shift_, y, text.c_str());
}

void Renderer2D::end_frame() { SDL_RenderPresent(renderer_); }

bool Renderer2D::screenshot(const std::filesystem::path& path)
{
    // Read in window pixels: drop the scale and viewport temporarily.
    SDL_SetRenderScale(renderer_, 1.0f, 1.0f);
    SDL_SetRenderViewport(renderer_, nullptr);
    const float beside = drawn_over_ ? view_x_ : margin_ * view_w_ / kScreenWidth;
    const SDL_Rect area{static_cast<int>(std::max(view_x_ - beside, 0.0f)), static_cast<int>(view_y_),
                        static_cast<int>(view_w_ + 2 * beside), static_cast<int>(view_h_)};
    SDL_Surface* raw = SDL_RenderReadPixels(renderer_, &area);
    if (!raw) {
        TXRD2R_LOG_ERROR("SDL_RenderReadPixels: %s", SDL_GetError());
        return false;
    }
    SDL_Surface* rgba = SDL_ConvertSurface(raw, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(raw);
    if (!rgba) return false;
    std::vector<u8> pixels(static_cast<std::size_t>(rgba->w) * rgba->h * 4);
    for (int y = 0; y < rgba->h; ++y)
        std::copy_n(static_cast<const u8*>(rgba->pixels) + static_cast<std::ptrdiff_t>(y) * rgba->pitch,
                    rgba->w * 4, pixels.data() + static_cast<std::ptrdiff_t>(y) * rgba->w * 4);
    const bool ok = write_png_rgba(path, static_cast<u32>(rgba->w), static_cast<u32>(rgba->h), pixels);
    SDL_DestroySurface(rgba);
    return ok;
}

} // namespace txrd2r
