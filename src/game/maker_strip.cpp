#include "game/maker_strip.hpp"

#include "base/log.hpp"
#include "formats/text.hpp"
#include "menu/text_draw.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <utility>

namespace txrd2r {

namespace {

// 19,593: arrows, 8 tiles, frames, the name pill; 19,592: the big logo in the circle. Both draw maker pictures 0-19
// (alphabetical by brand name); this table from the maker's string is read off the pictures [I] (the game's own is not
// traced). -1 = no picture.
constexpr u32 kStrip = 19593, kLogo = 19592;
constexpr std::array<int, 22> kPictures{1, 5, 8, 9, 10, 11, 16, 17, 18, 0, 2, 6, 7, 12, 13, 14, 19, 15, -1, -1, -1, -1};
constexpr int kTiles = 7;     // the 8th tile slot sits under the right arrow; 7 show in the screenshots
constexpr float kTileStep = 72.0f;

int picture(int maker) { return maker >= 0 && maker < static_cast<int>(kPictures.size()) ? kPictures[static_cast<std::size_t>(maker)] : -1; }

} // namespace

void MakerStrip::load(const Vfs& vfs)
{
    std::string error;
    if (auto v = ScreenView::load(vfs, kStrip, &error)) strip_ = std::move(*v);
    if (auto v = ScreenView::load(vfs, kLogo, &error)) logo_ = std::move(*v);
    if (!strip_ || !logo_) TXRD2R_LOG_ERROR("the makers' strip: %s", error.c_str());
}

// The big logo in the circle, the strip with the current maker framed in gold, the name pill and the strip's arrows.
void MakerStrip::draw(Renderer2D& r, TextRenderer* text, const std::vector<int>& makers, int cursor)
{
    if (makers.empty() || !strip_ || !logo_) return;
    const int n = static_cast<int>(makers.size());
    first_ = std::clamp(std::clamp(first_, cursor - kTiles + 1, cursor), 0, std::max(0, n - kTiles));
    const int current = makers[static_cast<std::size_t>(cursor)];

    ScreenView& logo = *logo_;
    logo.set_visible(logo.item_by_id(1), false);
    logo.set_visible(logo.item_by_id(0), picture(current) >= 0);
    if (picture(current) >= 0) logo.set_property(logo.item_by_id(0), 0, static_cast<float>(picture(current)));
    logo.draw(r, text);

    ScreenView& s = *strip_;
    for (int i = 0; i < kTiles; ++i) {
        const int m = first_ + i;
        const int pic = m < n ? picture(makers[static_cast<std::size_t>(m)]) : -1;
        const std::size_t tile = s.item_by_id(11 + i), frame = s.item_by_id(19 + i);
        s.set_visible(tile, pic >= 0);
        s.set_visible(frame, m < n);
        if (pic >= 0) s.set_property(tile, 0, static_cast<float>(pic));
        // the frame picture's 8 palettes are its fade-in; 7 = fully in (light box, dark edge) [C by eye]
        s.set_property(frame, 23, 7.0f);
    }
    s.set_visible(s.item_by_id(11 + kTiles), false);
    s.set_visible(s.item_by_id(19 + kTiles), false);
    // gold frame: item 4 moved onto the current tile; the other copies stay hidden [I]
    for (int i = 0; i < kTiles; ++i) s.set_visible(s.item_by_id(4 + i), i == 0);
    s.set_property(s.item_by_id(4), 2, -8.0f + kTileStep * static_cast<float>(cursor - first_));
    // both strip arrows show in the screenshots, also at the first maker
    s.set_visible(s.item_by_id(0), n > 1);
    s.set_visible(s.item_by_id(1), n > 1);
    if (const TextBank* bank = text ? text->bank() : nullptr) s.set_text(s.item_by_id(27), bank->string(static_cast<u32>(current)));
    s.draw(r, text);
}

} // namespace txrd2r
