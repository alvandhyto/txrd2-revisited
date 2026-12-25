// The medal, shield or trophy that was won, as the pages that tell of it show it (docs/formats/prize_model.md §4): the camera
// flies in, then the prize turns.
#pragma once

#include "formats/prize.hpp"
#include "render/gpu_prize.hpp"

#include <cstddef>
#include <memory>
#include <optional>

namespace txrd2r {

struct GameContext;

class PrizeView {
public:
    static constexpr float kTurnPerFrame = 0.00436f; // radians (0x3B8EDCA5)

    // Starts it from the beginning; frame() moves it on.
    void show(GameContext& ctx, int number); // 0-39
    void frame();
    void draw(GameContext& ctx); // over the whole screen; nothing if there is none

    std::size_t place() const { return place_; } // on the camera's way
    float turned() const { return turn_; }

private:
    std::optional<CameraWay> way_; // none: nothing to be seen
    std::unique_ptr<GpuPrizeRenderer> gpu_;
    std::size_t place_ = 0;
    float turn_ = 0;
};

} // namespace txrd2r
