// The PARTS SHOP's rules (docs/specs/parts.md §7).
#include "game/parts_shop.hpp"

#include "formats/car_model.hpp"
#include "game/car_record.hpp"
#include "game/parts.hpp"
#include "save/save_state.hpp"

#include <algorithm>
#include <array>

namespace txrd2r {

namespace {

constexpr u32 kCarState = 0xC4;
constexpr int kTurboSection = 1;

bool two_axles(int section, int row) { return row == 0 && (section == kTireSection || section == kWheelSection); }

std::vector<u8> current_record(const SaveState& save)
{
    return save.current_car() >= 0 ? save.garage_record(save.current_car()) : std::vector<u8>{};
}

void write_record(SaveState& save, const std::vector<u8>& before, const std::vector<u8>& after)
{
    for (std::size_t o = 0; o < after.size() && o < before.size(); ++o)
        if (after[o] != before[o]) save.set_garage_record_byte(save.current_car(), static_cast<u32>(o), after[o]);
}

void put_away(SaveState& save, int part)
{
    if (part >= 0) save.set_part_count(part, save.part_count(part) + 1); // never above 99
}

// The rows a turbo kit empties when it changes: their parts go to the inventory.
void put_companions_away(SaveState& save, std::vector<u8>& rec)
{
    for (int row = 1; row < 4; ++row) {
        put_away(save, slot_part(rec, kTurboSection, row));
        take_off_part(rec, kTurboSection, row);
    }
}

} // namespace

bool shop_takes_car(const std::vector<u8>& rec) { return rec.size() > kCarState && rec[kCarState] == 0; }

std::vector<int> parts_for_sale(const SaveState& save, const std::vector<u8>& rec, int section, int row, int maker)
{
    std::vector<int> out;
    if (rec.size() <= kCarState) return out;
    const std::vector<int> cats = slot_categories(section, row);
    for (int id = 0; id < kPartCount; ++id) {
        const PartCode p = decode_part(id);
        if (!save.part_on_sale(id) || std::find(cats.begin(), cats.end(), p.category) == cats.end()) continue;
        if (p.category <= 3 && p.b != rec[0x0A]) continue;
        if ((p.category == 10 || p.category == 11) && p.b != rec[0x19]) continue;
        if (maker >= 0 && p.c != maker) continue;
        out.push_back(id);
    }
    return out;
}

int rim_maker(int design)
{
    // the last design of makers 1-11
    static constexpr std::array<int, 11> kLast{5, 15, 21, 26, 32, 36, 39, 43, 46, 51, 54};
    if (design < 0) return 0;
    const auto it = std::lower_bound(kLast.begin(), kLast.end(), design);
    return it == kLast.end() ? 0 : static_cast<int>(it - kLast.begin()) + 1;
}

std::vector<int> rims_for_sale(const SaveState& save, const PaintTable& paints, int maker)
{
    std::vector<int> out;
    for (int id = 0; id < kPartCount; ++id) {
        const PartCode p = decode_part(id);
        if (p.category != 39 || p.d == 0 || !save.part_on_sale(id)) continue;
        if (const Paint* rim = paints.paint(p.d); rim && rim_maker(static_cast<int>(rim->flag)) == maker) out.push_back(id);
    }
    return out;
}

PurchaseCheck check_purchase(const SaveState& save, const std::vector<u8>& rec, int section, int row, int part, u32 price,
                             bool takes)
{
    if (save.money() < price) return PurchaseCheck::NoMoney;
    if (save.part_count(part) >= SaveState::kMaxPartCount && !takes) return PurchaseCheck::TooMany;
    const PartCode p = decode_part(part);
    if (section == kTurboSection && row > 0 && p.d > rec[0x12]) return PurchaseCheck::AboveKit;
    if (section > 4) return PurchaseCheck::Fine;
    const PartCode on = decode_part(slot_part(rec, section, row));
    if (on.category < 0) return PurchaseCheck::Fine;
    // a muffler or an LSD of another kind isn't compared
    if ((section == 2 || section == 3) && on.category != p.category) return PurchaseCheck::Fine;
    return p.d == on.d ? PurchaseCheck::SameLevel : p.d < on.d ? PurchaseCheck::LowerLevel : PurchaseCheck::Fine;
}

void buy_part(SaveState& save, int part, u32 price)
{
    put_away(save, part);
    save.spend_money(price);
}

void buy_and_fit(SaveState& save, int section, int row, u32 price, const std::vector<std::pair<u32, u8>>& bytes)
{
    const std::vector<u8> before = current_record(save);
    if (before.size() <= kCarState) return;
    std::vector<u8> after = before;
    if (two_axles(section, row))
        for (int axle = 1; axle <= 2; ++axle) put_away(save, slot_part(before, section, axle));
    else
        put_away(save, slot_part(before, section, row));
    if (section == kTurboSection && row == 0) put_companions_away(save, after);
    for (const auto& [offset, value] : bytes)
        if (offset < after.size()) after[offset] = value;
    write_record(save, before, after);
    save.spend_money(two_axles(section, row) ? 2 * price : price);
}

u32 selling_price(const PartPrices& prices, int part)
{
    return static_cast<u32>(std::max(0.0f, static_cast<float>(prices.of(part)) * 0.6f));
}

void sell_owned(SaveState& save, int part, int count, u32 each)
{
    const int n = std::clamp(count, 0, save.part_count(part));
    save.set_part_count(part, save.part_count(part) - n);
    save.add_money(static_cast<u32>(n) * each);
}

void sell_fitted(SaveState& save, int section, int row, u32 price)
{
    const std::vector<u8> before = current_record(save);
    if (before.size() <= kCarState) return;
    std::vector<u8> after = before;
    if (section == kTurboSection && row == 0) put_companions_away(save, after);
    take_off_part(after, section, row);
    write_record(save, before, after);
    if (two_axles(section, row)) save.spend_money(price);
    save.add_money(price);
}

void fit_bolt_on_turbo(SaveState& save, u32 price)
{
    save.set_garage_record_byte(save.current_car(), kBoltOnTurboByte, 1);
    save.spend_money(price);
}

void take_bolt_on_turbo(SaveState& save)
{
    const std::vector<u8> before = current_record(save);
    if (before.size() <= kCarState) return;
    std::vector<u8> after = before;
    put_away(save, slot_part(before, kTurboSection, 0));
    put_companions_away(save, after);
    take_off_part(after, kTurboSection, 0);
    after[kBoltOnTurboByte] = 0;
    write_record(save, before, after);
    save.spend_money(kTakeTurboOffPrice);
}

} // namespace txrd2r
