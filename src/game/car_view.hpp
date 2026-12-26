// The turning 3D car of the showroom-style pages (the dealers, the garage): the car scene, the GPU renderer with the
// software one as fallback, and the turn (dev/RENDER3D.md; car_model.md §8). Also the spec row under it.
#pragma once

#include "render/car_scene.hpp"
#include "render/gpu_car.hpp"
#include "render/soft_raster.hpp"

#include <memory>
#include <optional>
#include <string>

namespace txrd2r {

struct GameContext;
class CarDatabase;
struct CarSpec;
class ScreenView;
class TextBank;
class TextRenderer;
class Renderer2D;

class CarView {
public:
    // The viewer turns the car by −π/720 rad (−0.25°) per frame, wrapping below −π by +2π, starting from 0 for each
    // car (0x363690: viewer object +0x84; car_model.md §8) — one turn in 24 s at 60 Hz.
    static constexpr float kTurnPerFrame = -3.14159265f / 720.0f;
    // The 640×448 screen is shown 4:3, so its pixels are 480/448 times taller than wide: render square pixels at 4:3.
    static constexpr float kDisplayAspect = 4.0f / 3.0f;

    // `key`: a name for the textures this view draws through (one per page); `studio`: what the car reflects
    // (car_scene.hpp).
    explicit CarView(std::string key, u32 studio = kDealerStudioEntry) : key_(std::move(key)), studio_(studio) {}
    // Shows car `id` (nothing for −1) in dealer colour `colour`; a new car starts facing the same way, a new colour
    // keeps the turn.
    // `tuning`: the garage record's model-changing parts (car_scene.hpp); the car is rebuilt when they change.
    void show(GameContext& ctx, const CarDatabase& db, int id, int colour, const CarTuning& tuning = {});
    // Shows the S-MUFFLER picker's picture instead (car_model.md §11): one muffler, still, without a floor.
    // `design` 0–8 (TYPE 1–9), `titanium` for levels 4 and 5; the car decides which of the two sets.
    void show_muffler(GameContext& ctx, int car, int design, bool titanium);
    // Looks at the car the way one of the PARTS LIBRARY's pictures does (car_model.md §12) and starts that view's camera
    // move from its beginning; show() keeps it. kShowroom is the garage's still camera with the car turning.
    enum class View { Showroom, RallyKit, Bonnet, Trunklid, Mudflap, Canard, Brake, EyeLine, GtWing, Light, Wheels, FrontWheel, RearWheel, StanceFront, StanceRear, Arrival, Front, Rear, LeftSide, RightSide };
    void start_view(View view);
    // The same, but the camera goes there from where it is. Between the port's own two, beside SETTINGS' rows.
    void glide_to(View view);
    // The player looks around the car (DRESS UP SHOP): −1, 0 or 1 along the turn and up over the car, a frame's worth.
    void look_around(int across, int up);
    // One frame: the car's turn and the camera's move.
    void turn();
    bool has_car() const { return scene_.has_value(); }
    // Draws the car over the screen rectangle x, y, w × h (game units, 640×448).
    void draw(GameContext& ctx, float x, float y, float w, float h);

private:
    void upload(GameContext& ctx);
    void place_view(); // where the view moves the camera to once the car is there (x, y)
    void aim(); // camera_ and the scene's highlights for the view as it stands

    std::string key_;
    u32 studio_;
    std::optional<CarScene> scene_;
    int car_ = -1, colour_ = -1;
    CarTuning tuning_;
    int muffler_ = -1; // show_muffler()'s model while it shows one
    float yaw_ = 0;
    View view_ = View::Showroom;
    CarViewPose pose_;    // the part view's camera now
    float look_yaw_ = 0, look_pitch_ = 0; // look_around()
    float speed_ = 1;     // the car's turn, in kTurnPerFrame
    float lit_[3]{};      // the camera direction the highlights were made for
    float to_x_ = 0, to_y_ = 0; // where pose_'s x and y ease to
    bool glow_moved_ = false; // the headlamps' glow turned since the GPU got it
    bool relit_ = false;  // they changed since the GPU got them
    Camera3D camera_;
    RasterTarget target_;
    std::unique_ptr<GpuCarRenderer> gpu_;
    bool gpu_tried_ = false;
};

// The spec row (frontend.md §12.5, screens 19,585-19,587): drive picture, NA / TURBO, maker, name, model code, weight,
// displacement, power and torque with their rpm. Fills `row` for car `id` and draws it.
// `record`: the garage car's record, for the values with its parts (parts.md §6); empty for a car in a dealer.
// `with_part`: the same record wearing the part under a list's cursor. Its values are shown, with a mark beside each one
// that goes up or down.
void draw_car_spec_row(ScreenView& row, const CarSpec& car, int id, const TextBank& bank, Renderer2D& r,
                       TextRenderer* text, const std::vector<u8>& record = {}, const std::vector<u8>& with_part = {});

} // namespace txrd2r
