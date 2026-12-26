// What RECORD CHALLENGE's pages have in common: names, and the two ways its lists move (docs/specs/record_challenge.md §2).
#pragma once

#include "formats/text.hpp"
#include "menu/screen_view.hpp"

#include <vector>

namespace txrd2r {

inline constexpr u32 kRecordNumber = 806;

std::vector<u16> course_name(const TextBank& bank, int course); // by the course's number
u32 weather_name(int weather);                                  // a string, by the race's weather number

// One picture of a row, changed with left and right: the old one slides out while the new one slides in. (0x221060, 0x220BF0)
class SlidingPicture {
public:
    // The items of the two pictures; the animations for the way on and the way back.
    // `slot`: the animation track, for a screen with two of them.
    void attach(ScreenView& screen, i32 old_item, i32 new_item, const Anim* on, const Anim* back, int first, std::size_t slot = 11);
    void set(int to, bool on);
    void show(int which); // at once
    bool moving() const { return moving_; }
    int shown() const { return shown_; }
    int before() const { return before_; } // the one that goes
    void frame();

private:
    ScreenView* screen_ = nullptr;
    std::size_t old_ = 0, new_ = 0;
    const Anim *on_ = nullptr, *back_ = nullptr;
    std::size_t slot_ = 11;
    int shown_ = 0, before_ = 0;
    bool moving_ = false;
};

} // namespace txrd2r
