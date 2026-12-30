// The photo mode of a race that is paused (docs/dev/PHOTO.md): its panel, its controls, and the photos. An addition of the port, after
// Gran Turismo 4's Photo Mode.
#pragma once

#include "game/photo_camera.hpp"
#include "input/menu_code.hpp"

#include <atomic>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

struct SDL_GPUTexture;

namespace txrd2r {

class GpuPhoto;
class Renderer2D;
class TextRenderer;
struct GameContext;
enum class TouchUse : u8;

// The race as the photo mode knows it. `ago`: 60ths of a second before the moment of the pause.
struct PhotoScene {
    struct Car {
        Vec3 at{};                   // on the ground under its middle
        std::array<Vec3, 3> axes{};  // where it points, up, and across
        Vec3 size{};                 // length, height, width in m
    };
    int cars = 1;
    std::function<Car(int car, float ago)> car;
    std::function<std::optional<float>(const Vec3& place)> ground; // its height there; nothing beside the course
    // `fresh`: the camera is another one than the last time, or it is another time, and not only another place on the lens
    std::function<SDL_GPUTexture*(const CourseCamera& camera, float ago, bool fresh, u32 width, u32 height)> draw;
};

class PhotoMode {
public:
    static std::unique_ptr<PhotoMode> open(const GameContext& ctx, PhotoScene scene); // nullptr if the graphics card can't
    ~PhotoMode();
    PhotoMode(const PhotoMode&) = delete;
    PhotoMode& operator=(const PhotoMode&) = delete;

    bool frame(const GameContext& ctx); // once a tick; false: back to the pause menu
    void draw(Renderer2D& r, TextRenderer& text);
    TouchUse touch_use() const;

    // How many views a photo needs to look smooth: more the further its parts are out of focus or on the move.
    static int views_wanted(const PhotoSettings& s, float focus);

private:
    enum class Hands : u8 { Keys, Pad, Touch }; // what the player uses

    PhotoMode() = default;
    void handle_settings(const PadState& pad);
    bool handle_camera(const PadState& pad); // true: it moved
    void aim();
    CourseCamera camera() const;
    float focus() const;
    void add_view(GpuPhoto& to, u32 width, u32 height);
    void take(Renderer2D& r);
    void develop(); // the views are together: writes the file, beside the game
    void draw_panel(Renderer2D& r, TextRenderer& text);
    void draw_line(TextRenderer& text, const std::string& line, float y);
    void say(std::string what);

    PhotoScene scene_;
    PhotoSettings settings_;
    PhotoCamera camera_;
    MenuCodeReader menu_;
    std::unique_ptr<GpuPhoto> preview_, photo_; // the second only while a photo is taken
    float screen_aspect_ = 4.0f / 3;
    int row_ = 0;
    bool panel_ = true;
    bool changed_ = true;   // the preview begins anew
    bool moving_ = false;   // and will again with the next tick
    int tilting_ = 0;       // ticks a tilt button has been down
    u32 width_ = 0, height_ = 0; // of the preview
    u32 photo_width_ = 0, photo_height_ = 0;
    bool asked_ = false;    // for a photo
    Hands hands_ = Hands::Keys;
    std::string message_;
    int message_left_ = 0;  // ticks

    std::filesystem::path folder_, file_;
    int size_ = 0; // GameContext::photo_size
    std::thread writer_;
    enum class Writing : u8 { No, Busy, Done, Failed };
    std::atomic<Writing> writing_{Writing::No};
    [[maybe_unused]] bool to_library_ = false; // the phone's photos have been asked to take it
};

} // namespace txrd2r
