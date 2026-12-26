// The team that comes with the second stage: one of three drivers, who writes letters, changes cars and races for a part
// (docs/specs/team.md).
#pragma once

#include "base/bytes.hpp"
#include "formats/car_db.hpp"
#include "game/car_record.hpp"
#include "game/connection_net.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class SaveState;
class TextBank;
class Vfs;

class SponsorTeam {
public:
    static constexpr int kDriversEach = 20;
    static constexpr std::array<int, 3> kFirstDriver{447, 467, 487}; // by who it is

    // What it has done and waits for, save +0x566D.
    enum State : u8 { Unknown = 0, Chosen = 1, Idle = 2, NewCar = 3, Asks = 4, Waits = 5, LastAsks = 6, LastWaits = 7, Over = 8 };
    // Its lines in the parking areas and the shops, of twenty-four.
    enum Line { kGreeting = 20, kChallenge = 21, kLost = 22, kWon = 23, kLines = 24 };

    static std::optional<SponsorTeam> load(const Vfs& vfs, std::string* error);

    // Its part of a morning: who it is, its letters, its cars and its challenges. (0x22E580)
    void morning(SaveState& save, u32& seed) const;
    // Puts where it is to be met on the day's list. (0x22DD30, the first bit)
    static void meet(SaveState& save);
    // The player takes the challenge, in a letter or in a shop. (0x233AD0, 0x22F220)
    static void accept(SaveState& save);

    static int part(const SaveState& save); // what it races for
    static int in_paddock(const SaveState& save, int course); // its driver's row, -1 when it isn't seen there
    static int line_of_day(const SaveState& save);            // 0x22F120

    // One of its lines, filled in. (0x3209D0, 0x22F1A0)
    std::vector<u16> words(const TextBank& bank, const SaveState& save, int line) const;

private:
    SponsorTeam(PresetCars cars, CarDatabase db) : cars_(std::move(cars)), db_(std::move(db)) {}
    using Kinds = std::vector<std::array<int, Mailbox::kArguments>>;

    void begin(SaveState& save, u32& seed) const;                // 0x22F270
    bool next_car(SaveState& save, u32& seed) const;             // 0x32CA10
    static void next_challenge(SaveState& save, u32& seed);                             // 0x32C840
    static bool count_down(SaveState& save, u32& seed);                                 // 0x32CC50: the weekly letter is due
    Mailbox::Section section(const SaveState& save, int part, const std::array<int, Mailbox::kArguments>& kinds) const;
    void write(SaveState& save, int first_letter) const;
    void weekly_letter(SaveState& save, u32& seed) const;                               // 0x232B10

    PresetCars cars_;
    CarDatabase db_;
    std::vector<Mailbox::Info> letters_;
    std::array<Kinds, 3> weekly_, talk_; // entries 3128-3130 and 3131-3133: what is filled in
};

} // namespace txrd2r
