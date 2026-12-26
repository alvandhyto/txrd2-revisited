// A parking lot with the cars that stand in it (docs/formats/parking_lot.md), as page 9 shows it, and the paddock of page 2.
#pragma once

#include "base/bytes.hpp"
#include "formats/parking_lot.hpp"
#include "render/car_scene.hpp"
#include "render/gpu_car.hpp"
#include "render/gpu_course.hpp"

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

struct GameContext;
class CarDatabase;

class LotView {
public:
    static constexpr std::size_t kPlaces = 7; // a lot has six, the paddock seven
    using Records = std::array<std::vector<u8>, kPlaces>; // of the cars, as the garage keeps them; empty for a free place

    // What stands where; only what changed is loaded. Another lot is seen from its place at once.
    void show(GameContext& ctx, const CarDatabase& db, const LotSetting& setting, const Records& cars);
    void look_at(int place, bool at_once = false); // else on the way there
    void frame();
    // Over the whole screen. False if there is nothing to be seen.
    bool draw(GameContext& ctx);

private:
    struct Car {
        std::vector<u8> record; // empty: nobody
        std::optional<CarScene> model;
        std::unique_ptr<GpuCarRenderer> gpu;
        std::array<PartPlace, kCarParts> parts;
        CarLight light;
    };
    struct Look {
        Vec3 eye{}, target{}, car{};
    };
    bool load(GameContext& ctx, const LotSetting& setting);
    void put(GameContext& ctx, const CarDatabase& db, std::size_t place, const std::vector<u8>& record);
    Look look_of(int place) const;
    LampLevels lamps() const;

    std::optional<LotSetting> setting_; // the one that was tried last
    std::optional<ParkingLot> lot_;     // none if it couldn't be read
    std::unique_ptr<GpuCourseRenderer> gpu_;
    std::array<Car, kPlaces> cars_;
    int place_ = 0, step_ = 0; // of the way to it
    Look from_, now_;
};

} // namespace txrd2r
