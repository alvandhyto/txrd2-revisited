#include "game/car_panels.hpp"

#include "formats/car_db.hpp"
#include "formats/car_model.hpp"
#include "formats/text.hpp"
#include "game/parts.hpp"
#include "game/tuned_spec.hpp"
#include "menu/screen_view.hpp"
#include "menu/text_draw.hpp"
#include "render/car_scene.hpp"
#include "render/renderer2d.hpp"
#include "save/save_state.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace txrd2r {

namespace {

// STATE CAR's SPEC sheet: values in texts 0-12, labels 3610-3622 in texts 13-25 (palette 4).
constexpr u32 kSpecLabel = 3610, kStateName = 3623, kEngineName = 3627, kNa = 3635, kTurbo = 3642, kDays = 3644,
              kDriveName = 841, kNumberSpace = 812, kMilesUnit = 778, kNoValue = 878, kPurchaseDate = 3631, kDistance = 756;
constexpr u32 kValuePalette = 4, kTitlePalette = 5; // EQUIPMENT: values navy, section titles (0x222F10 / 0x222C50)
constexpr float kEquipGroupY = 96;                  // group 235 of 19,538
constexpr u32 kSortFormat = 863;                    // "{string} {string}"

constexpr i32 kOpacityProperty = 15, kPaletteProperty = 23;

constexpr u32 kLogoEntry = 19724, kLogoCount = 220;
constexpr float kLogoX = 440, kLogoY = 56; // [C: real-game screenshots 2026-12-20]

std::vector<u16> operator+(std::vector<u16> a, const std::vector<u16>& b)
{
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

// 0x31A1C0: a wheel by its paint-table id: NORMAL for 0, else its design's name (2348 + design) and its number
// among the ids of that design (counted from the first, ids 1-162).
std::vector<u16> wheel_name(const TextBank& bank, const PaintTable* paints, int id)
{
    if (id <= 0 || !paints) return bank.string(2347);
    const Paint* p = paints->paint(id);
    if (!p) return bank.string(2347);
    int first = id;
    for (int k = 1; k < id; ++k)
        if (const Paint* q = paints->paint(k); q && q->flag == p->flag) {
            first = k;
            break;
        }
    std::vector<u16> t = bank.string(2348u + static_cast<u32>(p->flag));
    const auto n = ascii_to_glyphs(" " + std::to_string(id - first + 1));
    t.insert(t.end(), n.begin(), n.end());
    return t;
}

} // namespace

// §15.7 (0x2BE380): the SPEC sheet. Weight, intake, power and torque are the car's with its parts
// (0x31D8E0, 0x31C380, 0x31D1D0, 0x31CE30, 0x31CA30, 0x31C690; parts.md §6).
void fill_spec_sheet(ScreenView& v, const TextBank& bank, const CarDatabase& db, const std::vector<u8>& rec, SpecSheetFor who,
                     bool metric)
{
    const bool dealers = who == SpecSheetFor::DealersCar;
    if (rec.size() < SaveState::kCarRecordBytes) return;
    const SaveState::GarageCar g = SaveState::record_car(rec);
    for (int i = 0; i < (dealers ? 11 : 13); ++i) v.set_text(v.item_by_id(13 + i), bank.string(kSpecLabel + static_cast<u32>(i)), 4);
    const CarSpec* c = db.car(g.car);
    if (!c) return;
    const TunedSpec tuned = tuned_spec(*c, rec);
    const bool turbo = c->aspiration || (rec.size() > 0x11 && rec[0x11]);
    // values in palette 0 (0x222E40 with palette arguments 0): strings 757-762
    const auto fmt = [&](u32 sid, std::vector<TextArg> args) { return format_text(bank.string(sid), args); };
    const auto n = [](long x) { return TextArg::num(static_cast<int>(x)); };
    v.set_text(v.item_by_id(0), bank.string(c->maker));
    v.set_text(v.item_by_id(1), bank.string(kCarNameFirstString + static_cast<u32>(g.car)));
    v.set_text(v.item_by_id(2), bank.string(kCarModelFirstString + static_cast<u32>(g.car)));
    v.set_text(v.item_by_id(3), bank.string(kStateName + static_cast<u32>(std::clamp(g.state, 0, 3))));
    v.set_text(v.item_by_id(4), bank.string(kDriveName + std::min<u32>(c->drive, 4)));
    v.set_text(v.item_by_id(5), fmt(757, {n(static_cast<long>(tuned.weight)), n(0)}));
    v.set_text(v.item_by_id(6), bank.string(kEngineName + static_cast<u32>(std::clamp(g.engine, 0, 3))));
    v.set_text(v.item_by_id(7), fmt(758, {n(c->displacement), n(0)}));
    v.set_text(v.item_by_id(8), bank.string(turbo ? kTurbo : kNa));
    v.set_text(v.item_by_id(9), fmt(760, {n(static_cast<long>(tuned.power)), n(0), n(0), n(static_cast<long>(tuned.power_rpm)), n(0)}));
    const long tenths = static_cast<long>(tuned.torque_tenths);
    v.set_text(v.item_by_id(10), fmt(762, {n(tenths / 10), n(tenths % 10), n(0), n(0), n(static_cast<long>(tuned.torque_rpm)), n(0)}));
    if (dealers) return; // no purchase date, no mileage
    if (who == SpecSheetFor::TradeIn) {
        const bool rival = g.state == 3;
        v.set_text(v.item_by_id(11), rival ? bank.string(kNoValue) : fmt(kPurchaseDate, {n(g.deduction)}));
        // The original writes the km that the record has and calls them miles.
        v.set_text(v.item_by_id(12), rival    ? bank.string(kNoValue)
                                     : metric ? ascii_to_glyphs(std::to_string(shown_mileage(g.mileage, true)) + "km")
                                              : fmt(kDistance, {n(static_cast<long>(g.mileage)), n(0)}));
        return;
    }
    const auto num = [](long x) { return ascii_to_glyphs(std::to_string(x)); };
    // 11 and 12 aren't shown for RIVAL cars (state 3)
    v.set_text(v.item_by_id(11), g.state == 3 ? std::vector<u16>{}
                                              : format_text(bank.string(kNumberSpace), {TextArg::num(g.deduction)}) +
                                                    bank.string(kDays));
    v.set_text(v.item_by_id(12), g.state == 3 ? std::vector<u16>{}
                                              : num(shown_mileage(g.mileage, metric)) + (metric ? ascii_to_glyphs("km") : bank.string(kMilesUnit)));
}

// §15.9 (0x2BDAC0 and the text builders 0x31A1C0-0x31AD20): the EQUIPMENT sheet from the car's record.
void fill_equipment_sheet(ScreenView& v, const TextBank& bank, const CarDatabase& db, const PaintTable* paints,
                          const std::vector<u8>& rec, int page)
{
    if (rec.size() < SaveState::kCarRecordBytes) return;
    const CarSpec* c = db.car(SaveState::record_car(rec).car);
    if (!c) return;
    const auto at = [&](int o) { return static_cast<int>(static_cast<std::int8_t>(rec[static_cast<std::size_t>(o)])); };
    const auto str = [&](u32 id) { return bank.string(id); };
    const std::vector<u16> space = str(814);
    const auto join = [&](std::vector<u16> a, const std::vector<u16>& b) {
        a.insert(a.end(), space.begin(), space.end());
        a.insert(a.end(), b.begin(), b.end());
        return a;
    };
    // 0x31AD20: a part's state by category
    const auto state = [&](int cat, int x) -> u32 {
        switch (cat) {
        case 25: case 26: case 27: case 28: return x ? 2446u + static_cast<u32>(x) : 2465u;
        case 29: case 33: case 34: case 35: case 38: return x ? 2466u : 2465u;
        case 30: case 31: return x == 2 ? 2464u : x == 1 ? 2446u : 2465u;
        case 32: return x ? 2481u + static_cast<u32>(x) : 2465u;
        case 36: return x ? 2457u + static_cast<u32>(x) : 2465u;
        default: return 2446u + static_cast<u32>(std::max(x, 0)); // NORMAL, LEVEL n
        }
    };
    // engine layout prefix S- / V- / H- / R- (0x31A680, 0x31A530)
    const auto prefix = [&](int layout) -> std::vector<u16> {
        static constexpr u32 kPrefix[4] = {2498, 2500, 2499, 2501};
        return layout >= 0 && layout < 4 ? str(kPrefix[layout]) : std::vector<u16>{};
    };
    const auto maker_level = [&](int maker_base, int maker, int level, int cat) {
        return level > 0 ? join(str(static_cast<u32>(maker_base + maker)), str(state(cat, level))) : str(state(cat, 0));
    };
    const auto value = [&](i32 item, std::vector<u16> t) { v.set_text(v.item_by_id(item), std::move(t), kValuePalette); };
    const auto label = [&](i32 item, std::vector<u16> t) { v.set_text(v.item_by_id(item), std::move(t), 0); };
    const auto title = [&](i32 item, u32 a, int b) {
        v.set_text(v.item_by_id(item), b < 0 ? str(a)
                                             : format_text(str(kSortFormat), {TextArg::str(str(a)),
                                                                              TextArg::str(str(static_cast<u32>(b)))}),
                   kTitlePalette);
    };
    // ENGINE TUNE
    title(19, 3633, 3641);
    for (int i = 0; i < 3; ++i) {
        std::vector<u16> l = prefix(at(0x0A));
        const auto name = str(2407u + static_cast<u32>(i));
        l.insert(l.end(), name.begin(), name.end());
        label(2 * i, std::move(l));
        value(2 * i + 1, maker_level(2469, at(0x0C + 2 * i), at(0x0B + 2 * i), 1));
    }
    // TURBO TUNE; "----" (880) for a car without a turbo (0x31C380)
    title(48, 3642, 3641);
    for (int i = 0; i < 4; ++i) label(23 + 2 * i, str(2411u + static_cast<u32>(i)));
    if (!c->aspiration && at(0x11) == 0) {
        for (int i = 0; i < 4; ++i) value(24 + 2 * i, str(880));
    } else {
        value(24, str(state(5, at(0x12))));
        for (int i = 0; i < 3; ++i) value(26 + 2 * i, maker_level(2474, at(0x14 + 2 * i), at(0x13 + 2 * i), 5));
    }
    // POWER TUNE: the muffler (S-MUFFLER; L / H LEVEL n), cooling module, ROM
    title(70, 3636, 3641);
    {
        std::vector<u16> l = prefix(at(0x19));
        const auto m = str(2415);
        l.insert(l.end(), m.begin(), m.end());
        label(52, std::move(l));
        const int kind = at(0x1A), level = at(0x1B);
        const std::vector<u16> lh = kind == 1 ? str(2468) : kind == 0 ? str(2467) : std::vector<u16>{};
        value(53, level > 0 ? join(lh, str(state(9, level))) : str(state(9, 0)));
    }
    label(54, str(2418));
    label(56, str(2419));
    value(55, str(state(12, at(0x1E))));
    value(57, str(state(13, at(0x1F))));
    // POWER TRAIN
    title(104, 3636, 3640);
    static constexpr u32 kTrainNames[5] = {2420, 2421, 2422, 2426, 2427};
    for (int i = 0; i < 5; ++i) label(74 + 2 * i, str(kTrainNames[i]));
    value(75, str(state(14, at(0x20))));
    value(77, str(state(15, at(0x21))));
    value(79, at(0x23) > 0 ? join(str(2479u + static_cast<u32>(std::max(at(0x22), 0))), str(state(16, at(0x23))))
                           : str(state(16, 0))); // LSD: 1WAY / 1.5WAY / 2WAY LEVEL n
    value(81, str(state(20, at(0x24))));
    value(83, str(state(21, at(0x25))));
    // BODY TUNE
    title(120, 3632, 3641);
    label(108, str(2428));
    label(110, str(2429));
    value(109, str(state(22, at(0x27))));
    value(111, str(state(23, at(0x28))));
    // TIRE (0x31A3A0: SPORTS / RACING / WET / SPIKE LEVEL n) and WHEEL (0x31A1C0: the design's name and its number)
    title(136, 3639, -1);
    title(152, 3643, -1);
    for (int i = 0; i < 2; ++i) {
        label(124 + 2 * i, str(796u + static_cast<u32>(i)));
        label(140 + 2 * i, str(796u + static_cast<u32>(i)));
        const int type = at(0x29 + 4 * i), level = at(0x2A + 4 * i);
        value(125 + 2 * i, level > 0 ? join(str(2493u + static_cast<u32>(std::max(type, 0))), str(2446u + static_cast<u32>(level)))
                                     : str(2446));
        value(141 + 2 * i, wheel_name(bank, paints, rec[static_cast<std::size_t>(0x2B + 4 * i)]));
    }
    // DRESS UP PARTS
    title(216, 3634, -1);
    static constexpr int kDressOffset[10] = {0x31, 0x32, 0x33, 0x34, 0x35, 0x37, 0x38, 0x39, 0x3D, 0x3F};
    for (int i = 0; i < 10; ++i) {
        label(156 + 2 * i, str(2435u + static_cast<u32>(i)));
        value(157 + 2 * i, str(state(29 + i, at(kDressOffset[i]))));
    }
    // the page: group 235 moved up by the page's section (§15.9)
    static constexpr float kPageTop[4] = {0, 216, 456, 672};
    v.set_property(v.item_by_id(235), 3, kEquipGroupY - kPageTop[page]);
    // the page arrows: up (228) but on the first page, down (229) but on the last (0x2BDAC0)
    v.set_visible(v.item_by_id(228), page > 0);
    v.set_visible(v.item_by_id(229), page < 3);
    // the scroll thumb (items 230, 231 of group 238): a quarter of the 224-px track per page [C by eye: the
    // screenshots' thumb at 120, 176, 232, 288]
    for (i32 id : {230, 231}) {
        v.set_property(v.item_by_id(id), 3, 32.0f + 56.0f * static_cast<float>(page));
        v.set_property(v.item_by_id(id), 13, 56.0f / 16.0f);
    }
    // the ENGINE TUNE and TURBO TUNE badges (items 18, 47): picture 2 "CRITICAL!!" for a full matching set,
    // 3 "MODERATE!" for a near one, none otherwise (0x35FE70, 0x35FBC0; §15.10)
    const auto badge = [&](i32 item, int status) {
        v.set_visible(v.item_by_id(item), status > 0);
        if (status > 0) v.set_property(v.item_by_id(item), 0, status == 2 ? 2.0f : 3.0f);
    };
    const auto bytes = [&](int base) {
        std::array<int, 6> b{};
        for (int k = 0; k < 6; ++k) b[static_cast<std::size_t>(k)] = rec[static_cast<std::size_t>(base + 1 + k)];
        return b;
    };
    badge(18, parts_set_status(at(0x0A), bytes(0x0A), false));
    badge(47, parts_set_status(at(0x0A), bytes(0x12), true));
}

void fill_state_car(ScreenView& spec, ScreenView& equipment, ScreenView& tabs, const TextBank& bank, const CarDatabase& db,
                    const PaintTable* paints, const std::vector<u8>& record, SpecSheetFor who, int page, bool metric)
{
    // 33 is the panel of eleven rows, 34 the one of thirteen
    spec.set_visible(spec.item_by_id(33), who == SpecSheetFor::DealersCar);
    spec.set_visible(spec.item_by_id(34), who != SpecSheetFor::DealersCar);
    for (const i32 id : {11, 12, 24, 25}) spec.set_text(spec.item_by_id(id), {});
    fill_spec_sheet(spec, bank, db, record, who, metric);
    fill_equipment_sheet(equipment, bank, db, paints, record, std::max(page, 0));
    tabs.set_property(tabs.item_by_id(1), kPaletteProperty, page < 0 ? 1.0f : 0.0f);
    tabs.set_property(tabs.item_by_id(2), kPaletteProperty, page < 0 ? 0.0f : 1.0f);
    // a car in another state than NORMAL doesn't show its equipment
    tabs.set_property(tabs.item_by_id(2), kOpacityProperty, who != SpecSheetFor::DealersCar && record[0xC4] != 0 ? 0.3f : 1.0f);
}

long shown_mileage(float km, bool metric) { return static_cast<long>(metric ? km : km / 1.609344f); }

std::vector<TextArg> car_name_args(const TextBank& bank, const CarDatabase& db, const std::vector<u8>& record)
{
    const int id = SaveState::record_car(record).car;
    const CarSpec* c = db.car(id);
    if (!c) return {};
    return {TextArg::str(bank.string(c->maker)), TextArg::str(bank.string(kCarNameFirstString + static_cast<u32>(id))),
            TextArg::str(bank.string(kCarModelFirstString + static_cast<u32>(id)))};
}

// 0x21E980. A row of dots (items 4-23), here the 20 around the cursor [I: how the game pages them isn't traced].
void fill_car_selector(ScreenView& v, int cursor, int count, int& first)
{
    char buf[32];
    std::snprintf(buf, sizeof buf, "No.%2d/%2d", count > 0 ? cursor + 1 : 0, count);
    v.set_text(v.item_by_id(45), ascii_to_glyphs(buf));
    v.set_visible(v.item_by_id(46), count > 1); // the arrows, with more than one car
    if (cursor < first) first = cursor;
    if (cursor >= first + kCarSelectorDots) first = cursor - kCarSelectorDots + 1;
    for (int i = 0; i < kCarSelectorDots; ++i) {
        const std::size_t dot = v.item_by_id(4 + i);
        v.set_visible(dot, first + i < count);
        v.set_property(dot, 23, first + i == cursor ? 1.0f : 0.0f);
    }
    for (const i32 id : {49, 2, 3}) v.set_visible(v.item_by_id(id), false);
}

void fill_colour_swatches(ScreenView& v, const CarSpec* car)
{
    constexpr i32 kColour = 25;
    const auto swatches = v.children(v.item_by_id(64));
    for (std::size_t i = 0; i < swatches.size(); ++i) {
        const bool there = car && i < car->dealer_colours.size();
        v.set_visible(swatches[i], there);
        if (!there) continue;
        const auto halves = v.children(swatches[i]);
        for (std::size_t k = 0; k < 2 && k < halves.size(); ++k) {
            const PaintColour& p = car->dealer_colours[i][k];
            float rgb[3];
            paint_to_rgb(p.hue, p.saturation, p.value, rgb);
            u32 packed = 0;
            for (const float channel : rgb) packed = packed << 8 | static_cast<u32>(std::clamp(channel, 0.0f, 1.0f) * 255.0f + 0.001f);
            v.set_property(halves[k], kColour, static_cast<float>(packed));
        }
    }
    v.set_visible(v.item_by_id(62), false);
}

void CarLogo::load(const Vfs& vfs)
{
    std::string error;
    offset_ = -1;
    if (const auto data = vfs.load(kLogoEntry, &error))
        for (std::size_t o = 0; o + 4 <= data->size(); o += 16)
            if (std::memcmp(data->data() + o, "TIM2", 4) == 0) {
                offset_ = static_cast<long long>(o);
                break;
            }
}

void CarLogo::draw(Renderer2D& r, int car) const
{
    if (offset_ < 0 || car < 0) return;
    const u32 picture = std::min(static_cast<u32>(car), kLogoCount - 1);
    if (const Texture* t = r.texture(PictureRef{kLogoEntry, static_cast<u32>(offset_), picture, 0}, false))
        r.draw(*t, kLogoX, kLogoY);
}

} // namespace txrd2r
