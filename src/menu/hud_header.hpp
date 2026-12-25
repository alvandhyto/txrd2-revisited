// The front end's top bar (screen 0 = archive entry 19,582, docs/specs/frontend.md §12.4): DAY or NIGHT and the
// weekday, the day count, month and week, the weather, the sky strip and the player's money. Shared by the shop pages (dealer showroom first).
#pragma once

#include "menu/screen_view.hpp"

#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class Renderer2D;
class SaveState;
class TextBank;
class TextRenderer;
class Vfs;

// An amount in CP as the front end writes it (0x222A40, 0x229300; frontend.md §12.4): strings 800-804 with the amount
// in thousands as 3-digit groups and ",000" after them, the digits in `digit_palette`, then a switch to `cp_palette`
// and glyph 0x21 (the "cp" / "CP" sign of the box's font).
std::vector<u16> cp_text(const TextBank& bank, u32 thousands, u32 digit_palette, u32 cp_palette);

// Money as the front end writes it: the stored value is in thousands — 2,000 at a new game shows as
// "2, 000, 000CP", the GARAIYA's 9,480 as "9, 480, 000CP" (real-game screenshots).
std::string format_cp(u64 value_in_thousands);

// The day, month, week and weekday on items 0 to 9 and 13 of a screen: the front end's bar, and the same in a race.
// The pictures of MON to SUN start at `first_weekday_slot`; the day shows at most `most_days`.
void show_date(ScreenView& v, int day, int first_weekday_slot, int most_days);

class HudHeader {
public:
    bool load(const Vfs& vfs);
    // The save's day, hour, weather and money. `bank`: the text bank, for the money's format (black digits, navy "CP"); without
    // it, plain ASCII. `course`: the pages that have chosen one show the weather there, which is snow on two of them.
    void set(const SaveState& save, const TextBank* bank = nullptr, int course = -1);
    void draw(Renderer2D& r, TextRenderer* text);

private:
    std::optional<ScreenView> view_;
};

} // namespace txrd2r
