#include "menu/screen_view.hpp"

#include "input/key_bindings.hpp"
#include "menu/key_pictures.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace txrd2r {

namespace {

constexpr i32 kFrontLayer = 0, kBackLayer = 15; // screen.md §2.2
constexpr int kMaxDepth = 16;   // groups nest a few levels on the disc; this only guards against loops
constexpr u32 kHiddenBit = 0x8; // screen.md §2.2, +0x44
constexpr float kPi = 3.14159265358979f;

// Common header words (screen.md §2.2) and sprite words (§2.3).
enum : u32 {
    W_PARAM = 0, W_PARAM2 = 1, W_X = 2, W_Y = 3, W_CLIP_L = 4, W_CLIP_T = 5, W_CLIP_R = 6, W_CLIP_B = 7,
    W_WIDTH = 8, W_HEIGHT = 9, W_ORIGIN_X = 10, W_ORIGIN_Y = 11, W_SCALE_X = 12, W_SCALE_Y = 13, W_ROTATION = 14,
    W_OPACITY = 15, W_LAYER = 16, W_FLAGS = 17,
    W_SPRITE_TEX_W = 19, W_SPRITE_TEX_H = 20, W_SPRITE_REGION_W = 21, W_SPRITE_REGION_H = 22, W_SPRITE_PALETTE = 23, W_SPRITE_BLEND = 24, W_SPRITE_COLOR = 25,
    W_POLY_COUNT = 18, W_POLY_FIRST = 19,
};

u8 to_u8(float v) { return static_cast<u8>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); }

float bits_float(u32 v)
{
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}
u32 float_bits(float f)
{
    u32 v;
    std::memcpy(&v, &f, 4);
    return v;
}

// The original's float-to-unsigned conversion for colour properties (anim.md §3).
u32 float_to_unsigned(float f)
{
    if (f >= 2147483648.0f) return static_cast<u32>(static_cast<i32>(f - 2147483648.0f)) | 0x80000000u;
    return static_cast<u32>(static_cast<i32>(f));
}

Blend blend_mode(u32 v)
{
    switch (v) {
    case 0: return Blend::Opaque;
    case 1: return Blend::Add;
    case 3: return Blend::Subtract;
    default: return Blend::Alpha;
    }
}

constexpr u32 kHelpBarEntry = 19312; // its hints are pale when there is nothing to press them for

// A picture with pad buttons in it, with the keys in their places: the game's picture around them, then the keys. The
// sprite shows the picture between two shares of its width and height (`shown`: left, top, right, bottom); the two
// functions draw between shares of the sprite.
template <typename DrawPicture, typename DrawKey>
void draw_with_keys(Renderer2D& r, const Texture* tex, std::span<const ButtonSpot> spots, const std::array<float, 4>& shown,
                    bool dim, u8 alpha, const DrawPicture& picture, const DrawKey& key_at)
{
    const auto across = [&](float x) { return (x / static_cast<float>(tex->width) - shown[0]) / (shown[2] - shown[0]); };
    const auto down = [&](float y) { return (y / static_cast<float>(tex->height) - shown[1]) / (shown[3] - shown[1]); };
    const auto inside = [&](const ButtonSpot& s) { // a sprite may show only one of two buttons
        const float middle = across(static_cast<float>(s.x) + static_cast<float>(s.w) / 2);
        const float height = down(static_cast<float>(s.y) + static_cast<float>(s.h) / 2);
        return middle > 0 && middle < 1 && height > 0 && height < 1 && r.shown_keys()->menu_key(s.buttons) != 0;
    };
    float from = 0;
    for (std::size_t i = 0; i < spots.size();) {
        const ButtonSpot& s = spots[i++];
        if (s.on_top) continue;
        // Half a pixel more: an edge in the picture's middle also takes from the pixel beyond it when it is enlarged.
        const float left = std::clamp(across(static_cast<float>(s.x) - 0.5f), from, 1.0f);
        const float right = std::clamp(across(static_cast<float>(s.x + s.w) + 0.5f), left, 1.0f);
        // The column with the button, and with those below it.
        const auto cut = [&](const ButtonSpot& b, float top) {
            if (!inside(b)) return top;
            picture(left, top, right, std::clamp(down(b.y), top, 1.0f));
            return std::clamp(down(static_cast<float>(b.y + b.h)), top, 1.0f);
        };
        picture(from, 0.0f, left, 1.0f);
        float top = cut(s, 0.0f);
        for (; i < spots.size() && spots[i].x == s.x; ++i) top = cut(spots[i], top);
        picture(left, top, right, 1.0f);
        from = right;
    }
    picture(from, 0.0f, 1.0f, 1.0f);
    for (const ButtonSpot& s : spots) {
        if (!inside(s)) continue;
        // The key is as wide as it likes to be, in the middle of the button's place.
        const u32 key = r.shown_keys()->menu_key(s.buttons);
        const int high = s.h > 20 ? s.h - 2 : s.h, wide = s.on_top ? s.w : std::min<int>(key_width(key, high), s.w);
        const Texture* t = r.key_picture(key, wide, high);
        if (!t) continue;
        const float x = static_cast<float>(s.x + (s.w - wide) / 2), y = static_cast<float>(s.y + (s.h - high) / 2);
        key_at(t, across(x), down(y), across(x + static_cast<float>(wide)), down(y + static_cast<float>(high)), Rgba{255, 255, 255, dim ? static_cast<u8>(alpha * 2 / 5) : alpha});
    }
}

} // namespace

