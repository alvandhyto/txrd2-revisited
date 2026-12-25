// COURSE PICT: the arrows that tell the next bends (docs/specs/race_hud.md §9).
#pragma once

#include "menu/screen_view.hpp"
#include "physics/vector.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class ExeImage;
class Renderer2D;
class Vfs;

// A stretch of the way with an arrow of its own. Places are in 32nds of a segment of the driving line, counted through
// all areas; going down the line `from` is the larger one.
struct CornerCall {
    int from = 0, to = 0;
    int kind = 0; // 0 to 3 to the right, from an easy bend to a hairpin; 4 to 7 the same to the left; 8 "!"; 9, 10 straight on
};
// The list for a row of the course table and a direction (1 for A, 0 for B); empty where a course has none.
std::optional<std::vector<CornerCall>> load_corner_calls(const ExeImage& exe, int course, int direction, std::string* error);

// A place on the line as the lists count it. (0x2015D0)
int corner_place(int segment, physics::Real share);

// Which of them a car is in or comes to: two at most. (0x2018B0)
class CornersAhead {
public:
    struct Corner {
        int kind = 0;
        float share = 0; // how far through it the car is
        int index = 0;   // in the list
    };
    CornersAhead() = default;
    explicit CornersAhead(std::vector<CornerCall> calls) : calls_(std::move(calls)) {}
    // Once a frame. `up`: the way the race goes along the line, the other one for a car that is turned round.
    const std::vector<Corner>& look(int place, physics::Real kmh, bool up);
    void forget() { near_.clear(); }

private:
    std::vector<CornerCall> calls_;
    std::vector<Corner> near_;
};

class CornerArrows {
public:
    static std::optional<CornerArrows> load(const Vfs& vfs, std::string* error);

    void frame(const std::vector<CornersAhead::Corner>& ahead, bool still); // `still`: the race was given up
    void clear() { slots_ = {}; }                                          // under REVERSE
    void draw(Renderer2D& r) const { screen_.draw(r); }
    const ScreenView& screen() const { return screen_; }

private:
    struct Slot {
        int kind = 0;
        float way = 0; // 0 to 0.1 it comes in, 0.9 it rests, up to 1 it goes
        int index = -1;
    };
    explicit CornerArrows(ScreenView screen);
    void follow(const std::vector<CornersAhead::Corner>& ahead); // 0x1F6F10
    void place();                                                // 0x1F78E0

    ScreenView screen_;
    float x_, y_, aside_, above_, wide_, high_; // where an arrow rests, and what the one behind it differs by
    std::array<Slot, 4> slots_{};
};

} // namespace txrd2r
