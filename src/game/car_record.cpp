#include "game/car_record.hpp"

#include "base/ee_float.hpp"
#include "game/parts.hpp"
#include "save/save_state.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <array>
#include <cstring>

namespace txrd2r {

namespace {

constexpr std::size_t kState = 0xC4, kWear = 0xC8, kDeduction = 0xD0, kPaid = 0xD4;

i32 word_at(const std::vector<u8>& r, std::size_t at)
{
    return static_cast<i32>(static_cast<u32>(r[at]) | static_cast<u32>(r[at + 1]) << 8 | static_cast<u32>(r[at + 2]) << 16 |
                            static_cast<u32>(r[at + 3]) << 24);
}
void put_word(std::vector<u8>& r, std::size_t at, u32 v)
{
    for (std::size_t i = 0; i < 4; ++i) r[at + i] = static_cast<u8>(v >> (8 * i));
}
int car_of(const std::vector<u8>& r) { return r[8] | r[9] << 8; }

// The database's cylinder layouts 0–7 as a record's: 0 straight, 1 V, 2 horizontal, 3 rotary.
u8 engine_layout(const CarSpec& c)
{
    constexpr std::array<u8, 8> kLayout{0, 0, 0, 2, 2, 1, 1, 3};
    return c.cylinder_layout < kLayout.size() ? kLayout[c.cylinder_layout] : 0;
}

} // namespace

void set_record_car(std::vector<u8>& r, const CarDatabase& db, int id)
{
    const CarSpec* c = db.car(id);
    if (!c || r.size() < SaveState::kCarRecordBytes) return;
    r[8] = static_cast<u8>(id);
    r[9] = static_cast<u8>(id >> 8);
    r[0x0A] = r[0x19] = engine_layout(*c); // the engine's parts and the muffler
    if (r[kState] != 3) r[kState] = c->record_state;
    put_word(r, kPaid, c->price);
}

std::vector<u8> new_car_record(const CarDatabase& db, int id)
{
    std::vector<u8> r = empty_car_record();
    set_record_car(r, db, id);
    return r;
}

std::optional<PresetCars> PresetCars::load(const Vfs& vfs, std::string* error)
{
    auto data = vfs.load(kEntry, error);
    if (!data) return std::nullopt;
    return PresetCars(std::move(*data));
}

std::vector<u8> PresetCars::record(const CarDatabase& db, int n) const
{
    if (n < 0 || n >= count()) return {};
    const u8* p = data_.data() + static_cast<std::size_t>(n) * kSize + 76; // the part before holds the driver's data
    const auto half = [&](std::size_t at) { return static_cast<i16>(p[at] | p[at + 1] << 8); };
    const auto low = [&](std::size_t at) { return p[at]; };
    std::vector<u8> r = empty_car_record();
    const int id = half(0x124);
    const CarSpec* c = db.car(id);
    r[8] = p[0x124];
    r[9] = p[0x125];
    r[0] = r[2] = p[0x126]; // colour
    r[1] = r[3] = p[0x127];
    r[0x0A] = r[0x19] = c ? engine_layout(*c) : 0;

    // The parts: record byte, preset offset. Level and maker, or type and level, stand the other way round in a preset.
    static constexpr std::array<std::array<u8, 2>, 36> kParts{{
        {0x0B, 0x42}, {0x0C, 0x40}, {0x0D, 0x46}, {0x0E, 0x44}, {0x0F, 0x4A}, {0x10, 0x48}, {0x12, 0x4C}, {0x13, 0x50},
        {0x14, 0x4E}, {0x15, 0x54}, {0x16, 0x52}, {0x17, 0x58}, {0x18, 0x56}, {0x1A, 0x5A}, {0x1B, 0x5C}, {0x1E, 0x60},
        {0x1F, 0x62}, {0x20, 0x64}, {0x21, 0x66}, {0x22, 0x68}, {0x23, 0x6A}, {0x24, 0x6C}, {0x25, 0x70}, {0x26, 0x6E},
        {0x27, 0x72}, {0x28, 0x74}, {0x29, 0x76}, {0x2A, 0x78}, {0x2D, 0x7A}, {0x2E, 0x7C}, {0x2B, 0x7E}, {0x2C, 0x80},
        {0x2F, 0x82}, {0x30, 0x84}, {0x31, 0x86}, {0x32, 0x88},
    }};
    for (const auto& [to, from] : kParts) r[to] = low(from);
    const int design = half(0x5E); // the muffler's, 0–8, as its two bytes
    r[0x1C] = static_cast<u8>(design % 3);
    r[0x1D] = static_cast<u8>(design / 3);
    r[0x33] = low(0x8A);
    r[0x34] = low(0x8C);
    if (half(0x8E) > 0) { // FULL AERO, and its bonnet
        r[0x35] = 1;
        r[0x36] = static_cast<u8>(half(0x8E) - 1);
    }
    for (std::size_t i = 0; i < 9; ++i) r[0x37 + i] = low(0x90 + 2 * i);
    if (r[0x12] != 0 && c && c->aspiration == 0) r[0x11] = 1; // a turbo kit on a car without one: BOLT ON TURBO

    // The set-up (frontend.md §19.2)
    static constexpr std::array<std::array<u8, 2>, 24> kSettings{{
        {0x52, 0x0E}, {0x53, 0x10}, {0x54, 0x12}, {0x55, 0x14}, {0x56, 0x3C}, {0x57, 0x3E}, {0x58, 0x16}, {0x59, 0x18},
        {0x5A, 0x1A}, {0x5B, 0x1C}, {0x5C, 0x1E}, {0x5D, 0x20}, {0x5E, 0x22}, {0x5F, 0x24}, {0x60, 0x26}, {0x61, 0x28},
        {0x62, 0x2A}, {0x63, 0x2C}, {0x64, 0x2E}, {0x65, 0x30}, {0x66, 0x36}, {0x67, 0x38}, {0x69, 0x32}, {0x6A, 0x3A},
    }};
    for (const auto& [to, from] : kSettings) r[to] = low(from);
    r[0x40] = p[0x0C]; // the final gear, then gears 1–6
    r[0x41] = p[0x0D];
    for (std::size_t i = 0; i < 12; ++i) r[0x42 + i] = p[i];

    // Stickers: 16 bytes, then two groups of five places and numbers
    for (std::size_t i = 0; i < 16; ++i) r[0x6C + i] = low(0xA4 + 2 * i);
    for (std::size_t group = 0; group < 2; ++group)
        for (std::size_t k = 0; k < 5; ++k) {
            const std::size_t to = 0x7C + 32 * group + 6 * k, place = (group ? 0xF4 : 0xE0) + 4 * k,
                              number = (group ? 0xD6 : 0xCC) + 2 * k;
            for (std::size_t i = 0; i < 4; ++i) r[to + i] = p[place + i];
            r[to + 4] = p[number];
            r[to + 5] = p[number + 1];
        }
    r[0xBC] = p[0x120]; // the plate's design and characters
    for (std::size_t i = 0; i < 6; ++i) r[0xBD + i] = p[0x108 + 4 * i];
    return r;
}

int tuned_car_tier(u32 open_courses)
{
    int furthest = 0; // the last long course open
    for (int i = 0; i <= 10; ++i)
        if (open_courses >> i & 1) furthest = i;
    return furthest >= 10 ? 4 : furthest >= 8 ? 3 : furthest >= 5 ? 2 : furthest >= 2 ? 1 : 0;
}

std::vector<std::vector<u8>> tuned_car_stock(const PresetCars& presets, const CarDatabase& db, u32 open_courses)
{
    constexpr int kFirstPreset = 507;
    std::vector<std::vector<u8>> cars;
    for (int i = 0; i < kTunedCars; ++i) cars.push_back(presets.record(db, kFirstPreset + kTunedCars * tuned_car_tier(open_courses) + i));
    return cars;
}

std::optional<PartPrices> PartPrices::load(const Vfs& vfs, std::string* error)
{
    const auto data = vfs.load(kEntry, error);
    if (!data) return std::nullopt;
    std::vector<i32> prices(data->size() / 4);
    for (std::size_t i = 0; i < prices.size(); ++i) prices[i] = word_at(*data, 4 * i);
    return PartPrices(std::move(prices));
}

u32 car_price(const CarDatabase& db, const PartPrices& parts, const std::vector<u8>& r, PriceMode mode, bool with_parts, int day)
{
    if (r.size() < SaveState::kCarRecordBytes) return 0;
    const CarSpec* c = db.car(car_of(r));
    if (!c) return 0;
    float wear = 0;
    std::memcpy(&wear, r.data() + kWear, 4);

    // The parts on the car, each once however many wheels or tyres of it there are
    std::vector<int> fitted;
    if (with_parts || mode == PriceMode::Tuned) {
        fitted = fitted_parts(r);
        if (r[0x11] != 0) fitted.push_back(encode_part(4, 0, 0, 0, r[0x11]));
        std::sort(fitted.begin(), fitted.end());
        fitted.erase(std::unique(fitted.begin(), fitted.end()), fitted.end());
    }
    const auto parts_at = [&](double share) {
        i32 sum = 0;
        for (const int id : fitted) sum += static_cast<i32>(ee::mul_double(parts.of(id), share));
        return static_cast<u32>(sum);
    };
    switch (mode) {
    case PriceMode::Database: return c->price;
    case PriceMode::SaleDays: return dealer_price(c->price, day);
    case PriceMode::Used: return used_car_price(c->price, wear, 0) + parts_at(0.7);
    case PriceMode::UsedLess: return used_car_price(c->price, wear, 2) + parts_at(0.65);
    case PriceMode::Tuned: return static_cast<u32>(ee::mul(ee::toward_zero(c->price + parts_at(1)), 1.25f));
    case PriceMode::TradeIn: return trade_in_value(c->price, wear, word_at(r, kDeduction)) + parts_at(0.1);
    case PriceMode::Sale: return trade_in_value(c->price, wear, word_at(r, kDeduction)) + parts_at(0.125);
    case PriceMode::Paid: break;
    }
    return static_cast<u32>(word_at(r, kPaid));
}

namespace {

void settle_record(std::vector<u8>& r, const CarDatabase& db)
{
    const u32 paid = static_cast<u32>(word_at(r, kPaid));
    set_record_car(r, db, car_of(r));
    if (paid != 0) put_word(r, kPaid, paid);
}

} // namespace

bool buy_record(SaveState& save, const CarDatabase& db, std::vector<u8> r, bool make_current)
{
    if (r.size() < SaveState::kCarRecordBytes) return false;
    settle_record(r, db);
    return save.buy_car(r, make_current);
}

bool add_record(SaveState& save, const CarDatabase& db, std::vector<u8> r)
{
    if (r.size() < SaveState::kCarRecordBytes) return false;
    settle_record(r, db);
    return save.add_car(r);
}

void leave_garage(SaveState& save, const CarDatabase& db, int position)
{
    const SaveState::GarageCar g = save.garage_car(position);
    if (g.state == 2 && save.returns_to_stock(g.car)) {
        const CarSpec* c = db.car(g.car);
        if (c && c->special) save.set_in_special_stock(g.car, true);
        else save.set_in_stock(g.car, true);
    }
    save.remove_car(position);
}

void strip_parts(SaveState& save, int position)
{
    const std::vector<u8> worn = save.garage_record(position);
    std::vector<u8> bare = worn;
    take_off_all(bare);
    swap_inventory(save, worn, bare);
}

} // namespace txrd2r