std::optional<ScreenView> ScreenView::load(const Vfs& vfs, u32 entry, std::string* error)
{
    const auto data = vfs.load(entry, error);
    if (!data) return std::nullopt;
    return from_data(entry, *data, error);
}

std::optional<ScreenView> ScreenView::from_data(u32 entry, ByteSpan data, std::string* error)
{
    auto file = decode_screen(data, error);
    if (!file) return std::nullopt;
    ScreenView v;
    v.entry_ = entry;
    v.file_ = std::move(*file);
    v.records_ = v.file_.records;
    v.texts_.resize(v.file_.items.size());
    v.text_palettes_.resize(v.file_.items.size());
    return v;
}

std::size_t ScreenView::item_by_id(i32 id) const
{
    for (std::size_t i = 0; i < file_.items.size(); ++i)
        if (file_.items[i].id == id) return i;
    return static_cast<std::size_t>(-1);
}

std::vector<std::size_t> ScreenView::children(std::size_t item) const
{
    std::vector<std::size_t> out;
    if (item >= file_.items.size() || file_.items[item].type != ScreenItemType::Group) return out;
    const i32 list = iword(item, W_PARAM);
    if (list < 0 || static_cast<std::size_t>(list) >= file_.child_lists.size()) return out;
    const ScreenChildList& cl = file_.child_lists[static_cast<std::size_t>(list)];
    for (u32 k = 0; k < cl.count; ++k) out.push_back(cl.first + k);
    return out;
}

void ScreenView::set_visible(std::size_t item, bool visible)
{
    if (item >= records_.size()) return;
    u32& f = records_[item][W_FLAGS];
    f = visible ? (f & ~kHiddenBit) : (f | kHiddenBit);
}

bool ScreenView::visible(std::size_t item) const
{
    return item < records_.size() && !(records_[item][W_FLAGS] & kHiddenBit);
}

float ScreenView::fword(std::size_t item, u32 w) const { return bits_float(records_[item][w]); }

void ScreenView::set_property(std::size_t item, i32 property, float value)
{
    if (item >= records_.size()) return;
    const auto slot = property_slot(file_.items[item].type, property);
    if (!slot || slot->word >= records_[item].size()) return;
    u32& w = records_[item][slot->word];
    switch (slot->kind) {
    case FieldKind::Float: w = float_bits(value); break;
    case FieldKind::Int: w = static_cast<u32>(static_cast<i32>(value)); break;
    case FieldKind::Unsigned: w = float_to_unsigned(value); break;
    }
}

float ScreenView::property(std::size_t item, i32 property) const
{
    if (item >= records_.size()) return 0;
    const auto slot = property_slot(file_.items[item].type, property);
    if (!slot || slot->word >= records_[item].size()) return 0;
    const u32 w = records_[item][slot->word];
    switch (slot->kind) {
    case FieldKind::Float: return bits_float(w);
    case FieldKind::Int: return static_cast<float>(static_cast<i32>(w));
    case FieldKind::Unsigned: return static_cast<float>(w);
    }
    return 0;
}

