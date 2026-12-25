#include "formats/anim.hpp"

#include <cstring>

namespace txrd2r {

namespace {

float bits_to_float(u32 v)
{
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}

} // namespace

std::optional<AnimBank> AnimBank::decode(ByteSpan d, std::string* error)
{
    auto fail = [&](const std::string& why) -> std::optional<AnimBank> {
        if (error) *error = why;
        return std::nullopt;
    };
    if (d.size() < 4) return fail("animation bank too short");
    const u32 n = read_le32(&d[0]);
    const u64 base = 4ull * (n + 1ull);
    if (base > d.size()) return fail("animation offsets out of range");
    AnimBank bank;
    for (u32 i = 0; i < n; ++i) {
        const u64 at = base + read_le32(&d[4 + 4 * i]);
        if (at + 12 > d.size()) return fail("animation " + std::to_string(i) + " out of range");
        Anim a;
        a.length = static_cast<i32>(read_le32(&d[at + 4]));
        const u32 count = read_le32(&d[at + 8]);
        if (at + 12 + 32ull * count > d.size()) return fail("animation " + std::to_string(i) + " keys out of range");
        for (u32 k = 0; k < count; ++k) {
            const u8* p = &d[at + 12 + 32ull * k];
            AnimKey key;
            key.item = static_cast<i32>(read_le32(p));
            key.property = static_cast<i32>(read_le32(p + 4));
            const u32 shape = read_le32(p + 8);
            if (shape > 2) return fail("animation " + std::to_string(i) + ": unknown key shape");
            key.shape = static_cast<AnimShape>(shape);
            key.frame = static_cast<i32>(read_le32(p + 12));
            key.value_bits = read_le32(p + 16);
            key.value = bits_to_float(key.value_bits);
            key.tangent_in = bits_to_float(read_le32(p + 20));
            key.tangent_out = bits_to_float(read_le32(p + 24));
            a.keys.push_back(key);
        }
        bank.anims_.push_back(std::move(a));
    }
    return bank;
}

std::optional<FieldSlot> property_slot(ScreenItemType type, i32 p)
{
    if (p < 0) return std::nullopt;
    // anim.md §3. Common header: words 0..17, floats at 2, 3 and 10..15.
    if (p < 18) {
        const bool f = p == 2 || p == 3 || (p >= 10 && p <= 15);
        return FieldSlot{static_cast<u32>(p), f ? FieldKind::Float : FieldKind::Int};
    }
    switch (type) {
    case ScreenItemType::Sprite:
        if (p <= 25) return FieldSlot{static_cast<u32>(p), FieldKind::Int}; // words 0x48..0x64
        return std::nullopt;
    case ScreenItemType::Text:
        if (p == 26) return FieldSlot{18, FieldKind::Int};
        return std::nullopt;
    case ScreenItemType::Polygon: {
        i32 q = p;
        if (q >= 108) return std::nullopt; // handled by another path in the original, not decoded [?]
        if (q >= 92) q -= 32;
        else if (q >= 76) q -= 16;
        if (q == 27) return FieldSlot{18, FieldKind::Int};                                         // vertex count
        if (q >= 28 && q <= 43) return FieldSlot{static_cast<u32>(19 + 3 * (q - 28)), FieldKind::Float}; // x
        if (q >= 44 && q <= 59) return FieldSlot{static_cast<u32>(20 + 3 * (q - 44)), FieldKind::Float}; // y
        if (q >= 60 && q <= 75) return FieldSlot{static_cast<u32>(21 + 3 * (q - 60)), FieldKind::Unsigned}; // colour
        return std::nullopt;
    }
    case ScreenItemType::Group: return std::nullopt;
    }
    return std::nullopt;
}

} // namespace txrd2r
