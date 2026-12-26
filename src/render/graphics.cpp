#include "render/graphics.hpp"

#include "platform/phone.hpp"

#include <algorithm>
#include <charconv>
#include <vector>

namespace txrd2r {

namespace {

constexpr std::array<int, 4> kQualities{Graphics::kLow, Graphics::kStandard, Graphics::kHigh, Graphics::kUltra};
constexpr std::array<int, 2> kSwitch{0, 1};
constexpr std::array<int, 2> kFrameRates{60, 120};
constexpr std::array<int, 5> kResolutions{50, 75, 100, 150, 200};
constexpr std::array<int, 4> kSamples{1, 2, 4, 8};
constexpr std::array<int, 4> kFilters{0, 1, 4, 16};
constexpr std::array<int, 4> kDistances{75, 100, 150, 200};
constexpr std::array<int, 3> kReflectionSizes{128, 256, 512};
constexpr std::array<int, 3> kShadowKinds{0, 1, 2};
constexpr std::array<int, 13> kSmokes{0, 25, 50, 75, 100, 150, 200, 250, 300, 350, 400, 450, 500};

// What QUALITY sets, in the order of the rows from RESOLUTION on.
constexpr std::array<Graphics::Row, 6> kOfQuality{Graphics::kResolution, Graphics::kSmoothing, Graphics::kFilter, Graphics::kDistance,
                                                  Graphics::kReflections, Graphics::kShadows};
constexpr std::array<std::array<int, 6>, 4> kMixtures{
    {{75, 1, 0, 75, 128, 0}, {100, 4, 0, 100, 128, 1}, {100, 4, 4, 150, 256, 1}, {150, 8, 16, 200, 512, 2}}};

struct Words {
    const char *key, *name, *help; // in the settings file; on the page
};
constexpr std::array<Words, Graphics::kRows> kWords{{
    {"quality", "QUALITY", "Set the rows from RESOLUTION to SHADOWS together."},
    {"full_screen", "SCREEN", "Play in a window or on the full screen."},
    {"wide", "ASPECT", "WIDE shows more of the road at the sides."},
    {"frame_rate", "FRAME RATE", "120 is smoother on a 120 Hz screen. Uses more power."},
    {"resolution", "RESOLUTION", "Sharpness of the 3D picture. Lower runs faster."},
    {"samples", "ANTI-ALIASING", "Smooth the edges of cars and scenery."},
    {"filter", "TEXTURES", "Keep the road and walls clear in the distance."},
    {"distance", "DRAW DISTANCE", "How far the course is shown before the fog."},
    {"reflection", "REFLECTIONS", "Detail of what the cars' bodies reflect."},
    {"shadow", "SHADOWS", "Shadows on the road in the shape of the cars."},
    {"smoke", "TIRE SMOKE", "How much smoke sliding tires make."},
}};

} // namespace

std::span<const int> Graphics::choices(Row row)
{
    switch (row) {
    case kQuality: return kQualities;
    case kScreen: return kPhone ? std::span<const int>(kSwitch).last(1) : kSwitch; // a phone has no windows
    case kAspect: return kSwitch;
    case kFrameRate: return kFrameRates;
    case kResolution: return kResolutions;
    case kSmoothing: return kSamples;
    case kFilter: return kFilters;
    case kDistance: return kDistances;
    case kReflections: return kReflectionSizes;
    case kShadows: return kShadowKinds;
    case kSmoke: return kSmokes;
    case kRows: break;
    }
    return {};
}

int Graphics::value(Row row) const
{
    switch (row) {
    case kQuality:
        for (const int q : kQualities) {
            bool same = true;
            for (std::size_t i = 0; i < kOfQuality.size(); ++i) same = same && value(kOfQuality[i]) == kMixtures[static_cast<std::size_t>(q)][i];
            if (same) return q;
        }
        return kCustom;
    case kScreen: return full_screen;
    case kAspect: return wide;
    case kFrameRate: return frame_rate;
    case kResolution: return resolution;
    case kSmoothing: return samples;
    case kFilter: return filter;
    case kDistance: return distance;
    case kReflections: return reflection;
    case kShadows: return shadow;
    case kSmoke: return smoke;
    case kRows: break;
    }
    return 0;
}

void Graphics::set(Row row, int value)
{
    const auto offered = choices(row);
    if (std::ranges::find(offered, value) == offered.end()) return;
    switch (row) {
    case kQuality:
        for (std::size_t i = 0; i < kOfQuality.size(); ++i) set(kOfQuality[i], kMixtures[static_cast<std::size_t>(value)][i]);
        break;
    case kScreen: full_screen = value != 0; break;
    case kAspect: wide = value != 0; break;
    case kFrameRate: frame_rate = value; break;
    case kResolution: resolution = value; break;
    case kSmoothing: samples = value; break;
    case kFilter: filter = value; break;
    case kDistance: distance = value; break;
    case kReflections: reflection = value; break;
    case kShadows: shadow = value; break;
    case kSmoke: smoke = value; break;
    case kRows: break;
    }
}

void Graphics::step(Row row, int by, int most_samples)
{
    const auto offered = choices(row);
    std::vector<int> can(offered.begin(), offered.end());
    int now = value(row);
    if (row == kSmoothing) {
        std::erase_if(can, [&](int s) { return s > most_samples; });
        now = std::min(now, most_samples);
    }
    if (can.empty()) return;
    const auto at = std::ranges::find(can, now);
    if (at == can.end()) { // CUSTOM: into the row at its near end
        set(row, by < 0 ? can.back() : can.front());
        return;
    }
    const int count = static_cast<int>(can.size()), i = static_cast<int>(at - can.begin());
    set(row, can[static_cast<std::size_t>(((i + by) % count + count) % count)]);
}

const char* Graphics::name(Row row) { return row < kRows ? kWords[static_cast<std::size_t>(row)].name : ""; }
const char* Graphics::help(Row row) { return row < kRows ? kWords[static_cast<std::size_t>(row)].help : ""; }

std::string Graphics::text(Row row, int value)
{
    switch (row) {
    case kQuality:
        return value == kLow ? "LOW" : value == kStandard ? "STANDARD" : value == kHigh ? "HIGH" : value == kUltra ? "ULTRA" : "CUSTOM";
    case kScreen: return value ? "FULL" : "WINDOW";
    case kAspect: return value ? "WIDE" : "4:3";
    case kFrameRate: return std::to_string(value) + " FPS";
    case kResolution: return std::to_string(value) + "%";
    case kSmoothing: return value <= 1 ? "OFF" : std::to_string(value) + "x";
    case kFilter: return value == 0 ? "ORIGINAL" : value == 1 ? "SMOOTH" : "SHARP " + std::to_string(value) + "x";
    case kDistance: return value == 100 ? "ORIGINAL" : std::to_string(value) + "%";
    case kReflections: return value == 128 ? "ORIGINAL" : value == 256 ? "HIGH" : "VERY HIGH";
    case kShadows: return value == 0 ? "ORIGINAL" : value == 1 ? "HIGH" : "VERY HIGH";
    case kSmoke: return value == 0 ? "OFF" : std::to_string(value) + "%";
    case kRows: break;
    }
    return {};
}

std::string Graphics::to_text() const
{
    std::string out;
    for (int r = kQuality + 1; r < kRows; ++r)
        out += std::string(kWords[static_cast<std::size_t>(r)].key) + " = " + std::to_string(value(static_cast<Row>(r))) + "\n";
    return out;
}

bool Graphics::read(const std::string& name, const std::string& value)
{
    for (int r = kQuality; r < kRows; ++r) {
        if (name != kWords[static_cast<std::size_t>(r)].key) continue;
        int number = 0;
        const auto [end, wrong] = std::from_chars(value.data(), value.data() + value.size(), number);
        if (wrong == std::errc{} && end == value.data() + value.size()) set(static_cast<Row>(r), number);
        return true;
    }
    return false;
}

} // namespace txrd2r