void ScreenView::set_vertex_colour(std::size_t item, int vertex, Rgba c)
{
    if (item >= records_.size() || file_.items[item].type != ScreenItemType::Polygon || vertex < 0 || vertex >= 16) return;
    records_[item][W_POLY_FIRST + 3 * static_cast<u32>(vertex) + 2] =
        static_cast<u32>(c.a) << 24 | static_cast<u32>(c.r) << 16 | static_cast<u32>(c.g) << 8 | c.b;
}

void ScreenView::set_text(std::size_t item, std::vector<u16> glyphs, u32 palette)
{
    if (item >= texts_.size()) return;
    texts_[item] = std::move(glyphs);
    text_palettes_[item] = palette;
}

void ScreenView::lean(std::size_t item, Renderer2D::Place side, HudPiece piece)
{
    if (item >= records_.size()) return;
    leans_.resize(records_.size());
    leans_[item] = {side, piece};
}

void ScreenView::play(std::size_t slot, const Anim* anim, bool loop, std::size_t item)
{
    if (slot >= kAnimSlots) return;
    slots_[slot] = {anim, 0, loop, anim != nullptr, item};
}

void ScreenView::stop(std::size_t slot)
{
    if (slot < kAnimSlots) slots_[slot].playing = false;
}

void ScreenView::finish(const Anim* anim, std::size_t item)
{
    if (!anim) return;
    for (const AnimKey& k : anim->keys)
        set_property(item != kKeyItems ? item : static_cast<std::size_t>(std::max(k.item, 0)), k.property,
                     k.property >= 60 ? static_cast<float>(k.value_bits) : k.value);
}

bool ScreenView::advance(std::size_t slot)
{
    if (slot >= kAnimSlots || !slots_[slot].playing || !slots_[slot].anim) return false;
    evaluate(slots_[slot]);
    return true;
}

// anim.md §4, after the original's evaluator (0x202970).
void ScreenView::evaluate(Slot& s)
{
    const auto& keys = s.anim->keys;
    const i32 t = s.time;
    std::size_t i = 0;
    while (i < keys.size()) {
        // One track: consecutive keys of the same item and property.
        std::size_t end = i + 1;
        while (end < keys.size() && keys[end].item == keys[i].item && keys[end].property == keys[i].property) ++end;
        const std::size_t item = s.item != kKeyItems ? s.item : static_cast<std::size_t>(std::max(keys[i].item, 0));
        const bool colour = keys[i].property >= 60;
        auto value_of = [&](const AnimKey& k) { return colour ? static_cast<float>(k.value_bits) : k.value; };

        std::size_t a = end; // last key at or before t
        for (std::size_t k = i; k < end && keys[k].frame <= t; ++k) a = k;
        if (a != end && item < records_.size()) {
            const AnimKey& ka = keys[a];
            if (ka.frame == t || a + 1 == end) {
                if (ka.frame == t) set_property(item, ka.property, value_of(ka));
            } else {
                const AnimKey& kb = keys[a + 1];
                const float va = value_of(ka), vb = value_of(kb);
                const float ta = static_cast<float>(ka.frame), tb = static_cast<float>(kb.frame);
                float v = va;
                constexpr float kEps = 1e-5f;
                if (std::fabs(vb - va) > kEps && tb > ta) {
                    const float u = (static_cast<float>(t) - ta) / (tb - ta);
                    if (kb.shape == AnimShape::Linear) {
                        v = va + (static_cast<float>(t) - ta) * (vb - va) / (tb - ta);
                    } else if (kb.shape == AnimShape::Curve) {
                        const float field = property(item, ka.property);
                        const float e = -std::atan2(field - va, 60.0f * (static_cast<float>(t) - ta));
                        const float d = (60.0f * tb - 60.0f * ta) / 18000.0f;
                        const float p1 = va + d * std::tan(-0.5f * (ka.tangent_out + e));
                        const float p2 = vb + d * std::tan(kb.tangent_in);
                        const float w = 1 - u;
                        v = w * w * w * va + 3 * u * w * w * p1 + 3 * u * u * w * p2 + u * u * u * vb;
                    }
                }
                set_property(item, ka.property, v);
            }
        }
        i = end;
    }
    // anim.md §4: the frame equal to the length is evaluated too; then a looping animation restarts at 0.
    if (t >= s.anim->length) {
        if (s.loop) s.time = 0;
        else s.playing = false;
    } else {
        s.time = t + 1;
    }
}

