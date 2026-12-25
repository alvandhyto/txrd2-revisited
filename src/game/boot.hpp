// Boot sequence and placeholder modes (docs/behaviour/boot.md, docs/specs/boot.md).
#pragma once

#include "game/modes.hpp"

#include <array>
#include <memory>
#include <vector>

namespace txrd2r {

// One boot picture: a 640x448 screen split into two 320x448 TIM2 halves in two archive entries, shown for
// `frames` 60 Hz frames (specs/boot.md §2, from the original's table at 0x3D87E0).
struct BootPicture {
    u32 left_entry;
    u32 right_entry;
    int frames;
};

inline constexpr std::array<BootPicture, 5> kBootPictures{{
    {1, 2, 60},   // Genki
    {3, 4, 60},   // Genki Racing Project
    {5, 6, 120},  // disclaimer
    {7, 8, 120},  // trademarks, part 1
    {9, 10, 120}, // trademarks, part 2
}};

// Movies as archive entries: the movie paths in the executable's table, in order (build_archive.md §2.4).
inline constexpr u32 kOpeningMovieEntry = 3028; // MOV/MV0/00_OP.PSS
inline constexpr u32 kTitleMovieEntry = 3029;   // MOV/MV0/01_TITLE.PSS
inline constexpr u32 kCraveMovieEntry = 3098;   // MOV/MV0/CRAVE.PSS, movie 70: the US publisher's logo (boot.md §4)

// The movie task's queue at boot (specs/boot.md §4): what page 1 hands over after the autoload.
struct MovieQueueEntry {
    bool pictures;            // +0x25: the boot pictures (kBootPictures) instead of movies
    std::vector<u8> items;    // movie numbers (archive entry 3028 + n) or picture numbers
    bool buttons_checked;     // +0x26 != 2
    bool loop;                // +0x28: start the entry again when its last item ends, unless it was skipped
    u16 skip_buttons;         // +0x34, as our pad bits
    int sound_item;           // +0x30: skipping during this movie plays `sound` first; -1 none
    u8 sound;                 // +0x2C: a system sound id
};
inline constexpr u32 kFirstMovieEntry = 3028; // movie n is archive entry 3028 + n (table 0x3979B0)
const std::vector<MovieQueueEntry>& boot_movie_queue();

// Fades last 30 steps (the original divides by 30.0 and counts 0..30 inclusive, specs §3).
inline constexpr int kBootFadeSteps = 30;

// The picture sequencer, kept separate from drawing so it can be tested frame by frame.
class BootPictureSequence {
public:
    enum class State : u8 { FadeIn = 0, Show = 1, FadeOut = 2, Done = 3 };

    // Advances one 60 Hz frame. `skip`: the player asked to skip (specs §3.2).
    void tick(bool skip);
    bool finished() const { return index_ >= kBootPictures.size(); }
    std::size_t index() const { return index_; }
    State state() const { return state_; }
    // Black overlay strength for the current frame, 0 (picture fully visible) to 1 (black).
    float overlay() const { return overlay_; }

private:
    std::size_t index_ = 0;
    State state_ = State::FadeIn;
    int counter_ = 0;
    float overlay_ = 1.0f;
};

std::unique_ptr<Mode> make_initialize_mode();
std::unique_ptr<Mode> make_movie_mode();
std::unique_ptr<Mode> make_title_mode();
std::unique_ptr<Mode> make_car_run_mode();

} // namespace txrd2r
