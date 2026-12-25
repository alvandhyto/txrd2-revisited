// Who waits in the parking areas of a course: five lots of six places (docs/specs/parking.md §1).
#pragma once

#include "base/bytes.hpp"
#include "formats/race_table.hpp"
#include "save/save_state.hpp"

#include <array>
#include <bitset>
#include <cstddef>
#include <vector>

namespace txrd2r {

class ParkingBoard {
public:
    static constexpr int kLots = 5, kPlaces = 6;
    static constexpr int kStranger = 527, kStrangers = 529; // the unknown drivers are the last two rows
    using Lot = std::array<int, kPlaces>; // a driver each, −1 for none

    // Draws a course's board anew, into the save. `seed` is the C library's rand() state. (0x22FDB0)
    static void fill(SaveState& save, const RaceTables& tables, int course, u32& seed);

    static Lot lot(const SaveState& save, int lot);

    struct Past { // with a driver of the rows 0 to 356
        int lost = 0, won = 0;
        int known = 0;         // 0 unheard of, 1 may be met, 2 seen, 3 talked to
        bool lost_unbeaten = false; // the last race before a first win was lost; the next is easier
    };
    static Past past(const SaveState& save, int driver);
    static void look(SaveState& save, int driver); // standing before somebody
    struct Unknown { // the one behind the last two rows
        int number = 0;          // how many were met before
        int race_kind = 0;
        std::vector<u8> record;  // the car's
    };
    static Unknown unknown(const SaveState& save);
    static int sponsors(const SaveState& save); // how many race with the player's money

    // Off the board, wherever they stand. (0x32EDE0)
    static void remove(SaveState& save, int driver);
    // Whether the day, the hour, the weather, the fans and the car are what a driver comes for. (0x231110)
    static bool about(const SaveState& save, const DriverEntry& driver);

private:
    // Those who always stand somewhere, the teams, and the two groups others are drawn from.
    enum Group { Sure, Teams, Rivals, Beaten, Groups };
    static constexpr u32 kBoard = 0x5258, kAsked = 0x522C;
    static constexpr int kDrawn = 10, kMostAsked = 10;

    ParkingBoard(SaveState& save, const RaceTables& tables) : s_(save), tables_(tables) {}
    void gather(int course);
    void place(u32& seed);
    void add(Group group, int driver); // 0x32EBF0
    bool ask(int driver);              // 0x32D810
    bool beaten(int driver) const { return s_.half(state(driver) + 2) > 0; }
    bool marked(u32 at, int bit) const { return (s_.word(at + 4u * static_cast<u32>(bit >> 5)) >> (bit & 31) & 1u) != 0; }
    const DriverEntry& row(int driver) const { return tables_.drivers[static_cast<std::size_t>(driver)]; }
    int members(int team) const;
    static u32 state(int driver) { return 0x49CCu + 6u * static_cast<u32>(driver); } // halves lost, won; a byte

    SaveState& s_;
    const RaceTables& tables_;
    std::array<std::bitset<kStrangers>, Groups> groups_;
};

} // namespace txrd2r