// screen.md §2.2: parent · translate(x, y) · rotate · scale.
ScreenView::Affine ScreenView::Affine::then(float x, float y, float sx, float sy, float rotation) const
{
    const float rad = rotation * kPi / 180.0f;
    const float cs = std::cos(rad), sn = std::sin(rad);
    const float la = cs * sx, lb = -sn * sy, lc = sn * sx, ld = cs * sy;
    Affine o;
    o.a = a * la + b * lc;
    o.b = a * lb + b * ld;
    o.c = c * la + d * lc;
    o.d = c * lb + d * ld;
    o.tx = a * x + b * y + tx;
    o.ty = c * x + d * y + ty;
    return o;
}

void ScreenView::Affine::apply(float x, float y, float& ox, float& oy) const
{
    ox = a * x + b * y + tx;
    oy = c * x + d * y + ty;
}

TapPlace ScreenView::place_of(std::size_t item) const
{
    TapPlace place;
    bool any = false;
    surround(file_.child_lists.size() - 1, {}, item, false, 0, place, any);
    return place;
}

void ScreenView::surround(std::size_t list, const Affine& parent, std::size_t item, bool inside, int depth, TapPlace& place, bool& any) const
{
    if (depth > kMaxDepth) return;
    const ScreenChildList& cl = file_.child_lists[list];
    for (u32 k = 0; k < cl.count; ++k) {
        const std::size_t index = cl.first + k;
        const bool counts = inside || index == item;
        const Affine m = parent.then(fword(index, W_X), fword(index, W_Y), fword(index, W_SCALE_X), fword(index, W_SCALE_Y), fword(index, W_ROTATION));
        const auto corner = [&](float x, float y) {
            float ax = 0, ay = 0;
            m.apply(x, y, ax, ay);
            place = any ? TapPlace{std::min(place.x0, ax), std::min(place.y0, ay), std::max(place.x1, ax), std::max(place.y1, ay)} : TapPlace{ax, ay, ax, ay};
            any = true;
        };
        const ScreenItemType type = file_.items[index].type;
        if (type == ScreenItemType::Group) {
            const i32 child = iword(index, W_PARAM);
            if (child >= 0 && static_cast<std::size_t>(child) + 1 < file_.child_lists.size())
                surround(static_cast<std::size_t>(child), m, item, counts, depth + 1, place, any);
        } else if (counts && type == ScreenItemType::Polygon) {
            const u32 count = static_cast<u32>(std::clamp(iword(index, W_POLY_COUNT), 0, 16));
            for (u32 i = 0; i < count; ++i) corner(fword(index, W_POLY_FIRST + 3 * i), fword(index, W_POLY_FIRST + 3 * i + 1));
        } else if (counts && iword(index, W_WIDTH) > 0 && iword(index, W_HEIGHT) > 0) {
            const float x = fword(index, W_ORIGIN_X), y = fword(index, W_ORIGIN_Y);
            const float w = static_cast<float>(iword(index, W_WIDTH)), h = static_cast<float>(iword(index, W_HEIGHT));
            for (const float ax : {x, x + w})
                for (const float ay : {y, y + h}) corner(ax, ay);
        }
        if (index == item) return;
    }
}

void ScreenView::draw(Renderer2D& r, TextRenderer* text, float offset_x, float offset_y, float opacity) const
{
    Affine m;
    m.tx = offset_x;
    m.ty = offset_y;
    std::vector<TextToDraw> found;
    draw_list(r, file_.child_lists.size() - 1, m, opacity, 0, {}, &found, kFrontLayer, kBackLayer);
    if (text) draw_texts(r, *text, found);
}

