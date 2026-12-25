// What a car's engine sounds like from frame to frame (docs/specs/race_sound.md §2, §3): which notes, how loud, how high.
#pragma once

#include "base/bytes.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

struct CarSpec;
class ExeImage;

// One of the 30 engines the disc has: five for each of six kinds.
struct EngineSound {
    struct Point {
        float at = 0;              // turns, 8,000 at the rev limit
        float value = 0;
    };
    struct Layer {                 // a note that comes and goes with the turns
        u8 note = 60;
        std::vector<Point> volume; // 0 to 1
        std::vector<Point> bend;   // 0 to 16,383
    };
    struct Set {
        u32 volume = 0;            // of 127
        std::vector<Layer> layers;
    };
    struct Bank {
        std::size_t header = 0, body = 0; // archive entries
    };
    Bank behind, driver;           // by where the camera is
    Set pulling, turning;          // programs 0 and 1: the first is louder the more throttle

    static std::optional<EngineSound> load(const ExeImage& exe, int kind, int tune, std::string* error);
};
inline constexpr int kEngineKinds = 6, kEngineTunes = 5;
int engine_kind(const CarSpec& car);                               // 0x1DE2A0
int engine_tune(const CarSpec& car, const std::vector<u8>& record); // 0x1DE1B0, by the levels of the engine parts

struct SoundNote {
    u8 program = 0, note = 60;
    int volume = 0, channel = 127; // 0 … 127
    int bend = 8192;
    int pan = 64;        // 0 … 127, the middle is 64
    bool of_set = false; // its MIDI channel gets a volume of its own every frame
};
// Adds the notes of a set at `at`, on a MIDI channel as loud as `strength` makes it. 0x1D35C0
void play_set(const EngineSound::Set& set, u8 program, float at, float strength, float layer_volume, std::vector<SoundNote>& out);
std::optional<EngineSound::Set> load_sound_set(const ExeImage& exe, u32 at);

class EngineVoice {
public:
    explicit EngineVoice(EngineSound sound) : sound_(std::move(sound)) {}
    // Once a frame: the notes that sound in it. `pedal` 0 to 1, nothing while the ignition is cut or a gear goes in. 0x1D3030
    std::vector<SoundNote> frame(float rpm, float limit_rpm, float pedal);
    const EngineSound& sound() const { return sound_; }

private:
    EngineSound sound_;
    float load_ = 0;
};

} // namespace txrd2r
