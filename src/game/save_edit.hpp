// What the hidden save editor can change (docs/dev/APP.md "Save editor"). An addition of the port.
//
// Only values the game itself moves up and down in the course of play. Which courses are open is left out: the stages, the messages and
// the rivals follow from it.
#pragma once

#include "input/menu_code.hpp"
#include "save/save_state.hpp"

#include <array>

namespace txrd2r {

class SaveEdit {
public:
    enum Row { kMoney, kFans, kLevel, kWear, kDolls, kRows };
    static constexpr int kMostMoney = 9999999; // thousands of CP
    static constexpr int kMostFans = 99999;

    explicit SaveEdit(const SaveState& save);

    int value(Row row) const { return now_[row]; } // kMoney in thousands of CP, kLevel 1 to 20, kWear in percent, kDolls how many
    bool can_change(Row row) const { return row != kWear || has_car_; }
    // By a small or a large step, to the ends and no further. False if nothing changed.
    bool step(Row row, int by, bool large);
    bool changed(Row row) const { return now_[row] != before_[row]; }
    // Writes the rows that were changed; the rest of the save stays as it is.
    void apply(SaveState& save) const;

private:
    std::array<int, kRows> before_{}, now_{};
    bool has_car_ = false;
};

// The buttons that open it: up, up, down, down, left, right, left, right, START.
class SaveEditCode {
public:
    bool next(MenuCode code); // once a tick; true with the last one
    void forget() { at_ = 0; }

private:
    std::size_t at_ = 0;
};

} // namespace txrd2r
