// Sequences: songs written as notes for a sound bank (docs/formats/sequence.md).
#pragma once

#include "base/bytes.hpp"

#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

struct SequenceEvent {
    enum class Kind : u8 { NoteOff, NoteOn, Control, Program, Bend, Tempo, LoopStart, LoopEnd };
    u32 tick = 0;
    Kind kind = Kind::NoteOff;
    u8 channel = 0;
    u8 number = 0; // the note, the control, the program, or which loop
    int value = 0; // the velocity, the control's value, the bend (0 to 16,383), or the microseconds of a quarter note
};

struct Sequence {
    static constexpr u8 kVolume = 7, kPan = 10; // the controls that are used

    u32 ticks_per_quarter = 480;
    u32 length = 0; // in ticks
    std::vector<SequenceEvent> events;

    static std::optional<Sequence> decode(const std::vector<u8>& data, std::string* error);
};

} // namespace txrd2r
