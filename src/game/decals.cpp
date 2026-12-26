#include "game/decals.hpp"

#include "disc/exe_image.hpp"
#include "formats/text.hpp"
#include "save/save_state.hpp"

#include <algorithm>

namespace txrd2r {

namespace {

// Where each category starts, and the end (0x3DA8C0); MAKER-1's car makers inside it, by their number (0x3DA900).
constexpr i16 kStarts[2][kDecalCategories + 1] = {
    {0, 14, 46, 94, 126, 137, 154, 166, 174, 179, 181, 305, 367, 385},
    {0, 14, 46, 94, 142, 153, 173, 187, 195, 201, 203, 335, 397, 415},
};
constexpr int kMakers = 32, kNoDecalMaker = 17;
constexpr i16 kMakerStarts[2][kMakers + 1] = {
    {305, 315, 318, 323, 327, 337, 338, 345, 352, 353, 355, 358, 359, 361, 362, 363, 365, 367, 369, 370, 371, 372, 373, 375, 376, 377, 378, 379, 380, 381, 383, 384, 385},
    {335, 345, 348, 353, 357, 367, 368, 375, 382, 383, 385, 388, 389, 391, 392, 393, 395, 397, 399, 400, 401, 402, 403, 405, 406, 407, 408, 409, 410, 411, 413, 414, 415},
};
// ART's designs from 17 to 61 come from these drivers (0x3DAD10).
constexpr int kFirstFromDriver = 17;
constexpr i16 kArtDrivers[] = {0,   16,  49,  239, 320, 321, 12,  31,  66,  90,  90,  115, 163, 193, 223, 265, 290, 324, 70,  98,  123, 134, 173,
                               203, 230, 248, 273, 340, 71,  99,  124, 144, 174, 204, 231, 249, 274, 299, 323, 332, 349, 350, 350, 351, 352};

constexpr u32 kNoName = 3065, kFirstName = 3103, kFirstMakerName = 3137;

int index_in(int side, int design) { return design - kStarts[side][decal_category(side, design)]; }
// ART's numbers count the designs of both sides; the bonnet hasn't got them all. (0x2645E0)
int art_number(int side, int index)
{
    if (side != 0) return index;
    if (index >= 11) index += 6;
    if (index >= 27) index += 1;
    if (index >= 58) index += 1;
    return index;
}
int maker_of(int side, int design)
{
    int m = 0;
    while (m < kMakers && design >= kMakerStarts[side][m + 1]) ++m;
    return m;
}

struct Name {
    u32 text = kNoName;
    int first = -1, second = -1; // the numbers in it, from 0; −1: none
};

// Row `n` of a table of group sizes: which group, and the place in it.
struct Place {
    int group, at;
};
template <std::size_t N>
Place place_in(const std::array<u8, N>& sizes, int n)
{
    int g = 0;
    while (g + 1 < static_cast<int>(N) && n >= sizes[static_cast<std::size_t>(g)]) n -= sizes[static_cast<std::size_t>(g++)];
    return {g, n};
}

Name art_name(int side, int n)
{
    static constexpr std::array<u8, 20> kSizes{11, 6, 1, 5, 9, 1, 1, 1, 10, 13, 4, 1, 27, 1, 1, 1, 1, 6, 4, 28};
    static constexpr u16 kTexts[20] = {3117, 3113, 3128, 3129, 3130, 3131, 3132, 3133, 3134, 3135, 3136, 3184, 3185, 3186, 3187, 3188, 3189, 3190, 3191, 3192};
    const auto [group, at] = place_in(kSizes, n);
    const u32 text = kTexts[group];
    switch (group) {
    case 0: return {text + static_cast<u32>(at)}; // the courses
    case 4: // SLASHER; the body's fourth has two
        if (side == 1 && (at == 3 || at == 4)) return {3173, 3, at - 3};
        return {text, at >= 4 ? at - 1 : at};
    case 8: return {text, at >= 9 ? at + 1 : at};
    case 10: // R OF S; the body's first has two
        if (side == 1 && at < 2) return {3174, 0, at};
        return {text, std::max(at - 1, 0)};
    case 12: return at < 9 ? Name{text, 0, at} : Name{text, 1, at - 9};
    default: return {text, at};
    }
}

Name car_maker_name(int maker, int n)
{
    // The designs of a maker in groups: a text and the group's number in it.
    struct Group {
        u8 size;
        u16 text;
        std::int8_t number;
    };
    using Groups = std::vector<Group>;
    static const std::array<Groups, 17> kGroups{{
        {{3, 3137, 0}, {3, 3137, 1}, {2, 3137, 2}, {2, 3137, 3}},
        {{3, 3138, 0}},
        {{3, 3139, 0}, {2, 3177, 0}},
        {{2, 3140, 0}, {2, 3178, 0}},
        {{2, 3141, 0}, {2, 3179, 0}, {2, 3179, 1}, {4, 3141, 1}},
        {{1, 3180, 0}},
        {{1, 3143, 0}, {1, 3143, 1}, {2, 3181, 0}, {1, 3170, 1}, {1, 3143, 2}, {1, 3143, 3}},
        {{3, 3144, 0}, {3, 3144, 1}, {1, 3182, 0}},
        {{1, 3183, 0}},
        {{2, 3146, 0}},
        {{3, 3147, 0}},
        {{1, 3148, 0}},
        {{2, 3149, 0}},
        {{1, 3150, 0}},
        {{1, 3151, 0}},
        {{2, 3152, 0}},
        {{2, 3153, 0}},
    }};
    if (maker >= static_cast<int>(kGroups.size())) return {};
    for (const Group& g : kGroups[static_cast<std::size_t>(maker)]) {
        if (n < g.size) return {g.text, g.number, n};
        n -= g.size;
    }
    return {};
}

} // namespace

bool DecalSide::any() const
{
    return std::any_of(layer.begin(), layer.end(), [](const CarSticker& s) { return s.design >= 0; });
}

CarDecals read_decals(const std::vector<u8>& record)
{
    CarDecals out;
    if (record.size() < kDecalsOfRecord + kDecalBytes) return out;
    for (std::size_t side = 0; side < 2; ++side) {
        const u8* at = record.data() + kDecalsOfRecord + 32 * side;
        for (std::size_t i = 0; i < kStickersPerSheet; ++i, at += 6)
            out[side].layer[i] = {static_cast<i16>(at[4] | at[5] << 8), static_cast<u16>(at[0] | at[1] << 8), at[2], at[3]};
        out[side].luster = record[kDecalsOfRecord + 32 * side + 0x1E];
    }
    return out;
}

void write_decals(const CarDecals& decals, std::vector<u8>& record)
{
    if (record.size() < kDecalsOfRecord + kDecalBytes) return;
    for (std::size_t side = 0; side < 2; ++side) {
        u8* at = record.data() + kDecalsOfRecord + 32 * side;
        for (const CarSticker& s : decals[side].layer) {
            const u8 bytes[6] = {static_cast<u8>(s.hue), static_cast<u8>(s.hue >> 8), s.saturation, s.value, static_cast<u8>(s.design), static_cast<u8>(s.design >> 8)};
            at = std::copy(bytes, bytes + 6, at);
        }
        record[kDecalsOfRecord + 32 * side + 0x1E] = decals[side].luster;
    }
}

int decal_category(int side, int design)
{
    int c = 0;
    while (c < kDecalCategories - 1 && design >= kStarts[side][c + 1]) ++c;
    return c;
}

bool decal_recolours(int side, int design)
{
    if (design < 0) return false;
    const int category = decal_category(side, design);
    return category < kArtDecals || (category == kArtDecals && index_in(side, design) >= 11);
}

bool decal_marked(int side, int design)
{
    if (design < 0) return false;
    const int category = decal_category(side, design);
    if (category != kArtDecals) return category < kArtDecals;
    const int n = art_number(side, index_in(side, design));
    return (n >= 11 && n < 17) || n == 62;
}

bool luster_allowed(const CarDecals& decals)
{
    bool any = false;
    for (int side = 0; side < 2; ++side)
        for (const CarSticker& s : decals[static_cast<std::size_t>(side)].layer) {
            if (s.design < 0) continue;
            if (decal_category(side, s.design) == kMakerDecals) return false;
            any = true;
        }
    return any;
}

std::vector<int> decals_to_choose(int side, int category, int maker, const SaveState& save)
{
    int from = kStarts[side][category], to = kStarts[side][category + 1];
    if (category == kMakerDecals && maker >= 0) {
        if (maker == kNoDecalMaker || maker >= kMakers) return {};
        from = kMakerStarts[side][maker], to = kMakerStarts[side][maker + 1];
    }
    std::vector<int> out;
    for (int d = from; d < to; ++d) {
        if (category == kArtDecals) {
            const int n = art_number(side, d - from) - kFirstFromDriver;
            if (n >= 0 && n < static_cast<int>(std::size(kArtDrivers)) && save.races_won_from(kArtDrivers[n]) == 0) continue;
        }
        out.push_back(d);
    }
    return out;
}

std::vector<u16> decal_name(const TextBank& bank, int side, int design)
{
    const int category = decal_category(side, design), at = index_in(side, design);
    Name name{kFirstName + static_cast<u32>(category), at};
    if (category == kArtDecals) {
        name = art_name(side, art_number(side, at));
    } else if (category >= kMakerDecals) {
        const int maker = maker_of(side, design), n = design - kMakerStarts[side][maker];
        if (category == kMakerDecals) name = car_maker_name(maker, n);
        else if (maker == 22) name = {n == 0 ? 3159u : 3169u}; // C-WEST and DRFT share a number
        else name = {kFirstMakerName + static_cast<u32>(maker), n};
    }
    std::vector<TextArg> numbers;
    for (const int n : {name.first, name.second})
        if (n >= 0) numbers.push_back(TextArg::num(n + 1));
    return format_text(bank.string(name.text), numbers);
}

std::optional<DecalSets> DecalSets::load(const ExeImage& exe, std::string* error)
{
    constexpr u32 kAt[2] = {0x3DA990, 0x3DAB30};
    constexpr int kCount[2] = {41, 48};
    DecalSets out;
    for (std::size_t side = 0; side < 2; ++side) {
        out.sets_[side].resize(static_cast<std::size_t>(kCount[side]));
        for (std::size_t i = 0; i < out.sets_[side].size(); ++i) {
            u8 raw[2 * kStickersPerSheet];
            if (!exe.read(kAt[side] + static_cast<u32>(i * sizeof raw), raw, sizeof raw)) {
                if (error) *error = "the decal sets: not in the program";
                return std::nullopt;
            }
            for (std::size_t k = 0; k < kStickersPerSheet; ++k) {
                const i16 d = static_cast<i16>(raw[2 * k] | raw[2 * k + 1] << 8);
                if (d >= kStarts[side][kDecalCategories]) {
                    if (error) *error = "the decal sets: no such design";
                    return std::nullopt;
                }
                out.sets_[side][i][k] = d;
            }
        }
    }
    return out;
}

} // namespace txrd2r
