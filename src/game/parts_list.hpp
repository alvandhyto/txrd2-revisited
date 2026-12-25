// The shared parts list, screen 8 = 19,617 (frontend.md §15.11), filled as the game's 0x21A180 does: STATE CAR's
// PARTS sheet, PARTS LIBRARY's SCRAP PARTS and, later, the parts shop.
#pragma once

#include "input/menu_code.hpp"
#include "game/parts_motion.hpp"
#include "menu/frame_cursor.hpp"
#include "menu/screen_view.hpp"

#include <optional>
#include <vector>

namespace txrd2r {

class PaintTable;
class SaveState;
class TextBank;
class Vfs;

class PartsList {
public:
    static constexpr u32 kEntry = 19617;
    static constexpr int kRows = 10;

    bool load(const Vfs& vfs, const AnimBank* anims);
    ScreenView* screen() { return screen_ ? &*screen_ : nullptr; }

    // §15.11: the owned parts in id order, less categories 4, 35 and 38; `fitted` are tagged "Equip". The cursor goes
    // to the first row unless `keep` and the part under it is still listed.
    void build(const SaveState& save, std::vector<int> fitted, bool keep = false);
    // The same list with parts the page picked, none tagged (the course selection's tyres, §23.3). `keep`: the cursor stays
    // on its place, or on the last row (the parts shop's, §24.5).
    void build_from(std::vector<int> ids, bool keep = false);
    // The parts on a car: every row tagged, and no numbers (the parts shop's EQUIPMENT PARTS, §24.5).
    void build_on_car(std::vector<int> ids, bool keep = false);
    // Up / down a row, L2 / R2 a screen of rows. Returns whether the code was a move (a sound was played).
    bool handle(MenuCode code);
    // Texts, icons, tags, the page labels, the arrows and the thumb for this frame.
    void fill(const TextBank& bank, const PaintTable* paints, const SaveState& save);
    void advance();
    // Its way in and out, for the pages that play them (the parts shop's, §24.6).
    void open();
    void close();
    bool moving() const;
    void draw(Renderer2D& r, TextRenderer* text) const;

    int size() const { return static_cast<int>(ids_.size()); }
    // The part under the cursor, or −1 for an empty list.
    int current() const { return ids_.empty() ? -1 : ids_[static_cast<std::size_t>(cursor_)]; }
    bool fitted(int id) const;

private:
    void start_cursor();
    const Anim* anim(u32 n) const;

    std::optional<ScreenView> screen_;
    const AnimBank* anims_ = nullptr;
    FrameCursor frames_;
    RowSlide slide_;
    std::vector<int> ids_, fitted_;
    int cursor_ = 0, row_ = 0;
    bool counts_ = true;
};

} // namespace txrd2r
