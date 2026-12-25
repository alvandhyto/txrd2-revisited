// The sponsors in the save state: whose test the player may drive, and with whom there is a contract
// (docs/specs/sponsors.md §1).
#pragma once

#include "formats/race_table.hpp"
#include "save/save_state.hpp"

#include <vector>

namespace txrd2r {

class SponsorBook {
public:
    static constexpr int kSponsors = 40, kMostContracts = 16;
    static constexpr int kFirstDriver = 397, kFirstCar = 357; // of the ready-made cars: the rivals of the tests, the cars driven in them

    explicit SponsorBook(SaveState& save) : s_(save) {}

    std::vector<int> known() const { return numbers(kKnown); }
    std::vector<int> contracts() const { return numbers(kContracts); }
    bool contract(int sponsor) const;

    void sign(int sponsor);
    // The contract is over, and the sponsor's stickers come off the cars of the garage. (0x239AE0)
    void cancel(int sponsor, const RaceTables& tables);

private:
    static constexpr u32 kKnown = 0xCE4C, kContracts = 0xCE54, kEverSigned = 0xC20;

    std::vector<int> numbers(u32 at) const;

    SaveState& s_;
};

} // namespace txrd2r
