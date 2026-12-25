// 2D renderer for the front end (boot screens, menus), on SDL3's SDL_Renderer.
//
// Game code draws in the PS2's 640x448 screen space. The renderer maps that onto the largest 4:3 area of the window
// (the PS2 showed 640x448 on a 4:3 TV; Graphics::wide adds what lies beside it, see Place), at the window's real pixel resolution: sprites are sampled at output
// resolution, not upscaled from a 640x448 buffer. 3D (M3) will move to SDL_GPU; see docs/dev/APP.md.
#pragma once

#include "base/bytes.hpp"
#include "formats/tim2.hpp"
#include "render/graphics.hpp"
#include "render/hud_pieces.hpp"

#include <array>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <tuple>

struct SDL_Renderer;
struct SDL_Texture;
struct SDL_GPUDevice;
struct SDL_GPUTexture;

namespace txrd2r {

class Vfs;
struct KeyBindings;

inline constexpr float kScreenWidth = 640.0f;
inline constexpr float kScreenHeight = 448.0f;

struct Rgba {
    u8 r = 0, g = 0, b = 0, a = 255;
};

// Identifies one TIM2 picture in the archive: entry index, byte offset of the TIM2 inside it, picture number.
struct PictureRef {
    u32 entry = 0;
    u32 offset = 0;
    u32 picture = 0;
    u32 palette = 0; // which of the picture's palettes (clamped to the ones it has)
    auto key() const { return std::tie(entry, offset, picture, palette); }
    bool operator<(const PictureRef& o) const { return key() < o.key(); }
};

// One corner of a strip drawn with draw_strip(): position in 640x448 space, texture coordinates 0..1, colour that
// multiplies the texture (or is the colour, without one).
struct Vertex2D {
    float x = 0, y = 0;
    float u = 0, v = 0;
    Rgba color;
};

// How a draw combines with what's already there (the GS blend modes screens use, screen.md §2.3).
enum class Blend : u8 { Alpha, Add, Subtract, Opaque };

struct Texture {
    SDL_Texture* handle = nullptr;
    u32 width = 0;
    u32 height = 0;
};

class Renderer2D {
public:
    Renderer2D(SDL_Renderer* renderer, const Vfs& vfs) : renderer_(renderer), vfs_(vfs) {}
    ~Renderer2D();

    // Loads (once) and returns a picture as a texture; nullptr if it can't be decoded.
    // `ignore_alpha`: draw opaque, for pictures whose alpha isn't opacity (tim2.md §5).
    const Texture* texture(const PictureRef& ref, bool ignore_alpha);

    // A texture made once from RGBA8 pixels and cached under `key` (fonts in a given palette, for example).
    // Returns the cached one if `key` exists; nullptr if creation fails.
    const Texture* texture_from_rgba(const std::string& key, u32 width, u32 height, ByteSpan rgba);
    const Texture* find_texture(const std::string& key) const;

    // A texture the caller refills every frame (movie playback). Recreated when the size changes.
    Texture* streaming_texture(u32 width, u32 height);
    void update_streaming_texture(Texture& tex, ByteSpan rgba);
    // A second kind of refilled texture, kept by name (the dealer's 3D car, for example); alpha-blended.
    Texture* streaming_texture(const std::string& key, u32 width, u32 height);
    // The GPU device behind the renderer when it is SDL's GPU renderer (3D drawn with SDL_GPU shares it); nullptr
    // otherwise (software renderer, headless runs).
    SDL_GPUDevice* gpu_device() const;
    // A GPU texture drawn by the 2D renderer, kept by name; premultiplied alpha. Re-made when the texture or size
    // changes.
    const Texture* wrap_gpu_texture(const std::string& key, SDL_GPUTexture* gpu, u32 width, u32 height);
    // Output pixels per 640x448-space unit (horizontally): how finely to render things drawn in software.
    float pixels_per_unit() const { return view_w_ / kScreenWidth; }

    // The keys that screens show in place of the pad's buttons (menu/key_pictures.hpp); null: the game's own pictures.
    void show_keys(const KeyBindings* keys) { shown_keys_ = keys; }
    const KeyBindings* shown_keys() const { return shown_keys_; }
    // Whether the pictures that show an imperial unit have a metric one instead (metric_pictures.hpp).
    void show_metric(bool on) { metric_ = on; }
    bool metric() const { return metric_; }
    // A key's picture, made once for each size.
    const Texture* key_picture(u32 key, int width, int height);

    // How everything is drawn; the 3D renderers take theirs from here too.
    void set_graphics(const Graphics& g) { graphics_ = g; }
    const Graphics& graphics() const { return graphics_; }
    int most_samples() const; // a pixel, of the graphics card

