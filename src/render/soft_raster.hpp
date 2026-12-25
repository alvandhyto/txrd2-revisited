// Software 3D rasteriser for a CarScene (docs/dev/RENDER3D.md): z-buffered, perspective-correct textured
// triangles with one directional light. It is the reference and headless path; the GPU backend comes later and
// must match its screenshots.
#pragma once

#include "base/bytes.hpp"
#include "render/car_scene.hpp"

#include <vector>

namespace txrd2r {

struct Camera3D {
    float eye[3]{3.2f, 1.6f, -3.6f};
    float target[3]{0.0f, 0.5f, 0.0f};
    float fov_y_deg = 35.0f;
    float y_scale = 1.0f; // vertical focal length over the horizontal one (the game's viewer is not quite square)
    float centre_x = 0.0f; // the view's centre, right of the picture's middle, as a share of its width
};

// The image to draw into. With `samples` > 1 the scene is drawn at that many times the size in each direction and
// averaged down by resolve() (anti-aliasing); `rgba` then holds the final width × height image.
struct RasterTarget {
    u32 width = 0, height = 0, samples = 1;
    std::vector<u8> rgba;    // width * height * 4 (after resolve), premultiplied alpha
    std::vector<float> work; // (width·samples) × (height·samples) × 4, linear 0..1, premultiplied alpha
    std::vector<float> depth;
    // Sample-space rectangle [x0, x1) × [y0, y1) drawn since the last clear(), and the one drawn before it: clear()
    // and resolve() only touch those, as the car covers a fraction of the screen.
    struct Rect {
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        bool empty() const { return x0 >= x1 || y0 >= y1; }
        void add(const Rect& o);
    };
    Rect drawn, previous;
    void resize(u32 w, u32 h, u32 ss = 1);
    void clear();
    void resolve();
};

// [placeholder] A three-quarter view that fits the car (the game's viewer camera is not traced yet).
Camera3D camera_for(const CarScene& scene);

// Draws the scene turned by `yaw` radians about the vertical axis through its centre.
void raster_car_scene(const CarScene& scene, const Camera3D& camera, float yaw, RasterTarget& target);

// The car standing on a mirror floor [C: GS dumps, dev/RENDER3D.md "Floor image"]: the car mirrored in the floor
// (CarScene::floor_y), the floor's veil over it across the whole screen, the shadow, then the car. For the car viewer's
// full 4:3 screen: the veil's rows are shares of the target's height.
void raster_car_showroom(const CarScene& scene, const Camera3D& camera, float yaw, RasterTarget& target);

// [placeholder] A view for the dealer's showroom: low three-quarter front, the car filling the frame.
Camera3D showroom_camera(const CarScene& scene, float aspect);

// The camera of the S-MUFFLER picker's picture (car_model.md §11) for a 640×448 screen shown at `aspect`. `transverse`:
// the second view, for the cars muffler_is_transverse() names.
Camera3D muffler_camera(bool transverse, float aspect);

// How the PARTS LIBRARY's car pictures look at the car (car_model.md §12): the eye turned about the target by `pitch`,
// then `yaw` (radians), then moved `forward` metres toward it. `beside`: the camera that leaves room for the list on the
// left (0x3CC150's second), else the garage's own (the first). `x`, `y`: how far the eye and the target moved together.
struct CarViewPose {
    float pitch = 0, yaw = 0, forward = 0, x = 0, y = 0;
};
Camera3D part_view_camera(const CarScene& scene, const CarViewPose& pose, bool beside, float aspect);

} // namespace txrd2r
