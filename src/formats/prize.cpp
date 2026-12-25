#include "formats/prize.hpp"

#include "formats/pack.hpp"
#include "formats/tim2.hpp"
#include "vfs/vfs.hpp"

#include <cmath>
#include <cstring>
#include <numbers>

namespace txrd2r {

namespace {

constexpr std::size_t kKeySize = 16, kValueInKey = 4;
constexpr u32 kMostPlaces = 6000;

float float_at(ByteSpan d, std::size_t at)
{
    const u32 v = read_le32(d.data() + at);
    float f;
    std::memcpy(&f, &v, sizeof f);
    return f;
}

// The camera's own up, turned about x, then y, then z (radians).
std::array<float, 3> turned_up(float x, float y, float z)
{
    const float up = std::cos(x), back = std::sin(x);
    const float side = back * std::sin(y), depth = back * std::cos(y);
    return {side * std::cos(z) - up * std::sin(z), side * std::sin(z) + up * std::cos(z), depth};
}

Prize::Picture with_own_alpha(const Tim2Picture& p)
{
    constexpr u8 kTrueColour = 3; // the palette's colours have 32 bits
    Prize::Picture out{p.width, p.height, p.rgba};
    const bool own = !p.indices.empty() && (p.clut_type & 63) == kTrueColour;
    for (std::size_t i = 0; i < out.rgba.size() / 4; ++i) {
        const std::size_t slot = own ? std::size_t{p.indices[i]} * 4 + 3 : 0;
        u8& alpha = out.rgba[4 * i + 3];
        alpha = own && slot < p.clut.size() ? p.clut[slot] : static_cast<u8>((alpha + 1) / 2);
    }
    return out;
}

} // namespace

std::optional<CameraWay> CameraWay::decode(ByteSpan d, std::string* error)
{
    enum Curve : std::size_t { kAcross, kTurnX, kTurnY, kTurnZ, kEye, kTarget = kEye + 3, kCurves = kTarget + 3 };
    const auto fail = [&](const char* why) -> std::optional<CameraWay> {
        if (error) *error = std::string("camera way: ") + why;
        return std::nullopt;
    };
    if (d.size() < 4 * (1 + kCurves)) return fail("too short");
    const u32 count = read_le32(d.data());
    if (count == 0 || count > kMostPlaces) return fail("no frames");
    std::array<std::size_t, kCurves> at{};
    for (std::size_t c = 0; c < kCurves; ++c) {
        at[c] = read_le32(d.data() + 4 * (1 + c));
        if (at[c] == 0 || at[c] + count * kKeySize > d.size()) return fail("a curve runs past the end");
    }
    constexpr float kDegree = std::numbers::pi_v<float> / 180;
    CameraWay out;
    for (u32 i = 0; i < count; ++i) {
        const auto value = [&](std::size_t curve) { return float_at(d, at[curve] + i * kKeySize + kValueInKey); };
        Place p;
        p.across = value(kAcross) * kDegree;
        for (std::size_t k = 0; k < 3; ++k) {
            p.eye[k] = value(kEye + k);
            p.target[k] = value(kTarget + k);
        }
        p.up = turned_up(value(kTurnX) * kDegree, value(kTurnY) * kDegree, value(kTurnZ) * kDegree);
        out.places.push_back(p);
    }
    return out;
}

std::optional<Prize> Prize::load(const Vfs& vfs, int number, std::string* error)
{
    const auto fail = [&](const std::string& why) -> std::optional<Prize> {
        if (error) *error = "prize " + std::to_string(number) + ": " + why;
        return std::nullopt;
    };
    if (number < 0 || number >= kPrizes) return fail("there is none");
    std::string why;
    const auto data = vfs.load(kFirstPrizeEntry + static_cast<u32>(number), &why);
    if (!data) return fail(why);
    const auto items = parse_pack(*data);
    if (!items || items->size() != 3) return fail("not a pack of three");
    const auto item = [&](std::size_t i) { return ByteSpan(data->data() + (*items)[i].offset, (*items)[i].size); };
    auto model = decode_car_model(item(0), &why);
    if (!model) return fail(why);
    const auto pictures = decode_tim2(item(1), &why);
    if (!pictures) return fail(why);
    auto way = CameraWay::decode(item(2), &why);
    if (!way) return fail(why);

    Prize out;
    out.model = std::move(*model);
    out.way = std::move(*way);
    for (const Tim2Picture& p : pictures->pictures) out.pictures.push_back(with_own_alpha(p));
    for (const ModelPart& part : out.model.parts)
        for (const ModelMesh& m : part.meshes)
            if (std::max(m.texture, m.texture2) >= out.pictures.size()) return fail("a picture is missing");
    return out;
}

} // namespace txrd2r