// The game draws strings separately from the screen, after it (screen.md §2.5).
void ScreenView::draw_texts(Renderer2D& r, TextRenderer& text, const std::vector<TextToDraw>& found) const
{
    for (const TextToDraw& t : found) {
        if (!leans_.empty()) r.put(t.lean.side, t.lean.piece);
        if (t.clip.any()) set_clip(r, t.clip);
        text.draw(t.box, texts_[t.item]);
        if (t.clip.any()) r.clear_clip();
    }
    if (!leans_.empty()) r.put(Renderer2D::Place::Middle);
}

void ScreenView::draw_layers(Renderer2D& r, i32 front, i32 back, TextRenderer* text) const
{
    std::vector<TextToDraw> found;
    draw_list(r, file_.child_lists.size() - 1, Affine{}, 1, 0, {}, &found, front, back);
    if (text) draw_texts(r, *text, found);
}

ScreenView::Clip ScreenView::clip_of(std::size_t item) const
{
    return {iword(item, W_CLIP_L), iword(item, W_CLIP_T), iword(item, W_CLIP_R), iword(item, W_CLIP_B)};
}

// screen.md §2.5a: a text box in the root list has its own rectangle; one inside a group has that of the first group of
// the root list on the text's layer, also when that has none (0x204BD0).
ScreenView::Clip ScreenView::text_clip(std::size_t item, int depth) const
{
    if (depth == 0) return clip_of(item);
    const ScreenChildList& root = file_.child_lists.back();
    for (u32 k = 0; k < root.count; ++k) {
        const std::size_t i = root.first + k;
        if (file_.items[i].type == ScreenItemType::Group && iword(i, W_LAYER) == iword(item, W_LAYER)) return clip_of(i);
    }
    return {};
}

// The sprite's number picks a slot of table A (screen.md §2.1a, 0x2044C0 via +0x9C).
PictureSlot ScreenView::picture_slot(std::size_t item) const
{
    const i32 number = iword(item, W_PARAM);
    if (number >= 0 && static_cast<std::size_t>(number) < file_.picture_slots.size()) return file_.picture_slots[static_cast<std::size_t>(number)];
    return PictureSlot{number};
}

void ScreenView::show_picture_of(std::size_t item, const ScreenView& other, std::size_t other_item)
{
    const auto sprite = [](const ScreenView& v, std::size_t i) { return i < v.file_.items.size() && v.file_.items[i].type == ScreenItemType::Sprite; };
    if (!sprite(*this, item) || !sprite(other, other_item)) return;
    for (const u32 w : {W_SPRITE_TEX_W, W_SPRITE_TEX_H, W_SPRITE_REGION_W, W_SPRITE_REGION_H, W_SPRITE_PALETTE}) records_[item][w] = other.records_[other_item][w];
    std::erase_if(borrowed_, [&](const Borrowed& b) { return b.item == item; });
    borrowed_.push_back({item, other.entry_, static_cast<u32>(other.file_.tim2_offset), other.picture_slot(other_item)});
}

void ScreenView::show_own_picture(std::size_t item, std::string key, u32 width, u32 height, std::vector<u8> rgba)
{
    if (item >= file_.items.size() || file_.items[item].type != ScreenItemType::Sprite) return;
    records_[item][W_SPRITE_TEX_W] = records_[item][W_SPRITE_REGION_W] = width;
    records_[item][W_SPRITE_TEX_H] = records_[item][W_SPRITE_REGION_H] = height;
    std::erase_if(borrowed_, [&](const Borrowed& b) { return b.item == item; });
    borrowed_.push_back({item, 0, 0, {}, std::move(key), width, height, std::move(rgba)});
}

void ScreenView::set_clip(Renderer2D& r, const Clip& c) // a zero right or bottom is the screen's edge
{
    r.set_clip(c.left, c.top, c.right ? c.right : 640, c.bottom ? c.bottom : 448);
}

