#include "game/sponsors.hpp"

#include <algorithm>

namespace txrd2r {

std::vector<int> SponsorBook::numbers(u32 at) const
{
    std::vector<int> all;
    for (int i = 0; i < kSponsors; ++i)
        if (s_.word(at + 4u * static_cast<u32>(i >> 5)) >> (i & 31) & 1u) all.push_back(i);
    return all;
}

bool SponsorBook::contract(int sponsor) const { return std::ranges::count(contracts(), sponsor) > 0; }

void SponsorBook::sign(int sponsor)
{
    if (sponsor < 0 || sponsor >= kSponsors) return;
    const u32 at = kContracts + 4u * static_cast<u32>(sponsor >> 5);
    s_.set_word(at, s_.word(at) | 1u << (sponsor & 31));
    s_.set_word(kEverSigned, s_.word(kEverSigned) + 1);
}

void SponsorBook::cancel(int sponsor, const RaceTables& tables)
{
    if (sponsor < 0 || sponsor >= kSponsors) return;
    const u32 at = kContracts + 4u * static_cast<u32>(sponsor >> 5);
    s_.set_word(at, s_.word(at) & ~(1u << (sponsor & 31)));
    if (sponsor >= static_cast<int>(tables.sponsors.size())) return;

    constexpr u32 kStickersOnCar = 0x6C, kPlaces = 16;
    const u8 sticker = static_cast<u8>(tables.sponsors[static_cast<std::size_t>(sponsor)].sticker);
    const int cars = static_cast<int>(s_.garage_slots().size());
    for (int car = 0; car < cars; ++car) {
        const std::vector<u8> record = s_.garage_record(car);
        for (u32 place = 0; place < kPlaces; ++place)
            if (record.at(kStickersOnCar + place) == sticker) s_.set_garage_record_byte(car, kStickersOnCar + place, 0xFF);
    }
}

} // namespace txrd2r
