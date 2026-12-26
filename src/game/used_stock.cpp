#include "game/used_stock.hpp"

#include "base/c_random.hpp"
#include "base/log.hpp"
#include "game/car_record.hpp"
#include "game/parts.hpp"
#include "save/save_state.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <array>
#include <cstring>

namespace txrd2r {

namespace {

constexpr int kDayOfTier = 1, kDayOfMonth = 2;              // conditions of the calendar
constexpr int kLuckyPlace = 1, kNamedCar = 2;               // its rewards
enum : int { kOrdinary = 0, kLucky = 2, kNamed = 4, kNews = 6 }; // record +0xD8; one more: the parts cost nothing
constexpr int kSpecialPlace = 6;                            // the last place takes from the special set
constexpr int kStockCars = 264;

i32 word_at(const std::vector<u8>& d, std::size_t at)
{
    if (at + 4 > d.size()) return 0;
    return static_cast<i32>(static_cast<u32>(d[at]) | static_cast<u32>(d[at + 1]) << 8 | static_cast<u32>(d[at + 2]) << 16 |
                            static_cast<u32>(d[at + 3]) << 24);
}

// Mileage by wear / 5: a base and a range, for ordinary and named cars (0x3D93E0) and for lucky ones (0x3D9490)
constexpr std::array<std::array<int, 2>, 21> kMileage{{
    {3000, 1000},  {7000, 1000},  {11000, 4000}, {15000, 4000}, {19000, 4000}, {23000, 4000},  {27000, 4000},
    {31000, 4000}, {35000, 4000}, {39000, 4000}, {43000, 4000}, {47000, 4000}, {51000, 4000},  {55000, 4000},
    {59000, 4000}, {63000, 7000}, {67000, 13000}, {71000, 19000}, {75000, 25000}, {79000, 31000}, {83000, 47000}}};
constexpr std::array<std::array<int, 2>, 21> kLuckyMileage{{
    {2500, 500},   {5000, 500},   {10000, 2000}, {13000, 2000}, {15000, 2000}, {20000, 2000},  {25000, 2000},
    {29000, 2000}, {33000, 2000}, {37000, 2000}, {41000, 2000}, {44000, 2000}, {49000, 2000},  {52000, 2000},
    {56000, 2000}, {60000, 7000}, {63000, 10000}, {68000, 10000}, {71000, 10000}, {74000, 10000}, {79000, 10000}}};

void put_float(std::vector<u8>& r, std::size_t at, float v) { std::memcpy(r.data() + at, &v, 4); }

bool has_turbo(const std::vector<u8>& r, const CarSpec& c) { return r[0x11] == 1 || c.aspiration != 0; }
bool is_tyre(int category) { return category >= 25 && category <= 28; }

// Whether a random part of this category may be tried on the car
bool category_fits(int category, const std::vector<u8>& r, const CarSpec& c)
{
    if (category == 0 || category == 9 || category == 16 || category == 24) return false; // groups
    if (category >= 5 && category <= 8) return has_turbo(r, c);
    if (category >= 17 && category <= 19) return c.drive != 0; // the LSDs: not on an FF
    if (category >= 29 && category <= 38) return car_takes_part(c.dress_up_parts, category);
    return true;
}

// 0x187110 and 0x186EF0: the part's bytes, a tyre or a wheel on both axles
void put_part(std::vector<u8>& r, int id)
{
    const PartCode p = decode_part(id);
    if (p.category == 4) r[0x11] = static_cast<u8>(p.d);
    for (const auto& [at, value] : fit_part_bytes(0, 0, id)) r[at] = value;
}

// The rounds of random parts: how many go on
void fit_some_parts(std::vector<u8>& r, const SaveState& save, const CarSpec& c, int parts, u32& seed)
{
    constexpr int kMostTries = 10000; // the game goes on for ever when nothing is on sale; it never happens there
    for (int tries = 0; parts > 0 && tries < kMostTries; ++tries) {
        const int category = next_random(seed) % 40;
        if (!category_fits(category, r, c)) continue;
        const bool by_layout = (category >= 1 && category <= 3) || category == 10 || category == 11;
        std::vector<int> choice;
        for (int id = 0; id < kPartCount; ++id) {
            const PartCode p = decode_part(id);
            if (p.category == category && save.part_on_sale(id) && !(by_layout && p.b != r[0x0A])) choice.push_back(id);
        }
        if (choice.empty()) continue;
        put_part(r, choice[static_cast<std::size_t>(next_random(seed)) % choice.size()]);
        --parts;
    }
}

// 0x32DE50: the best part on sale of every kind, of a random maker or type
void fit_all_parts(std::vector<u8>& r, const SaveState& save, const CarSpec& c, u32& seed)
{
    for (int category = 1; category < 40; ++category) {
        if (category == 10 || category == 11 || (category >= 17 && category <= 19) || is_tyre(category)) continue; // in their groups
        // the group's kinds (muffler L / H, the LSDs, the tyres' compounds) are its first or second number
        const int kinds = category == 9 ? 2 : category == 16 ? 3 : category == 24 ? 4 : 1;
        const int leaf = kinds > 1 ? category + 1 : category;
        const PartSizes n = part_sizes(leaf);
        const int a = next_random(seed) % (category == 9 ? 2 : n.a);
        int b = next_random(seed) % (category == 16 || category == 24 ? kinds : n.b);
        const int maker = next_random(seed) % n.c;
        int level = n.d - 1;
        if (category >= 29 && category <= 38 && !category_fits(category, r, c)) continue;
        if (category == 4 && has_turbo(r, c)) continue;
        if (category >= 5 && category <= 8) {
            if (!has_turbo(r, c)) continue;
            if (category > 5) level = r[0x12]; // as the kit
        }
        if (category == 16 && c.drive == 0) continue;
        if (category <= 3 || category == 9) b = r[0x0A];
        const int top = category == 9    ? encode_part(10 + a, 0, b, maker, level)
                        : kinds > 1      ? encode_part(leaf + b, 0, 0, maker, level)
                                         : encode_part(category, a, b, maker, level);
        // down to the best one on sale, into the makers and kinds before it if need be
        const int first = encode_part(leaf, 0, 0, 0, 0);
        int id = top;
        while (id >= first && !save.part_on_sale(id)) --id;
        if (id >= first && first >= 0) put_part(r, id);
    }
}

} // namespace

std::vector<GameEvent> parse_events(const std::vector<u8>& data)
{
    std::vector<GameEvent> events;
    const i32 count = word_at(data, 0);
    for (i32 i = 0; i < count; ++i) {
        const std::size_t at = static_cast<std::size_t>(word_at(data, 4 + 4 * static_cast<std::size_t>(i)));
        const i32 conditions = word_at(data, at), rewards = word_at(data, at + 4);
        if (conditions < 0 || rewards < 0 || at + 12 + 8 * static_cast<std::size_t>(conditions + rewards) > data.size()) return {};
        GameEvent e;
        e.need = word_at(data, at + 8);
        for (i32 k = 0; k < conditions + rewards; ++k) {
            const std::size_t o = at + 12 + 8 * static_cast<std::size_t>(k);
            const GameEvent::Item item{word_at(data, o), word_at(data, o + 4) & 0xFFFF, word_at(data, o + 4) >> 16 & 0xFFFF};
            (k < conditions ? e.conditions : e.rewards).push_back(item);
        }
        events.push_back(std::move(e));
    }
    return events;
}

std::optional<UsedCarCalendar> UsedCarCalendar::load(const Vfs& vfs, std::string* error)
{
    const auto events = vfs.load(kEvents, error);
    const auto cars = events ? vfs.load(kCars, error) : std::nullopt;
    if (!cars) return std::nullopt;
    UsedCarCalendar c;
    c.events_ = parse_events(*events);
    for (std::size_t at = 0; at + 4 <= cars->size(); at += 4)
        c.cars_.emplace_back(word_at(*cars, at) & 0xFFFF, word_at(*cars, at) >> 16 & 0xFFFF);
    return c;
}

std::vector<UsedCarCalendar::Offer> UsedCarCalendar::offers(int tier, int day) const
{
    const int of_month = (std::min(day, 999) - 1) % 28 + 1;
    std::vector<Offer> v;
    for (const GameEvent& e : events_) {
        // every event with these rewards asks for the tier and the day of the month, both
        const bool today = std::all_of(e.conditions.begin(), e.conditions.end(), [&](const GameEvent::Item& c) {
            return (c.kind == kDayOfTier && c.a == tier) || (c.kind == kDayOfMonth && c.a == of_month);
        });
        if (!today) continue;
        for (const GameEvent::Item& r : e.rewards) {
            if (r.kind == kLuckyPlace) v.push_back({r.a, -1, 0});
            if (r.kind == kNamedCar && r.b < static_cast<int>(cars_.size()))
                v.push_back({r.a, cars_[static_cast<std::size_t>(r.b)].first, cars_[static_cast<std::size_t>(r.b)].second});
        }
    }
    return v;
}

void next_used_stock(SaveState& save, const CarDatabase& db, const UsedCarCalendar& calendar, u32& seed)
{
    const int tier = tuned_car_tier(save.unlocked_courses()) + 1;
    constexpr std::array<int, 5> kParts{2, 2, 3, 3, 4}; // by tier
    const std::vector<UsedCarCalendar::Offer> offers = calendar.offers(tier, save.day());
    for (int place = 0; place < SaveState::kUsedSlots; ++place) {
        std::vector<u8> r = empty_car_record();
        r.resize(SaveState::kUsedRecordBytes, 0);
        r[SaveState::kUsedPlace] = static_cast<u8>(place);
        int days = next_random(seed) % 4 + 3;
        const bool special = place == kSpecialPlace;
        if (special) days = 2;
        std::vector<int> pool;
        for (int id = 0; id < kStockCars; ++id)
            if (special ? save.in_special_stock(id) : save.in_stock(id)) pool.push_back(id);
        const int draw = next_random(seed);
        if (pool.empty()) continue; // ours: the game would take a car that isn't there
        set_record_car(r, db, pool[static_cast<std::size_t>(draw) % pool.size()]);
        const CarSpec* c = db.car(r[8] | r[9] << 8);
        if (!c || c->record_state == 2) continue;

        int kind = kOrdinary;
        for (const auto& offer : offers) {
            if (offer.place != place) continue;
            if (offer.car >= 0) {
                set_record_car(r, db, offer.car);
                days = offer.days;
                kind = kNamed;
            } else if (next_random(seed) % 10 == 0) {
                days = next_random(seed) % 3 + 1;
                kind = kLucky;
            }
        }
        if (kind == kOrdinary) {
            save.set_used_days(place, save.used_days(place) - 1);
            if (save.used_days(place) > 0) continue; // the car there stays
        }
        c = db.car(r[8] | r[9] << 8);
        if (!c) continue;
        if (!special) {
            const int wear = next_random(seed) % 100 + 1;
            const auto& [base, range] = (kind == kLucky ? kLuckyMileage : kMileage)[static_cast<std::size_t>(wear / 5)];
            put_float(r, 0xC8, static_cast<float>(wear));
            put_float(r, 0xCC, static_cast<float>(base + next_random(seed) % range));
        }
        if (next_random(seed) % 300 == 0) {
            fit_all_parts(r, save, *c, seed);
            if (++kind != kNamed + 1) days = 1;
        } else {
            fit_some_parts(r, save, *c, kParts[static_cast<std::size_t>(tier - 1)], seed);
        }
        // inter cooler, turbine and air cleaner no better than the turbo kit, and without a maker when they are NORMAL
        for (const std::size_t at : {0x13u, 0x15u, 0x17u}) {
            r[at] = std::min(r[at], r[0x12]);
            if (r[at] == 0) r[at + 1] = 0;
        }
        r[SaveState::kUsedKind] = static_cast<u8>(kind);
        save.set_used_days(place, days);
        save.put_used_car(r);
        // the news show finds the car by its place
        if (kind != kOrdinary && kind != kNamed && kind != kNews) save.add_event({SaveState::kEventUsedCar, kind, place, {}});
    }
}

} // namespace txrd2r
