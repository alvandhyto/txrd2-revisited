// The parking lots where rivals wait, as places to be drawn (docs/formats/parking_lot.md): which file, its light, and where
// the cars and the camera stand. course_scene.hpp builds the picture's geometry.
#pragma once

#include "base/bytes.hpp"
#include "formats/course.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class ExeImage;
class Vfs;

struct LotSetting {
    static constexpr int kPaddock = 5;

    int area = 0;      // of the country, 0 to 3; 4 Tokyo, 5 the paddock
    bool night = false;
    int weather = 0;   // 0 to 5, as a race's
    int lot = 0;       // 0 to 4

    static LotSetting of_course(int course, bool night, int weather, int lot);
    int entry() const; // of the archive
    bool operator==(const LotSetting&) const = default;
};

struct ParkingLot {
    struct Camera {
        Vec3 eye{}, target{};
        float lens = 0, film = 0; // mm: focal length and width [I]
        float across() const;      // the angle the picture covers, radians
    };
    struct Place {
        Vec3 at{};
        std::array<float, 3> light{}; // of the ground there, 1 = full
    };
    std::vector<u8> file;
    CourseAtmosphere air; // its sets for the main view and for what cars reflect
    bool sun = false;     // it can be seen in the sky
    std::vector<Camera> cameras; // one for each place
    std::vector<Place> places;

    enum Item : std::size_t { kModel, kPictures, kSprites, kAnimations, kCameras, kSun, kPlaces, kItems };
    ByteSpan item(Item i) const;
};
std::optional<ParkingLot> load_parking_lot(const Vfs& vfs, const ExeImage& exe, const LotSetting& setting, std::string* error);

} // namespace txrd2r
