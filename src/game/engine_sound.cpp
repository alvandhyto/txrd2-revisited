#include "game/engine_sound.hpp"

#include "disc/exe_image.hpp"
#include "formats/car_db.hpp"

#include <algorithm>
#include <bit>

namespace txrd2r {

namespace {

constexpr u32 kEngineList = 0x3BF910;             // six of {list of five, 5}
constexpr u32 kPulling = 0x10, kTurning = 0x32C;  // in a description
constexpr u32 kLayerSize = 132, kMostLayers = 6;
constexpr int kMostPoints = 8;
constexpr float kFullTurns = 8000;
constexpr float kLayerVolume = 0.55f;

std::optional<std::vector<EngineSound::Point>> load_points(const ExeImage& exe, u32 at)
{
    std::vector<EngineSound::Point> points;
    for (int i = 0; i < kMostPoints; ++i, at += 8) {
        const auto x = exe.word(at), y = exe.word(at + 4);
        if (!x || !y) return std::nullopt;
        const EngineSound::Point p{std::bit_cast<float>(*x), std::bit_cast<float>(*y)};
        if (p.at <= -1) break;
        points.push_back(p);
    }
    return points;
}

} // namespace

std::optional<EngineSound::Set> load_sound_set(const ExeImage& exe, u32 at)
{
    EngineSound::Set set;
    const auto volume = exe.word(at);
    if (!volume || *volume > 127) return std::nullopt;
    set.volume = *volume;
    at += 4;
    for (u32 i = 0; i < kMostLayers; ++i, at += kLayerSize) {
        const auto note = exe.word(at);
        if (!note) return std::nullopt;
        if (*note > 127) break;
        const auto loud = load_points(exe, at + 4), bend = load_points(exe, at + 0x44);
        if (!loud || !bend || loud->empty() || bend->empty()) return std::nullopt;
        set.layers.push_back({static_cast<u8>(*note), *loud, *bend});
    }
    return set;
}

namespace {

float on_curve(const std::vector<EngineSound::Point>& curve, float at)
{
    for (std::size_t i = 0; i < curve.size(); ++i) {
        if (at > curve[i].at) continue;
        if (i == 0) return curve[0].value;
        const auto &a = curve[i - 1], &b = curve[i];
        return a.value + (at - a.at) / (b.at - a.at) * (b.value - a.value);
    }
    return curve.back().value;
}

} // namespace

void play_set(const EngineSound::Set& set, u8 program, float at, float strength, float layer_volume, std::vector<SoundNote>& out)
{
    at = std::min(at, kFullTurns);
    const int channel = static_cast<int>(std::min(127.0f, static_cast<float>(set.volume) * strength));
    for (const EngineSound::Layer& l : set.layers) {
        const int volume = static_cast<int>(127 * on_curve(l.volume, at));
        if (volume <= 0) continue;
        const int bend = static_cast<int>(on_curve(l.bend, at)) - 8192;
        out.push_back({program, l.note, static_cast<int>(static_cast<float>(volume) * layer_volume), channel,
                       8192 + static_cast<int>(static_cast<float>(bend) * 0.75f), 64, true});
    }
}

std::optional<EngineSound> EngineSound::load(const ExeImage& exe, int kind, int tune, std::string* error)
{
    const auto fail = [&]() -> std::optional<EngineSound> {
        if (error) *error = "engine sound " + std::to_string(kind) + "." + std::to_string(tune) + " isn't in the program";
        return std::nullopt;
    };
    if (kind < 0 || kind >= kEngineKinds || tune < 0 || tune >= kEngineTunes) return fail();
    const auto list = exe.word(kEngineList + 8 * static_cast<u32>(kind));
    const auto at = list ? exe.word(*list + 4 * static_cast<u32>(tune)) : std::nullopt;
    if (!at) return fail();
    std::array<u32, 4> entry{};
    for (u32 i = 0; i < 4; ++i) {
        const auto w = exe.word(*at + 4 * i);
        if (!w) return fail();
        entry[i] = *w;
    }
    const auto pulling = load_sound_set(exe, *at + kPulling), turning = load_sound_set(exe, *at + kTurning);
    if (!pulling || !turning) return fail();
    return EngineSound{{entry[0], entry[1]}, {entry[2], entry[3]}, *pulling, *turning};
}

int engine_kind(const CarSpec& car)
{
    if (car.cylinder_layout != 7 && car.displacement > 0 && car.displacement < 1500) return 0;
    constexpr std::array<int, 8> kByLayout{3, 3, 4, 1, 1, 5, 5, 2};
    return car.cylinder_layout < kByLayout.size() ? kByLayout[car.cylinder_layout] : 0;
}

int engine_tune(const CarSpec& car, const std::vector<u8>& record)
{
    if (car.record_state == 2) return 4; // SPECIAL
    const float level = static_cast<float>(record.at(0x0B) + record.at(0x0D) + record.at(0x0F)) / 3 + 0.05f;
    return level < 1 ? 0 : level < 2.6f ? 1 : level < 4.1f ? 2 : level < 5 ? 3 : 4;
}

std::vector<SoundNote> EngineVoice::frame(float rpm, float limit_rpm, float pedal)
{
    std::vector<SoundNote> notes;
    const float turns = kFullTurns * rpm / limit_rpm;
    load_ += 0.25f * (pedal - load_);
    play_set(sound_.turning, 1, turns, 1, kLayerVolume, notes);
    const float strength = (turns > 12000 ? 7600 : turns) / kFullTurns; // 0x1D2ED0
    play_set(sound_.pulling, 0, turns, strength * (0.3f + 0.7f * load_), kLayerVolume, notes);
    return notes;
}

} // namespace txrd2r