    // The window beside the 4:3 area, with Graphics::wide. Screen: only that area is drawn in, as the menus need it. The others let a
    // race draw over the whole window, with the 640x448 space in its middle or at one of its sides.
    enum class Place : u8 { Screen, Middle, Left, Right };
    // `piece`: what is drawn until the next call belongs to it and goes where the player put it, if set_moves() said so.
    void put(Place place, HudPiece piece = HudPiece::None);
    void set_moves(const std::optional<HudMoves>& moves) { moves_ = moves; }
    bool hidden(HudPiece piece) const { return moves_ && piece != HudPiece::None && (*moves_)[static_cast<std::size_t>(piece)].hidden; }
    bool turned(HudPiece piece) const { return moves_ && piece != HudPiece::None && (*moves_)[static_cast<std::size_t>(piece)].turned; }
    // Where a rectangle of a piece comes to be, in the space of Place::Middle.
    std::array<float, 4> moved(HudPiece piece, float x, float y, float w, float h) const;
    // For the touch controls: what a race has at the sides of a wide window stays by the middle, and leaves the sides to them.
    void keep_sides_free(bool on) { sides_free_ = on; }
    bool in_middle() const { return margin_ > 0 && shift_ == margin_; }    // of a window that is wider
    float margin() const { return margin_; }                               // units on either side of the 4:3 area; 0 without
    float times_wide() const { return 1 + 2 * margin_ / kScreenWidth; }    // the whole window next to the 4:3 area
    // How many pixels a 3D picture has that covers so many units: by the window and Graphics::resolution.
    std::array<u32, 2> picture_size(float w, float h) const;
    void cover(const Texture& tex);     // draws a picture over the whole window
    void cover(Rgba color);             // the same with a colour, alpha-blended

    // Over everything and anywhere in the window, in heights of it from its top left corner (input/touch.hpp).
    void draw_over(const Texture& tex, float x, float y, float w, float h, float opacity = 1);
    float window_height() const; // pixels
    // From there to the 640x448 space of Place::Screen.
    std::array<float, 2> to_screen(float x, float y) const;

    void begin_frame(Rgba clear);
    // Draws a texture stretched over a 640x448-space rectangle.
    void draw_scaled(const Texture& tex, float x, float y, float w, float h);
    // Draws a texture with its top-left at (x, y) in 640x448 space, at its own size.
    void draw(const Texture& tex, float x, float y);
    // A triangle strip of `count` vertices, textured or plain, alpha-blended (screen layouts, screen.md §2.4).
    // `color_scale` multiplies the vertex colours after they are applied (SDL_SetRenderColorScale): 2 lets a
    // colour brighten the texture, as the GS's modulate does (texture × colour / 128).
    void draw_strip(const Texture* tex, const Vertex2D* vertices, std::size_t count, Blend blend = Blend::Alpha,
                    float color_scale = 1.0f);
    // Restricts drawing to a 640x448-space rectangle until clear_clip().
    void set_clip(int x0, int y0, int x1, int y1);
    void clear_clip();
    // Fills a 640x448-space rectangle, alpha-blended (used for fades).
    void fill(float x, float y, float w, float h, Rgba color);
    // Placeholder text (SDL's built-in 8x8 font). Only for screens not implemented yet.
    void debug_text(float x, float y, const std::string& text, Rgba color);
    void end_frame();

    // Reads back the last frame's 4:3 area (all of the window with a wide picture or something drawn over it) as RGBA8 and writes it as PNG.
    bool screenshot(const std::filesystem::path& path);

private:
    void update_view();
    void place(Place place);
    float at_x(float x, float y = 0) const { return move_.x_of(x, y) + shift_; }
    float at_y(float y, float x = 0) const { return move_.y_of(x, y); }

    SDL_Renderer* renderer_;
    const Vfs& vfs_;
    std::map<std::tuple<PictureRef, bool, bool>, Texture> textures_;
    std::map<std::string, Texture> named_textures_;
    std::map<std::string, std::pair<SDL_GPUTexture*, Texture>> gpu_textures_;
    Texture streaming_;
    const KeyBindings* shown_keys_ = nullptr;
    bool metric_ = false;
    Graphics graphics_;
    mutable int most_samples_ = 0;
    bool sides_free_ = false, drawn_over_ = false;
    bool clipped_ = false; // in this frame
    std::optional<HudMoves> moves_;
    HudMove move_; // of what is drawn now
    float beside_ = 0; // units on either side of the 4:3 area
    float margin_ = 0; // the same with Graphics::wide, else 0
    float shift_ = 0; // from the viewport's left edge to that of the 640x448 space
    float view_x_ = 0, view_y_ = 0, view_w_ = 640, view_h_ = 480;
};

} // namespace txrd2r
