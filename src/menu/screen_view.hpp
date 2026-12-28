// A screen file at run time: draws it (docs/formats/screen.md §2.6), holds its texts and plays animations on it
// (docs/formats/anim.md §4).
//
// Like the original, the run-time state is the items' records themselves (as 32-bit words): animations write record
// fields, menu code sets the hide flag (+0x44 bit 3) or a sprite's picture, and drawing reads the current words.
#pragma once

#include "formats/anim.hpp"
#include "formats/screen.hpp"
#include "menu/tap_targets.hpp"
#include "menu/text_draw.hpp"
#include "render/renderer2d.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class Vfs;

class ScreenView {
public:
    // Loads archive entry `entry` through the VFS. Returns nullopt if it isn't a valid screen file.
    static std::optional<ScreenView> load(const Vfs& vfs, u32 entry, std::string* error);
    // The same from bytes already in memory (tests, tools). `entry` names the texture source for drawing.
    static std::optional<ScreenView> from_data(u32 entry, ByteSpan data, std::string* error);

    const ScreenFile& file() const { return file_; }
    u32 entry() const { return entry_; }

    // Finds an item by its id (table B +0); SIZE_MAX if none.
    std::size_t item_by_id(i32 id) const;
    // Children of a group item, as item indices (empty if `item` isn't a group).
    std::vector<std::size_t> children(std::size_t item) const;

    // The hide flag (screen.md §2.2, +0x44 bit 3).
    void set_visible(std::size_t item, bool visible);
    bool visible(std::size_t item) const;
    // Writes one record field by animation property number (anim.md §3). Ignored if the property doesn't apply.
    void set_property(std::size_t item, i32 property, float value);
    float property(std::size_t item, i32 property) const;
    // The rectangle around an item and all that is in it, hidden or not, in 640x448 space; empty if it has none.
    TapPlace place_of(std::size_t item) const;
    // Sprite `item` shows from now on what sprite `other_item` of another screen shows. Not in the original.
    void show_picture_of(std::size_t item, const ScreenView& other, std::size_t other_item);
    // The same with a picture the port draws itself, RGBA8. `key`: its name among the textures.
    void show_own_picture(std::size_t item, std::string key, u32 width, u32 height, std::vector<u8> rgba);
    // One corner of a polygon in another colour (screen.md §2.4; alpha 255 is opaque).
    void set_vertex_colour(std::size_t item, int vertex, Rgba colour);

    // The string a text box shows (glyph words from the text bank); empty = nothing. `palette` is the text object's
    // colour until the string switches it (+0x14, 0x222F10): 0 normally, 3 for a highlighted option.
    void set_text(std::size_t item, std::vector<u16> glyphs, u32 palette = 0);

    // Animations (anim.md §4). `item`, when given, replaces the item of every key: a widget plays a generic
    // animation on one of its children that way (0x203160 writes the item into the copied keys). Slots 0..15.
    static constexpr std::size_t kAnimSlots = 16;
    static constexpr std::size_t kKeyItems = static_cast<std::size_t>(-1);
    void play(std::size_t slot, const Anim* anim, bool loop, std::size_t item = kKeyItems);
    // Every key's value at once and the slot at rest (0x223440): as if the animation had already run. `item` as in play.
    void finish(const Anim* anim, std::size_t item = kKeyItems);
    void stop(std::size_t slot);
    bool playing(std::size_t slot) const { return slot < kAnimSlots && slots_[slot].playing; }
    // One frame of one slot, like the original's 0x2234E0: if it's playing, evaluate it at its current time and
    // move on; returns whether it was playing. Slots only move when their owner advances them.
    bool advance(std::size_t slot);

    // An item of the root list that a wide picture has at one of its sides (Renderer2D::Place), with everything in it. The
    // screen itself is then drawn in the middle. `piece`: what the item belongs to for a player who moves the display.
    void lean(std::size_t item, Renderer2D::Place side, HudPiece piece = HudPiece::None);

    // Draws the tree at an offset in 640x448 space, then the text boxes' strings (if `text` is given).
    void draw(Renderer2D& r, TextRenderer* text = nullptr, float offset_x = 0, float offset_y = 0,
              float opacity = 1) const;
    // Only the items whose layer (screen.md §2.2 +0x40) is from `front` to `back`, for something of another file that
    // belongs between them.
    void draw_layers(Renderer2D& r, i32 front, i32 back, TextRenderer* text = nullptr) const;

private:
    struct Affine {
        float a = 1, b = 0, c = 0, d = 1, tx = 0, ty = 0; // x' = a x + b y + tx, y' = c x + d y + ty
        Affine then(float x, float y, float sx, float sy, float rotation) const;
        void apply(float x, float y, float& ox, float& oy) const;
    };
    struct Clip {
        i32 left = 0, top = 0, right = 0, bottom = 0; // all zero: none
        bool any() const { return (left | top | right | bottom) != 0; }
    };
    struct Lean {
        Renderer2D::Place side = Renderer2D::Place::Middle;
        HudPiece piece = HudPiece::None;
    };
    struct Borrowed { // a picture of another screen, or one of our own
        std::size_t item = 0;
        u32 entry = 0, tim2_offset = 0;
        PictureSlot slot;
        std::string key = {}; // of our own
        u32 width = 0, height = 0;
        std::vector<u8> rgba = {};
    };
    struct TextToDraw { // a text box met while drawing
        std::size_t item = 0;
        TextBox box;
        Clip clip;
        Lean lean;
    };
    struct Slot {
        const Anim* anim = nullptr;
        i32 time = 0;
        bool loop = false;
        bool playing = false;
        std::size_t item = kKeyItems; // or the item that replaces the keys' items
    };

    PictureSlot picture_slot(std::size_t item) const; // of a sprite, in its own screen
    u32 word(std::size_t item, u32 w) const { return records_[item][w]; }
    i32 iword(std::size_t item, u32 w) const { return static_cast<i32>(records_[item][w]); }
    float fword(std::size_t item, u32 w) const;
    void evaluate(Slot& s);
    Clip clip_of(std::size_t item) const;
    Clip text_clip(std::size_t item, int depth) const;
    void draw_texts(Renderer2D& r, TextRenderer& text, const std::vector<TextToDraw>& found) const;
    static void set_clip(Renderer2D& r, const Clip& c);
    void surround(std::size_t list, const Affine& m, std::size_t item, bool inside, int depth, TapPlace& place, bool& any) const;
    void draw_list(Renderer2D& r, std::size_t list, const Affine& m, float opacity, int depth, const Clip& parent_clip,
                   std::vector<TextToDraw>* texts, i32 front, i32 back) const;

    u32 entry_ = 0;
    ScreenFile file_;
    std::vector<std::vector<u32>> records_; // run-time copies of file_.records
    std::vector<std::vector<u16>> texts_;   // per item
    std::vector<u32> text_palettes_;        // per item
    std::vector<Lean> leans_;  // per item, once one leans
    std::vector<Borrowed> borrowed_;
    std::array<Slot, kAnimSlots> slots_{};
};

} // namespace txrd2r
