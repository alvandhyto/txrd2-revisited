// Screen files: 2D menu and HUD layouts with their own TIM2 texture (docs/formats/screen.md).
//
// Layout (screen.md §2): a 12-byte file header, five counts at offset 12, then tables A..G back to back. Items
// (table B) refer by type and index into the sprite, group, polygon and text-box tables. Child lists (table G)
// make a tree; the last child list is the root.
#pragma once

#include "base/bytes.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

enum class ScreenItemType : u8 {
    Sprite = 0,
    Group = 1,
    Polygon = 2,
    Text = 3,
};

// Fields shared by every item kind (screen.md §2.2).
struct ScreenNode {
    i32 param = 0;      // sprite: picture; group: child list; polygon: vertex count; text: alignment
    i32 param2 = 0;     // text: style
    float x = 0, y = 0; // position in the parent's space
    i32 width = 0, height = 0;
    float origin_x = 0, origin_y = 0;
    float scale_x = 1, scale_y = 1;
    float rotation = 0; // degrees
    float opacity = 1;
    i32 layer = 0;      // screen.md §2.2 +0x40, meaning open
};

struct ScreenSprite {
    ScreenNode node;
    i32 tex_width = 0, tex_height = 0; // texels sampled (screen.md §2.3)
    i32 frame = 0;                     // +0x5C, meaning open
};

struct ScreenVertex {
    float x = 0, y = 0;
    u32 argb = 0; // 0xAARRGGBB, alpha 0..255
};

struct ScreenPolygon {
    ScreenNode node;
    std::vector<ScreenVertex> vertices; // a triangle strip
};

struct ScreenItem {
    i32 id = 0;
    ScreenItemType type = ScreenItemType::Sprite;
    u32 index = 0; // into sprites / groups / polygons / texts
};

struct ScreenChildList {
    i32 parent = -1;
    u32 first = 0;
    u32 count = 0;
    i32 width = 0, height = 0;
};

// Table A (screen.md §2.1a): what a sprite's picture number (+0x00) stands for. A picture of the screen's TIM2 and
// the part of it to sample, as fractions: u from u0 × texture width to u1 × region width, v likewise. (1, 0)–(0, 1)
// samples the picture mirrored left to right.
struct PictureSlot {
    i32 picture = 0;
    float u0 = 0, v0 = 0, u1 = 1, v1 = 1;
};

struct ScreenFile {
    std::array<u32, 5> counts{};           // n0..n4 (screen.md §2.1)
    std::vector<PictureSlot> picture_slots; // table A
    std::vector<ScreenItem> items;
    std::vector<ScreenSprite> sprites;
    std::vector<ScreenNode> groups;
    std::vector<ScreenPolygon> polygons;
    std::vector<ScreenNode> texts;
    std::vector<ScreenChildList> child_lists; // the last one is the root
    // Every item's record as stored, as 32-bit words (18 for groups, 19 text boxes, 26 sprites, 67 polygons), by
    // item index. Run-time state (animations, flags) works on copies of these, like the original (anim.md §3).
    std::vector<std::vector<u32>> records;
    std::size_t tim2_offset = 0;              // 0 if the screen has no texture
    std::size_t tim2_size = 0;

    const ScreenChildList& root() const { return child_lists.back(); }
    // The common header of any item.
    const ScreenNode& node(const ScreenItem& item) const;
};

// Words per record of each item type (screen.md §2.1).
u32 screen_record_words(ScreenItemType type);

// Container check only (screen.md §1): cheap, for classifying archive entries.
bool is_screen_file(ByteSpan data);

std::optional<ScreenFile> decode_screen(ByteSpan data, std::string* error);

} // namespace txrd2r
