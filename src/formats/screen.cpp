#include "formats/screen.hpp"

#include <cstring>

namespace txrd2r {

namespace {

constexpr std::size_t kHeaderOffset = 12;
constexpr std::size_t kTablesOffset = kHeaderOffset + 20;
constexpr std::size_t kSizeA = 20, kSizeB = 12, kSizeSprite = 104, kSizeGroup = 72, kSizePolygon = 268,
                      kSizeText = 76, kSizeChildList = 20;
constexpr u32 kMaxVertices = 16;

float read_f32(const u8* p)
{
    float f;
    const u32 v = read_le32(p);
    std::memcpy(&f, &v, 4);
    return f;
}

i32 read_i32(const u8* p) { return static_cast<i32>(read_le32(p)); }

ScreenNode read_node(const u8* p)
{
    ScreenNode n;
    n.param = read_i32(p + 0x00);
    n.param2 = read_i32(p + 0x04);
    n.x = read_f32(p + 0x08);
    n.y = read_f32(p + 0x0C);
    n.width = read_i32(p + 0x20);
    n.height = read_i32(p + 0x24);
    n.origin_x = read_f32(p + 0x28);
    n.origin_y = read_f32(p + 0x2C);
    n.scale_x = read_f32(p + 0x30);
    n.scale_y = read_f32(p + 0x34);
    n.rotation = read_f32(p + 0x38);
    n.opacity = read_f32(p + 0x3C);
    n.layer = read_i32(p + 0x40);
    return n;
}

} // namespace

const ScreenNode& ScreenFile::node(const ScreenItem& item) const
{
    switch (item.type) {
    case ScreenItemType::Sprite: return sprites[item.index].node;
    case ScreenItemType::Group: return groups[item.index];
    case ScreenItemType::Polygon: return polygons[item.index].node;
    case ScreenItemType::Text: return texts[item.index];
    }
    return groups[item.index];
}

u32 screen_record_words(ScreenItemType type)
{
    switch (type) {
    case ScreenItemType::Sprite: return kSizeSprite / 4;
    case ScreenItemType::Group: return kSizeGroup / 4;
    case ScreenItemType::Polygon: return kSizePolygon / 4;
    case ScreenItemType::Text: return kSizeText / 4;
    }
    return 0;
}

bool is_screen_file(ByteSpan d)
{
    if (d.size() < kTablesOffset || read_le32(&d[0]) != kHeaderOffset) return false;
    const u32 layout = read_le32(&d[4]);
    const u32 texture = read_le32(&d[8]);
    if (texture == 0) return layout <= d.size() && d.size() <= static_cast<u64>(layout) + 16;
    const u64 tim = (static_cast<u64>(layout) + 15) & ~u64{15};
    return tim + texture == d.size() && std::memcmp(&d[tim], "TIM2", 4) == 0;
}

std::optional<ScreenFile> decode_screen(ByteSpan d, std::string* error)
{
    auto fail = [&](const std::string& why) -> std::optional<ScreenFile> {
        if (error) *error = why;
        return std::nullopt;
    };
    if (!is_screen_file(d)) return fail("not a screen file");

    ScreenFile s;
    for (int i = 0; i < 5; ++i) s.counts[i] = read_le32(&d[kHeaderOffset + 4 * i]);
    const u64 n0 = s.counts[0], n1 = s.counts[1], n2 = s.counts[2], n3 = s.counts[3], n4 = s.counts[4];
    const u64 items = n1 + n2 + n3 + n4;

    // Table positions (screen.md §2.1).
    const u64 at_b = kTablesOffset + kSizeA * n0;
    const u64 at_c = at_b + kSizeB * items;
    const u64 at_d = at_c + kSizeSprite * n1;
    const u64 at_e = at_d + kSizeGroup * n2;
    const u64 at_f = at_e + kSizePolygon * n3;
    const u64 at_g = at_f + kSizeText * n4;
    const u64 end = at_g + kSizeChildList * (n2 + 1);

    const u32 layout = read_le32(&d[4]);
    const u32 texture = read_le32(&d[8]);
    const u64 tim = (static_cast<u64>(layout) + 15) & ~u64{15};
    if (end < layout || end > tim || end > d.size()) return fail("tables don't end where the layout does");

    for (u64 i = 0; i < n0; ++i) {
        const u8* p = &d[kTablesOffset + kSizeA * i];
        auto f = [&](int k) {
            const u32 w = read_le32(p + 4 * k);
            float x;
            std::memcpy(&x, &w, 4);
            return x;
        };
        s.picture_slots.push_back({read_i32(p), f(1), f(2), f(3), f(4)});
    }

    for (u64 i = 0; i < items; ++i) {
        const u8* p = &d[at_b + kSizeB * i];
        ScreenItem it;
        it.id = read_i32(p);
        const i32 type = read_i32(p + 4);
        const i32 index = read_i32(p + 8);
        const u64 limit = type == 0 ? n1 : type == 1 ? n2 : type == 2 ? n3 : type == 3 ? n4 : 0;
        if (type < 0 || type > 3 || index < 0 || static_cast<u64>(index) >= limit)
            return fail("item " + std::to_string(i) + " refers outside its table");
        it.type = static_cast<ScreenItemType>(type);
        it.index = static_cast<u32>(index);
        s.items.push_back(it);
    }
    for (u64 i = 0; i < n1; ++i) {
        const u8* p = &d[at_c + kSizeSprite * i];
        ScreenSprite sp;
        sp.node = read_node(p);
        sp.tex_width = read_i32(p + 0x4C);
        sp.tex_height = read_i32(p + 0x50);
        sp.frame = read_i32(p + 0x5C);
        s.sprites.push_back(sp);
    }
    for (u64 i = 0; i < n2; ++i) s.groups.push_back(read_node(&d[at_d + kSizeGroup * i]));
    for (u64 i = 0; i < n3; ++i) {
        const u8* p = &d[at_e + kSizePolygon * i];
        ScreenPolygon poly;
        poly.node = read_node(p);
        const i32 count = read_i32(p + 0x48);
        if (count < 0 || static_cast<u32>(count) > kMaxVertices)
            return fail("polygon " + std::to_string(i) + " has " + std::to_string(count) + " vertices");
        for (i32 v = 0; v < count; ++v) {
            const u8* q = p + 0x4C + 12 * v;
            poly.vertices.push_back({read_f32(q), read_f32(q + 4), read_le32(q + 8)});
        }
        s.polygons.push_back(std::move(poly));
    }
    for (u64 i = 0; i < n4; ++i) s.texts.push_back(read_node(&d[at_f + kSizeText * i]));
    for (u64 i = 0; i <= n2; ++i) {
        const u8* p = &d[at_g + kSizeChildList * i];
        ScreenChildList c;
        c.parent = read_i32(p);
        const i32 first = read_i32(p + 4), count = read_i32(p + 8);
        c.width = read_i32(p + 12);
        c.height = read_i32(p + 16);
        if (first < 0 || count < 0 || static_cast<u64>(first) + static_cast<u64>(count) > items)
            return fail("child list " + std::to_string(i) + " out of range");
        c.first = static_cast<u32>(first);
        c.count = static_cast<u32>(count);
        s.child_lists.push_back(c);
    }
    if (s.root().parent != -1) return fail("the last child list isn't the root");
    for (const ScreenNode& g : s.groups)
        if (g.param < 0 || static_cast<u64>(g.param) >= n2) return fail("group refers to a missing child list");

    for (const ScreenItem& it : s.items) {
        const u64 at = it.type == ScreenItemType::Sprite    ? at_c + kSizeSprite * it.index
                       : it.type == ScreenItemType::Group   ? at_d + kSizeGroup * it.index
                       : it.type == ScreenItemType::Polygon ? at_e + kSizePolygon * it.index
                                                            : at_f + kSizeText * it.index;
        std::vector<u32> words(screen_record_words(it.type));
        for (std::size_t w = 0; w < words.size(); ++w) words[w] = read_le32(&d[at + 4 * w]);
        s.records.push_back(std::move(words));
    }

    if (texture) {
        s.tim2_offset = static_cast<std::size_t>(tim);
        s.tim2_size = texture;
    }
    return s;
}

} // namespace txrd2r
