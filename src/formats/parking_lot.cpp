#include "formats/parking_lot.hpp"

#include "disc/exe_image.hpp"
#include "formats/pack.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

namespace txrd2r {

namespace {

constexpr int kFirstLot = 18735, kLots = 5;
constexpr int kLastOrdinary = 3, kTokyo = 4; // areas; the last two have one time of day and one weather
constexpr u32 kLightTable = 0x3CBED0;
constexpr int kTokyoLight = 48, kPaddockLight = 49;
constexpr std::size_t kLotLight = 52, kShine = 260, kFogs = 268, kFog = 20, kLightSize = 328;
constexpr std::size_t kCameraSize = 32, kPlaceSize = 24, kSunShown = 48;
constexpr float kDegree = 180 / 3.14159265F;

float f32(const u8* p) { return std::bit_cast<float>(read_le32(p)); }
Vec3 vec3(const u8* p) { return {f32(p), f32(p + 4), f32(p + 8)}; }

std::nullopt_t fail(std::string* error, const char* text)
{
    if (error) *error = text;
    return std::nullopt;
}

int light_record(const LotSetting& s)
{
    if (s.area > kLastOrdinary) return s.area == kTokyo ? kTokyoLight : kPaddockLight;
    return s.area * 12 + (s.night ? 6 : 0) + s.weather;
}

} // namespace

LotSetting LotSetting::of_course(int course, bool night, int weather, int lot)
{
    constexpr std::array kAreas{0, 0, 1, 1, 1, 2, 2, 2, 3, 3, 1, 4, 4, 4, 4, 4, 3};
    const bool known = course >= 0 && course < static_cast<int>(kAreas.size());
    return {known ? kAreas[static_cast<std::size_t>(course)] : kTokyo, night, std::clamp(weather, 0, 5), std::clamp(lot, 0, kLots - 1)};
}

int LotSetting::entry() const // 0x360CC0
{
    if (area == kTokyo) return kFirstLot + 80 + lot;
    if (area == LotSetting::kPaddock) return kFirstLot + 85;
    return kFirstLot + area * 20 + (night ? 10 : 0) + (weather > 0 ? 5 : 0) + lot;
}

// Not what a lens like that would see; it is what the game makes of the two. (0x365AF8)
float ParkingLot::Camera::across() const { return std::atan2(lens, film); }

ByteSpan ParkingLot::item(Item i) const
{
    const auto items = parse_pack(file);
    return items && i < items->size() ? ByteSpan(file).subspan((*items)[i].offset, (*items)[i].size) : ByteSpan{};
}

std::optional<ParkingLot> load_parking_lot(const Vfs& vfs, const ExeImage& exe, const LotSetting& setting, std::string* error)
{
    if (setting.area < 0 || setting.area > LotSetting::kPaddock || setting.weather < 0 || setting.weather > 5 || setting.lot < 0 || setting.lot >= kLots)
        return fail(error, "no such parking lot");
    auto file = vfs.load(static_cast<std::size_t>(setting.entry()), error);
    if (!file) return std::nullopt;
    ParkingLot out;
    out.file = std::move(*file);
    const auto items = parse_pack(out.file);
    if (!items || items->size() < ParkingLot::kItems) return fail(error, "parking lot: not a pack of seven");

    const ByteSpan cameras = out.item(ParkingLot::kCameras), places = out.item(ParkingLot::kPlaces), sun = out.item(ParkingLot::kSun);
    for (std::size_t at = 0; at + kPlaceSize <= places.size(); at += kPlaceSize) {
        const Vec3 light = vec3(&places[at + 12]);
        out.places.push_back({vec3(&places[at]), {light[0], light[1], light[2]}});
    }
    for (std::size_t at = 0; at + kCameraSize <= cameras.size(); at += kCameraSize)
        out.cameras.push_back({vec3(&cameras[at]), vec3(&cameras[at + 12]), f32(&cameras[at + 24]), f32(&cameras[at + 28])});
    // What follows the last one fills the item up.
    while (!out.cameras.empty() && !(out.cameras.back().film > 0)) out.cameras.pop_back();
    if (out.cameras.size() < 6 || out.places.size() < 6 || sun.size() < kSunShown + 4) return fail(error, "parking lot: places are missing");
    out.sun = read_le32(&sun[kSunShown]) != 0;

    u8 address[4], r[kLightSize];
    if (!exe.read(kLightTable + 4 * static_cast<u32>(light_record(setting)), address, sizeof address) || !exe.read(read_le32(address), r, sizeof r))
        return fail(error, "parking lot: no light in the executable");
    CourseAtmosphere& air = out.air;
    const u8* own = r + kLotLight * static_cast<std::size_t>(setting.lot);
    air.reflected = static_cast<float>(read_le32(own)) / 128;
    const Vec3 to_sun = vec3(own + 12);
    const float far = std::hypot(to_sun[0], to_sun[1], to_sun[2]);
    if (!(far > 0)) return fail(error, "parking lot: its sun is nowhere");
    air.sun = {-std::asin(to_sun[1] / far) * kDegree, 90 + std::atan2(-to_sun[2], to_sun[0]) * kDegree};
    air.sun_size = {f32(own + 24), f32(own + 28)};
    std::array<float, 3>* const colours[3] = {&air.ambient, &air.sunlight, &air.skylight};
    for (std::size_t i = 0; i < 3; ++i)
        for (std::size_t k = 0; k < 3; ++k) (*colours[i])[k] = static_cast<float>(read_le32(own + 40 + 4 * i) >> (16 - 8 * k) & 0xFF) / 255;
    air.shine_exponent = static_cast<int>(read_le32(r + kShine));
    air.shine = f32(r + kShine + 4);
    constexpr std::array kSets{CourseAtmosphere::MainView, CourseAtmosphere::Reflection};
    for (std::size_t i = 0; i < kSets.size(); ++i) {
        const u8* p = r + kFogs + kFog * i;
        air.fog[kSets[i]] = {f32(p), read_le32(p + 4), read_le32(p + 8), f32(p + 12), f32(p + 16)};
    }
    return out;
}

} // namespace txrd2r
