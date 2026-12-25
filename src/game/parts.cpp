// Tuning parts (docs/specs/parts.md).
#include "game/parts.hpp"

#include "formats/car_model.hpp"
#include "formats/text.hpp"
#include "save/save_state.hpp"

#include <algorithm>
#include <cstdint>
#include <string>

namespace txrd2r {

namespace {

// parts.md §1: per category, the first id and the four sizes (the table at 0x3E02B0). Group categories (0, 9, 16,
// 24) and the unused ones are left at zero sizes: no id decodes to them.
struct Category {
    int first;
    int n[4];
};
constexpr Category kCategories[40] = {
    {0, {0, 0, 0, 0}},     {0, {1, 4, 5, 6}},     {120, {1, 4, 5, 6}},   {240, {1, 4, 5, 6}},   {360, {1, 1, 1, 2}},
    {362, {1, 1, 1, 6}},   {368, {1, 1, 5, 6}},   {398, {1, 1, 5, 6}},   {428, {1, 1, 5, 6}},   {458, {0, 0, 0, 0}},
    {458, {1, 4, 1, 6}},   {482, {1, 4, 1, 6}},   {506, {1, 1, 1, 6}},   {512, {1, 1, 1, 6}},   {518, {1, 1, 1, 6}},
    {524, {1, 1, 1, 6}},   {530, {0, 0, 0, 0}},   {530, {1, 1, 1, 4}},   {534, {1, 1, 1, 4}},   {538, {1, 1, 1, 4}},
    {542, {1, 1, 1, 6}},   {548, {1, 1, 1, 6}},   {554, {1, 1, 1, 6}},   {560, {1, 1, 1, 6}},   {566, {0, 0, 0, 0}},
    {566, {1, 1, 1, 6}},   {572, {1, 1, 1, 6}},   {578, {1, 1, 1, 6}},   {584, {1, 1, 1, 6}},   {590, {1, 1, 1, 2}},
    {592, {1, 1, 1, 3}},   {595, {1, 1, 1, 3}},   {598, {1, 1, 1, 4}},   {602, {1, 1, 1, 2}},   {604, {1, 1, 1, 2}},
    {606, {1, 1, 1, 2}},   {608, {1, 1, 1, 5}},   {613, {1, 1, 1, 4}},   {617, {1, 1, 1, 2}},   {619, {1, 1, 1, 163}},
};

int category_size(const Category& c) { return c.n[0] * c.n[1] * c.n[2] * c.n[3]; }

std::vector<u16> operator+(std::vector<u16> a, const std::vector<u16>& b)
{
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

constexpr u32 kSpace = 814, kNameBase = 2406, kMuffler = 2415, kLsd = 2422, kEngineMakers = 2469,
              kTurboMakers = 2474, kMufflerKind = 2467, kLsdKind = 2479, kWheelNormal = 2347, kWheelDesign = 2348;
// the layout prefixes S- / V- / H- / R- by layout 0-3 (0x319C50)
constexpr u32 kPrefix[4] = {2498, 2500, 2499, 2501};

} // namespace

PartCode decode_part(int id)
{
    PartCode p;
    for (int k = 1; k < 40; ++k) {
        const Category& c = kCategories[k];
        const int size = category_size(c);
        if (size == 0 || id < c.first || id >= c.first + size) continue;
        const int r = id - c.first;
        p.category = k;
        p.a = (r / (c.n[1] * c.n[2] * c.n[3])) % c.n[0];
        p.b = (r / (c.n[2] * c.n[3])) % c.n[1];
        p.c = (r / c.n[3]) % c.n[2];
        p.d = r % c.n[3];
        return p;
    }
    return p;
}

int encode_part(int category, int a, int b, int c, int d)
{
    if (category < 1 || category >= 40) return -1;
    const Category& k = kCategories[category];
    if (category_size(k) == 0) return -1;
    const int v[4] = {a, b, c, d};
    for (int i = 0; i < 4; ++i)
        if (v[i] < 0 || v[i] >= k.n[i]) return -1;
    return k.first + ((a * k.n[1] + b) * k.n[2] + c) * k.n[3] + d;
}

PartSizes part_sizes(int category)
{
    if (category < 0 || category >= 40) return {};
    const Category& k = kCategories[category];
    return {k.n[0], k.n[1], k.n[2], k.n[3]};
}

u32 part_state_string(int category, int x)
{
    switch (category) {
    case 25: case 26: case 27: case 28: return x ? 2446u + static_cast<u32>(x) : 2465u;
    case 29: case 33: case 34: case 35: case 38: return x ? 2466u : 2465u;
    case 30: case 31: return x == 2 ? 2464u : x == 1 ? 2446u : 2465u;
    case 32: return x ? 2481u + static_cast<u32>(x) : 2465u;
    case 36: return x ? 2457u + static_cast<u32>(x) : 2465u;
    default: return 2446u + static_cast<u32>(std::max(x, 0)); // NORMAL, LEVEL n
    }
}

std::vector<u16> part_name(const TextBank& bank, int id)
{
    const PartCode p = decode_part(id);
    if (p.category < 0) return {};
    const auto prefix = [&](int layout) {
        return layout >= 0 && layout < 4 ? bank.string(kPrefix[layout]) : std::vector<u16>{};
    };
    switch (p.category) {
    case 1: case 2: case 3: return prefix(p.b) + bank.string(kNameBase + static_cast<u32>(p.category));
    case 10: case 11: return prefix(p.b) + bank.string(kMuffler);
    case 17: case 18: case 19: return bank.string(kLsd);
    default: return bank.string(kNameBase + static_cast<u32>(p.category));
    }
}

std::vector<u16> wheel_text(const TextBank& bank, const PaintTable* paints, int wheel)
{
    const Paint* p = paints && wheel > 0 ? paints->paint(wheel) : nullptr;
    if (!p) return bank.string(kWheelNormal);
    int first = wheel;
    for (int k = 1; k < wheel; ++k)
        if (const Paint* q = paints->paint(k); q && q->flag == p->flag) {
            first = k;
            break;
        }
    return bank.string(kWheelDesign + static_cast<u32>(p->flag)) + ascii_to_glyphs(" " + std::to_string(wheel - first + 1));
}

std::vector<u16> part_value(const TextBank& bank, const PaintTable* paints, int id)
{
    const PartCode p = decode_part(id);
    if (p.category < 0) return {};
    const auto state = [&](int x) { return bank.string(part_state_string(p.category, x)); };
    const auto with = [&](u32 first) {
        return p.d > 0 ? bank.string(first) + bank.string(kSpace) + state(p.d) : state(p.d);
    };
    switch (p.category) {
    case 1: case 2: case 3: return with(kEngineMakers + static_cast<u32>(p.c));
    case 6: case 7: case 8: return with(kTurboMakers + static_cast<u32>(p.c));
    case 10: case 11: return with(kMufflerKind + static_cast<u32>(p.category - 10));
    case 17: case 18: case 19: return with(kLsdKind + static_cast<u32>(p.category - 17));
    case 29: case 33: case 34: case 35: case 38: return state(0);
    case 39: return wheel_text(bank, paints, p.d);
    default: return state(p.d);
    }
}

std::vector<u16> part_words(const TextBank& bank, const PaintTable* paints, int id)
{
    const int c = decode_part(id).category;
    const bool only_name = c == 29 || c == 33 || c == 34 || c == 35 || c == 38;
    return only_name ? part_name(bank, id) : part_name(bank, id) + bank.string(kSpace) + part_value(bank, paints, id);
}

int parts_set_status(int layout, const std::array<int, 6>& b, bool turbo)
{
    static constexpr int kEngineSet[4][3] = {{0, 1, 3}, {2, 1, 3}, {3, 4, 1}, {4, 4, 1}};
    static constexpr int kTurboSet[4][3] = {{1, 0, 3}, {3, 4, 2}, {2, 1, 0}, {4, 3, 2}};
    if (layout < 0 || layout > 3) return 0;
    const auto& set = turbo ? kTurboSet[layout] : kEngineSet[layout];
    int n = 0;
    for (int k = 0; k < 3; ++k)
        if (b[static_cast<std::size_t>(2 * k)] != 0 && b[static_cast<std::size_t>(2 * k + 1)] == set[k]) ++n;
    if (n == 3) return 2;
    if (layout != 2) return n == 2 ? 1 : 0;
    // H layout: a maker of the first kind anywhere and one of the second anywhere (levels not looked at)
    const int first = turbo ? 2 : 3, second = turbo ? 1 : 4;
    const auto any = [&](int m) { return b[1] == m || b[3] == m || b[5] == m; };
    return any(first) && any(second) ? 1 : 0;
}

std::vector<std::vector<u16>> equipment_texts(const TextBank& bank, const PaintTable* paints,
                                              const std::vector<u8>& rec, bool turbo, int section)
{
    std::vector<std::vector<u16>> t;
    if (rec.size() < 0x40) return t;
    const auto at = [&](int o) { return static_cast<int>(static_cast<std::int8_t>(rec[static_cast<std::size_t>(o)])); };
    const auto str = [&](u32 id) { return bank.string(id); };
    const auto pair = [&](u32 a, u32 b) { return format_text(str(863), {TextArg::str(str(a)), TextArg::str(str(b))}); };
    const auto state = [&](int cat, int x) { return str(part_state_string(cat, x)); };
    const auto prefix = [&](int layout) { return layout >= 0 && layout < 4 ? str(kPrefix[layout]) : std::vector<u16>{}; };
    const auto maker_level = [&](u32 makers, int maker, int level, int cat) {
        return level > 0 ? str(makers + static_cast<u32>(maker)) + str(kSpace) + state(cat, level) : state(cat, 0);
    };
    switch (section) {
    case 0: // ENGINE PARTS A-C: layout +0x0A, level / maker pairs from +0x0B
        for (int i = 0; i < 3; ++i) {
            t.push_back(prefix(at(0x0A)) + str(2407u + static_cast<u32>(i)));
            t.push_back(maker_level(kEngineMakers, at(0x0C + 2 * i), at(0x0B + 2 * i), 1));
        }
        break;
    case 1: // TURBO KIT +0x12, then the three turbo parts from +0x13; "----" (880) without a turbo
        for (int i = 0; i < 4; ++i) {
            t.push_back(str(2411u + static_cast<u32>(i)));
            if (!turbo) t.push_back(str(880));
            else if (i == 0) t.push_back(state(5, at(0x12)));
            else t.push_back(maker_level(kTurboMakers, at(0x12 + 2 * i), at(0x11 + 2 * i), 5 + i));
        }
        break;
    case 2: { // muffler (layout +0x19, kind +0x1A, level +0x1B), cooling module +0x1E, ROM +0x1F
        t.push_back(prefix(at(0x19)) + str(kMuffler));
        const int kind = at(0x1A), level = at(0x1B);
        t.push_back(level > 0 && kind >= 0 && kind <= 1 ? str(kMufflerKind + static_cast<u32>(kind)) + str(kSpace) + state(9, level)
                              : state(9, level));
        t.push_back(str(2418));
        t.push_back(state(12, at(0x1E)));
        t.push_back(str(2419));
        t.push_back(state(13, at(0x1F)));
        break;
    }
    case 3: // transmission, clutch, LSD (kind +0x22, level +0x23), suspension, brake
        t.push_back(str(2420));
        t.push_back(state(14, at(0x20)));
        t.push_back(str(2421));
        t.push_back(state(15, at(0x21)));
        t.push_back(str(kLsd));
        t.push_back(at(0x23) > 0 ? str(kLsdKind + static_cast<u32>(std::max(at(0x22), 0))) + str(kSpace) + state(16, at(0x23))
                                 : state(16, 0));
        t.push_back(str(2426));
        t.push_back(state(20, at(0x24)));
        t.push_back(str(2427));
        t.push_back(state(21, at(0x25)));
        break;
    case 4: // reinforce +0x27, weight down +0x28
        t.push_back(str(2428));
        t.push_back(state(22, at(0x27)));
        t.push_back(str(2429));
        t.push_back(state(23, at(0x28)));
        break;
    case 5: // FRONT & REAR TIRE, then front (type +0x29, level +0x2A) and rear (+0x2D, +0x2E)
        t.push_back(pair(795, 2497));
        for (int i = 0; i < 2; ++i) {
            t.push_back(pair(796u + static_cast<u32>(i), 2497));
            const int type = at(0x29 + 4 * i), level = at(0x2A + 4 * i);
            t.push_back(level > 0 ? str(2493u + static_cast<u32>(std::max(type, 0))) + str(kSpace) + str(2446u + static_cast<u32>(level))
                                  : str(2446));
        }
        break;
    case 6: // FRONT / REAR WHEEL, the wheel (+0x2B / +0x2F) and its size (+0x2C / +0x30): "+n INCH", "------" for the stock
        // one [C: 0x31A100]
        for (int i = 0; i < 2; ++i) {
            t.push_back(pair(796u + static_cast<u32>(i), 2445));
            t.push_back(wheel_text(bank, paints, rec[static_cast<std::size_t>(0x2B + 4 * i)]));
            t.push_back(at(0x2C + 4 * i) > 0 ? format_text(str(2405), {TextArg::num(at(0x2C + 4 * i))}) : str(881));
        }
        break;
    case 7: { // the ten dress-up parts
        static constexpr int kDressOffset[10] = {0x31, 0x32, 0x33, 0x34, 0x35, 0x37, 0x38, 0x39, 0x3D, 0x3F};
        for (int i = 0; i < 10; ++i) {
            t.push_back(str(2435u + static_cast<u32>(i)));
            t.push_back(state(29 + i, at(kDressOffset[i])));
        }
        break;
    }
    default: break;
    }
    return t;
}

std::vector<int> fitted_parts(const std::vector<u8>& rec)
{
    std::vector<int> out;
    if (rec.size() < 0x40) return out;
    const auto at = [&](int o) { return static_cast<int>(static_cast<std::int8_t>(rec[static_cast<std::size_t>(o)])); };
    const auto add = [&](int cat, int b, int c, int d) {
        if (d <= 0) return; // NORMAL: not a part the player owns
        if (const int id = encode_part(cat, 0, b, c, d); id >= 0) out.push_back(id);
    };
    for (int i = 0; i < 3; ++i) add(1 + i, at(0x0A), at(0x0C + 2 * i), at(0x0B + 2 * i)); // engine parts A-C
    add(5, 0, 0, at(0x12));                                                                // turbo kit
    for (int i = 0; i < 3; ++i) add(6 + i, 0, at(0x14 + 2 * i), at(0x13 + 2 * i));        // inter cooler …
    add(10 + std::clamp(at(0x1A), 0, 1), at(0x19), 0, at(0x1B));                          // muffler L / H
    for (int i = 0; i < 4; ++i) add(12 + i, 0, 0, at(0x1E + i));                           // cooling … clutch
    add(17 + std::clamp(at(0x22), 0, 2), 0, 0, at(0x23));                                  // LSD
    add(20, 0, 0, at(0x24));
    add(21, 0, 0, at(0x25));
    add(22, 0, 0, at(0x27));
    add(23, 0, 0, at(0x28));
    for (int i = 0; i < 2; ++i) {
        add(25 + std::clamp(at(0x29 + 4 * i), 0, 3), 0, 0, at(0x2A + 4 * i)); // tyres front / rear
        add(39, 0, 0, rec[static_cast<std::size_t>(0x2B + 4 * i)]);           // wheels
    }
    static constexpr int kDressOffset[10] = {0x31, 0x32, 0x33, 0x34, 0x35, 0x37, 0x38, 0x39, 0x3D, 0x3F};
    for (int i = 0; i < 10; ++i) add(29 + i, 0, 0, at(kDressOffset[i]));
    return out;
}

std::vector<int> slot_categories(int section, int row)
{
    switch (section) {
    case 0: return row >= 0 && row < 3 ? std::vector<int>{1 + row} : std::vector<int>{};
    case 1: return row >= 0 && row < 4 ? std::vector<int>{5 + row} : std::vector<int>{};
    case 2: return row == 0 ? std::vector<int>{10, 11} : row == 1 ? std::vector<int>{12} : row == 2 ? std::vector<int>{13} : std::vector<int>{};
    case 3: {
        static const std::vector<int> kRows[5] = {{14}, {15}, {17, 18, 19}, {20}, {21}};
        return row >= 0 && row < 5 ? kRows[row] : std::vector<int>{};
    }
    case 4: return row >= 0 && row < 2 ? std::vector<int>{22 + row} : std::vector<int>{};
    case 5: return row >= 0 && row < 3 ? std::vector<int>{25, 26, 27, 28} : std::vector<int>{};
    case 6: return row >= 0 && row < 3 ? std::vector<int>{39} : std::vector<int>{};
    case 7: return row >= 0 && row < 10 ? std::vector<int>{29 + row} : std::vector<int>{};
    default: return {};
    }
}

// frontend.md §17.5 (0x35EC90): the row's NORMAL entry, one per row: the first category's first maker, for engine parts and
// mufflers of the car's layout; -1 for BOLT ON TURBO and the dress-up parts but the LIGHT, which have none.
static int normal_part(const std::vector<int>& cats, int engine_layout, int muffler_layout)
{
    if (cats.empty()) return -1;
    const int c = cats.front();
    if (c == 4 || (c >= 29 && c <= 38 && c != 37)) return -1;
    return encode_part(c, 0, c <= 3 ? engine_layout : c == 10 ? muffler_layout : 0, 0, 0);
}

// [C: 0x29A6B0, parts.md §5] a tyre or a wheel: NORMAL; front and rear, a part with two copies between the inventory and
// the axles; one axle, an owned part or the one on it
static std::vector<int> axle_candidates(const SaveState& save, const std::vector<u8>& rec, int section, int row, int normal)
{
    const int front = slot_part(rec, section, 1), rear = slot_part(rec, section, 2);
    std::vector<int> out;
    const std::vector<int> cats = slot_categories(section, row);
    for (int id = 0; id < kPartCount; ++id) {
        const PartCode p = decode_part(id);
        if (std::find(cats.begin(), cats.end(), p.category) == cats.end()) continue;
        bool offered = id == normal;
        if (p.d > 0) {
            const int worn = (id == front) + (id == rear);
            if (row == 0) offered = (save.part_owned(id) || worn > 0) && save.part_count(id) + worn >= 2;
            else offered = save.part_owned(id) || id == (row == 1 ? front : rear);
        }
        if (offered) out.push_back(id);
    }
    return out;
}

std::vector<int> slot_candidates(const SaveState& save, const std::vector<u8>& rec, int section, int row)
{
    std::vector<int> out;
    const std::vector<int> cats = slot_categories(section, row);
    if (cats.empty() || rec.size() < 0x40) return out;
    if (section == kTireSection || section == kWheelSection)
        return axle_candidates(save, rec, section, row, normal_part(cats, 0, 0));
    const int engine_layout = static_cast<std::int8_t>(rec[0x0A]), muffler_layout = static_cast<std::int8_t>(rec[0x19]);
    const int normal = normal_part(cats, engine_layout, muffler_layout), fitted = slot_part(rec, section, row);
    for (int id = 0; id < kPartCount; ++id) {
        const PartCode p = decode_part(id);
        if (std::find(cats.begin(), cats.end(), p.category) == cats.end()) continue;
        if (id == normal) {
            out.push_back(id);
            continue;
        }
        if (p.d <= 0) continue;
        if (id == fitted) {
            // [C: 0x29AF60, 0x29B450] the fitted part is in its list, owned or not; a part without a list can't be
            // chosen again
            if (!single_part(p.category)) out.push_back(id);
            continue;
        }
        if (!save.part_owned(id)) continue;
        // [I] engine parts and mufflers only for the car's own layout
        if (p.category >= 1 && p.category <= 3 && p.b != engine_layout) continue;
        if ((p.category == 10 || p.category == 11) && p.b != muffler_layout) continue;
        out.push_back(id);
    }
    return out;
}

bool slot_enabled(const std::vector<int>& candidates)
{
    return std::any_of(candidates.begin(), candidates.end(), [](int id) { return decode_part(id).d > 0; });
}

std::vector<int> emulation_parts(const SaveState& save, const std::vector<u8>& rec, int category)
{
    std::vector<int> out;
    if (rec.size() < 0x40) return out;
    const std::vector<int> worn = fitted_parts(rec);
    const bool muffler = category == 9;
    for (int id = 0; id < kPartCount; ++id) {
        const PartCode p = decode_part(id);
        if (muffler ? p.category != 10 && p.category != 11 : p.category != category) continue;
        if ((muffler || category <= 3) && p.b != static_cast<std::int8_t>(rec[0x0A])) continue;
        const bool normal = p.c == 0 && p.d == 0 && p.category != 11;
        if (normal || save.part_owned(id) || std::find(worn.begin(), worn.end(), id) != worn.end()) out.push_back(id);
    }
    return out;
}
std::vector<std::pair<u32, u8>> fit_part_bytes(int section, int row, int id)
{
    const PartCode p = decode_part(id);
    const auto b = [](int v) { return static_cast<u8>(static_cast<std::int8_t>(v)); };
    switch (p.category) {
    case 1: case 2: case 3: {
        const u32 i = static_cast<u32>(p.category - 1);
        return {{0x0B + 2 * i, b(p.d)}, {0x0C + 2 * i, b(p.c)}};
    }
    case 5: return {{0x12, b(p.d)}};
    case 6: case 7: case 8: {
        const u32 i = static_cast<u32>(p.category - 6);
        return {{0x13 + 2 * i, b(p.d)}, {0x14 + 2 * i, b(p.c)}};
    }
    case 10: case 11: return {{0x1A, b(p.category - 10)}, {0x1B, b(p.d)}};
    case 12: return {{0x1E, b(p.d)}};
    case 13: return {{0x1F, b(p.d)}};
    case 14: return {{0x20, b(p.d)}};
    case 15: return {{0x21, b(p.d)}};
    case 17: case 18: case 19: return {{0x22, b(p.category - 17)}, {0x23, b(p.d)}};
    case 20: return {{0x24, b(p.d)}};
    case 21: return {{0x25, b(p.d)}};
    case 22: return {{0x27, b(p.d)}};
    case 23: return {{0x28, b(p.d)}};
    case 25: case 26: case 27: case 28: {
        // the tyre rows: 0 front and rear, 1 front, 2 rear
        std::vector<std::pair<u32, u8>> w;
        for (int i = 0; i < 2; ++i)
            if (row == 0 || row == 1 + i) {
                w.push_back({0x29 + 4u * static_cast<u32>(i), b(p.category - 25)});
                w.push_back({0x2A + 4u * static_cast<u32>(i), b(p.d)});
            }
        return w;
    }
    case 39: { // the wheel numbers go up to 162
        std::vector<std::pair<u32, u8>> w;
        for (int i = 0; i < 2; ++i)
            if (row == 0 || row == 1 + i) w.push_back({0x2B + 4u * static_cast<u32>(i), static_cast<u8>(p.d)});
        return w;
    }
    default:
        if (p.category >= 29 && p.category <= 38) {
            static constexpr u32 kDressOffset[10] = {0x31, 0x32, 0x33, 0x34, 0x35, 0x37, 0x38, 0x39, 0x3D, 0x3F};
            return {{kDressOffset[p.category - 29], b(p.d)}};
        }
        (void)section;
        return {};
    }
}

std::vector<u32> slot_bytes(int section, int row)
{
    switch (section) {
    case 0: return {0x0B + 2u * static_cast<u32>(row), 0x0C + 2u * static_cast<u32>(row)};
    case 1: return row == 0 ? std::vector<u32>{0x12} : std::vector<u32>{0x11 + 2u * static_cast<u32>(row), 0x12 + 2u * static_cast<u32>(row)};
    case 2: return row == 0 ? std::vector<u32>{0x1A, 0x1B, 0x1C, 0x1D} : std::vector<u32>{0x1D + static_cast<u32>(row)};
    case 3: {
        static const std::vector<u32> kRows[5] = {{0x20}, {0x21}, {0x22, 0x23}, {0x24}, {0x25, 0x26}};
        return row >= 0 && row < 5 ? kRows[row] : std::vector<u32>{};
    }
    case 4: return {0x27 + static_cast<u32>(row)};
    case 5: return row == 0 ? std::vector<u32>{0x29, 0x2A, 0x2D, 0x2E} : std::vector<u32>{0x29 + 4u * static_cast<u32>(row - 1), 0x2A + 4u * static_cast<u32>(row - 1)};
    case 6: // the wheel and its size
        return row == 0 ? std::vector<u32>{0x2B, 0x2C, 0x2F, 0x30}
                        : std::vector<u32>{0x2B + 4u * static_cast<u32>(row - 1), 0x2C + 4u * static_cast<u32>(row - 1)};
    case 7: { // the CANARD's style, the GT WING's three choices and the LIGHT's colour go with the part
        static const std::vector<u32> kRows[10] = {{0x31}, {0x32}, {0x33}, {0x34}, {0x35, 0x36},
                                                   {0x37}, {0x38}, {0x39, 0x3A, 0x3B, 0x3C}, {0x3D, 0x3E}, {0x3F}};
        return row >= 0 && row < 10 ? kRows[row] : std::vector<u32>{};
    }
    default: return {};
    }
}

int slot_part(const std::vector<u8>& rec, int section, int row)
{
    if (rec.size() < 0x40) return -1;
    if (row == 0 && (section == kTireSection || section == kWheelSection)) {
        const int front = slot_part(rec, section, 1);
        return front >= 0 ? front : slot_part(rec, section, 2);
    }
    // rebuild the row's part from its bytes through the fitting table: a single-row record with only those bytes
    std::vector<u8> only(rec.size(), 0);
    only[0x0A] = rec[0x0A];
    only[0x19] = rec[0x19];
    for (const u32 o : slot_bytes(section, row)) only[o] = rec[o];
    const std::vector<int> f = fitted_parts(only);
    const std::vector<int> cats = slot_categories(section, row);
    for (const int id : f)
        if (std::find(cats.begin(), cats.end(), decode_part(id).category) != cats.end()) return id;
    return -1;
}

int wheel_size_rows(float front_inch, float rear_inch, int row)
{
    const float rim = row == 0 ? std::max(front_inch, rear_inch) : row == 1 ? front_inch : rear_inch;
    return 1 + wheel_size(rim, 2);
}

u8 wheel_size(float rim_inch, int size)
{
    constexpr int kLargest = 20; // inches
    return static_cast<u8>(std::clamp(size, 0, std::max(0, kLargest - static_cast<int>(rim_inch))));
}

bool car_takes_part(u32 mask, int category)
{
    if (category < 29 || category > 38) return true;
    if (category == 29 && (~mask & 0x1C00u) != 0) return false; // RALLY KIT: bits 10-12 too
    return (mask >> (category - 29) & 1u) != 0;
}

namespace {

// [C: 0x31AA80] the settings that hang on a part of this category, back to their stock values
void reset_settings(std::vector<u8>& rec, int category)
{
    const auto fill = [&](u32 first, u32 last, u8 value) {
        for (u32 o = first; o <= last && o < rec.size(); ++o) rec[o] = value;
    };
    switch (category) {
    case 13: fill(0x6B, 0x6B, 0); break;          // ROM
    case 14: fill(0x40, 0x51, 0); break;          // TRANSMISSION: the gear ratios
    case 17: case 18: case 19: fill(0x52, 0x55, 2); break; // LSD: INITIAL TORQUE, LSD RATIO
    case 20: fill(0x58, 0x63, 0); break;          // SUSPENSION: ALIGNMENT and SUSPENSION
    case 36: fill(0x6A, 0x6A, 0); break;          // GT WING: WING ANGLE
    default: break;
    }
}

constexpr int kTurboSection = 1;

} // namespace

void take_off_part(std::vector<u8>& rec, int section, int row)
{
    if (rec.size() < 0x40) return;
    for (const u32 o : slot_bytes(section, row)) rec[o] = 0;
    const std::vector<int> cats = slot_categories(section, row);
    if (!cats.empty()) reset_settings(rec, cats.front());
    if (section == kTurboSection && row == 0)
        for (int r = 1; r < 4; ++r) take_off_part(rec, section, r);
}

void take_off_all(std::vector<u8>& rec)
{
    for (int section = 0; section < 8; ++section)
        for (int row = 0; row < 10; ++row)
            if (!slot_categories(section, row).empty()) take_off_part(rec, section, row);
}

void fit_part(std::vector<u8>& rec, int section, int row, int id, const std::vector<std::pair<u32, u8>>& bytes)
{
    if (rec.size() < 0x40) return;
    const PartCode now = decode_part(id);
    const int before = slot_part(rec, section, row);
    for (const auto& [offset, value] : bytes)
        if (offset < rec.size()) rec[offset] = value;
    if (before >= 0 && now.d < decode_part(before).d) reset_settings(rec, now.category);
    if (now.category == 21 && now.d == 0) rec[0x26] = 0; // BRAKE and LIGHT: NORMAL has the first colour
    if (now.category == 37 && now.d == 0) rec[0x3E] = 0;
    if (section == kTurboSection && row == 0)
        for (int r = 1; r < 4; ++r) take_off_part(rec, section, r);
}

void swap_inventory(SaveState& save, const std::vector<u8>& before, const std::vector<u8>& after)
{
    std::array<int, kPartCount> change{};
    for (const int id : fitted_parts(before)) ++change[static_cast<std::size_t>(id)];
    for (const int id : fitted_parts(after)) --change[static_cast<std::size_t>(id)];
    for (int id = 0; id < kPartCount; ++id) {
        const int n = change[static_cast<std::size_t>(id)];
        if (n == 0 || (n > 0 && lost_when_removed(decode_part(id).category))) continue;
        save.set_part_count(id, save.part_count(id) + n);
    }
}

} // namespace txrd2r