void ScreenView::draw_list(Renderer2D& r, std::size_t list, const Affine& parent, float opacity, int depth,
                           const Clip& parent_clip, std::vector<TextToDraw>* texts, i32 front, i32 back) const
{
    if (depth > kMaxDepth) return;
    const ScreenChildList& cl = file_.child_lists[list];
    // Last to first: the first item ends up on top (screen.md §2.6).
    for (u32 k = cl.count; k-- > 0;) {
        const std::size_t index = cl.first + k;
        if (!visible(index)) continue;
        const ScreenItem& item = file_.items[index];
        if (item.type != ScreenItemType::Group && (iword(index, W_LAYER) < front || iword(index, W_LAYER) > back)) continue;
        if (depth == 0 && !leans_.empty()) r.put(leans_[index].side, leans_[index].piece);
        const std::size_t first_text = texts ? texts->size() : 0;
        const Affine m = parent.then(fword(index, W_X), fword(index, W_Y), fword(index, W_SCALE_X),
                                     fword(index, W_SCALE_Y), fword(index, W_ROTATION));
        const float alpha = opacity * fword(index, W_OPACITY);
        const i32 width = iword(index, W_WIDTH), height = iword(index, W_HEIGHT);
        const float ox = fword(index, W_ORIGIN_X), oy = fword(index, W_ORIGIN_Y);

        // Clip rectangle in screen space (screen.md §2.2); a group's cuts what is in it.
        const Clip own = clip_of(index);
        const Clip& clip = own.any() ? own : parent_clip;
        const bool clipped = clip.any() && item.type != ScreenItemType::Group && item.type != ScreenItemType::Text;
        if (clipped) set_clip(r, clip);

        switch (item.type) {
        case ScreenItemType::Sprite: {
            const auto lent = std::find_if(borrowed_.begin(), borrowed_.end(), [&](const Borrowed& b) { return b.item == index; });
            const Borrowed* const other = lent != borrowed_.end() ? &*lent : nullptr;
            const bool ours = other && !other->key.empty();
            const u32 entry = other ? other->entry : entry_, tim2_offset = other ? other->tim2_offset : static_cast<u32>(file_.tim2_offset);
            const PictureSlot slot = other ? other->slot : picture_slot(index);
            const i32 picture = slot.picture;
            if ((!tim2_offset && !ours) || width <= 0 || height <= 0 || picture < 0 || alpha <= 0) break;
            const u32 palette = static_cast<u32>(std::max(iword(index, W_SPRITE_PALETTE), 0));
            const PictureRef ref{entry, tim2_offset, static_cast<u32>(picture), palette};
            const Texture* tex = ours ? r.texture_from_rgba(other->key, other->width, other->height, other->rgba) : r.texture(ref, false);
            if (!tex) break;
            // Sampled: u from slot.u0 × texture width to slot.u1 × region width, v likewise (screen.md §2.1a).
            const float tw = static_cast<float>(tex->width), th = static_cast<float>(tex->height);
            const float u0 = slot.u0 * static_cast<float>(iword(index, W_SPRITE_TEX_W)) / tw;
            const float v0 = slot.v0 * static_cast<float>(iword(index, W_SPRITE_TEX_H)) / th;
            const float u1 = slot.u1 * static_cast<float>(iword(index, W_SPRITE_REGION_W)) / tw;
            const float v1 = slot.v1 * static_cast<float>(iword(index, W_SPRITE_REGION_H)) / th;
            const float x0 = ox, y0 = oy, x1 = ox + static_cast<float>(width), y1 = oy + static_cast<float>(height);
            // The GS modulates: texture × colour / 128, so a channel above 128 brightens the picture. Up to 128 the
            // vertex colour is 2 × channel; above, the channel itself with the renderer's colour scale at 2.
            const u32 col = word(index, W_SPRITE_COLOR);
            const bool bright = ((col >> 16) & 0xFF) > 128 || ((col >> 8) & 0xFF) > 128 || (col & 0xFF) > 128;
            const auto channel = [bright](u32 c) { return static_cast<u8>(bright ? c : std::min<u32>(c * 2, 255)); };
            const Rgba c{channel((col >> 16) & 0xFF), channel((col >> 8) & 0xFF), channel(col & 0xFF), to_u8(alpha)};
            const Blend blend = blend_mode(word(index, W_SPRITE_BLEND));
            // The part of the sprite between two shares of its width and height.
            const auto part = [&](const Texture* t, float l, float tp, float rt, float b, bool own_picture, Rgba colour) {
                if (rt <= l || b <= tp) return;
                Vertex2D v[4];
                const float at[4][2] = {{l, tp}, {rt, tp}, {l, b}, {rt, b}};
                for (int i = 0; i < 4; ++i) {
                    const float px = at[i][0], py = at[i][1];
                    m.apply(x0 + (x1 - x0) * px, y0 + (y1 - y0) * py, v[i].x, v[i].y);
                    v[i].u = own_picture ? static_cast<float>(i & 1) : u0 + (u1 - u0) * px;
                    v[i].v = own_picture ? static_cast<float>(i >> 1) : v0 + (v1 - v0) * py;
                    v[i].color = colour;
                }
                r.draw_strip(t, v, 4, own_picture ? Blend::Alpha : blend, bright && !own_picture ? 2.0f : 1.0f);
            };
            const auto spots = r.shown_keys() && !ours ? button_spots(entry, static_cast<u32>(picture)) : std::span<const ButtonSpot>{};
            if (spots.empty()) {
                part(tex, 0, 0, 1, 1, false, c);
                break;
            }
            draw_with_keys(
                r, tex, spots, {u0, v0, u1, v1}, entry_ == kHelpBarEntry && palette != 0, to_u8(alpha),
                [&](float l, float top, float right, float bottom) { part(tex, l, top, right, bottom, false, c); },
                [&](const Texture* t, float l, float top, float right, float bottom, Rgba colour) {
                    part(t, l, top, right, bottom, true, colour);
                });
            break;
        }
        case ScreenItemType::Polygon: {
            const std::size_t count = std::min<std::size_t>(static_cast<std::size_t>(std::max(iword(index, W_POLY_COUNT), 0)), 16);
            if (count < 3) break;
            Vertex2D v[16];
            for (std::size_t i = 0; i < count; ++i) {
                const u32 base = W_POLY_FIRST + 3 * static_cast<u32>(i);
                // screen.md §2.4: no origin for polygons. 0x2048F0 translates the item's matrix by −origin, undoing
                // the +origin every item's matrix carries, so the vertices sit relative to (x, y) as stored (the 35
                // polygons with an origin on the disc have it equal to their vertices' top-left corner).
                m.apply(fword(index, base), fword(index, base + 1), v[i].x, v[i].y);
                const u32 argb = word(index, base + 2);
                v[i].color = {static_cast<u8>(argb >> 16), static_cast<u8>(argb >> 8), static_cast<u8>(argb),
                              to_u8(static_cast<float>(argb >> 24) / 255.0f * alpha)};
            }
            // What darkens the whole screen darkens the whole window, where a wide picture is drawn.
            const auto at_corner = [](const Vertex2D& p) { return (p.x == 0 || p.x == kScreenWidth) && (p.y == 0 || p.y == kScreenHeight); };
            if (r.in_middle() && count == 4 && std::all_of(v, v + count, at_corner))
                for (Vertex2D& p : std::span(v, count)) p.x += p.x == 0 ? -r.margin() : r.margin();
            r.draw_strip(nullptr, v, count);
            break;
        }
        case ScreenItemType::Group: {
            const i32 child = iword(index, W_PARAM);
            if (child >= 0 && static_cast<std::size_t>(child) + 1 < file_.child_lists.size())
                draw_list(r, static_cast<std::size_t>(child), m, alpha, depth + 1, clip, texts, front, back);
            break;
        }
        case ScreenItemType::Text: {
            if (!texts || texts_[index].empty()) break;
            // screen.md §2.5: the box's own position in screen space, rounded; its size unscaled.
            const i32 x = static_cast<i32>(std::floor(m.tx + 0.5f));
            const i32 y = static_cast<i32>(std::floor(m.ty + 0.5f));
            TextBox b;
            b.x0 = x;
            b.y0 = y;
            b.x1 = x + width;
            b.y1 = y + height;
            b.slot = static_cast<u32>(std::max(iword(index, W_PARAM), 0));
            b.align = word(index, W_PARAM2);
            b.opacity = alpha;
            b.palette = text_palettes_[index];
            texts->push_back({index, b, text_clip(index, depth), {}});
            break;
        }
        }
        if (clipped) r.clear_clip();
        if (depth == 0 && !leans_.empty() && texts)
            for (std::size_t i = first_text; i < texts->size(); ++i) (*texts)[i].lean = leans_[index];
    }
    if (depth == 0 && !leans_.empty()) r.put(Renderer2D::Place::Middle);
}

} // namespace txrd2r
