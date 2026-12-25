// The shared parts list (frontend.md §15.11, specs/parts.md).
#include "game/parts_list.hpp"

#include "audio/menu_sound.hpp"
#include "formats/anim.hpp"
#include "formats/car_model.hpp"
#include "formats/text.hpp"
#include "game/parts.hpp"
#include "save/save_state.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <string>

namespace txrd2r {

namespace {

// 19,617: row r has texts 29 + 3r (name), 30 + 3r (value), 31 + 3r (count, string 806), the category icon 18 + r
// (picture 0x219E90(category)), the "Equip" tag 7 + r (group 140), the row group 62 + r and its bar group 125 + r;
// group 143 holds the cursor bars [I: by look]. 11 rows are laid out, 10 show.
constexpr i32 kName = 29, kIcon = 18, kEquip = 7, kRowGroup = 62, kRowBar = 125, kCursorGroup = 143, kUpArrow = 0,
              kDownArrow = 1, kPageDown = 136, kPageUp = 137;
constexpr u32 kCountFormat = 806, kNoneOwned = 837; // "--"
constexpr i32 kPictureProperty = 0;
// the scroll bar (group 139): items 2 and 3 the thumb, on a 224-px track from y 32 [I: as the car list's]
constexpr float kScrollTop = 32, kScrollTrack = 224;
constexpr std::size_t kIn = 0, kOut = 1, kBlink = 2;
constexpr i32 kMarks = 140, kArrows = 138; // the icons and tags; the two arrows
constexpr u32 kInAnim = 600, kOutAnim = 601, kDownAnim = 604, kUpAnim = 605, kBlinkAnim = 586;

// 0x219E90: the category's icon picture on 19,617 (9 engine … 16 dress up)
int part_icon(int cat)
{
    if (cat <= 3) return 9;
    if (cat <= 8) return 10;
    if (cat <= 13) return 11;
    if (cat <= 21) return 12;
    if (cat <= 23) return 13;
    if (cat <= 28) return 14;
    if (cat <= 38) return 16;
    return 15;
}

} // namespace

bool PartsList::load(const Vfs& vfs, const AnimBank* anims)
{
    anims_ = anims;
    std::string error;
    if (auto v = ScreenView::load(vfs, kEntry, &error)) screen_ = std::move(*v);
    return screen_.has_value();
}

void PartsList::build(const SaveState& save, std::vector<int> fitted, bool keep)
{
    std::vector<int> ids;
    // §15.11: 0x21A180 mode 0 also leaves out the NORMAL parts (its mask 0x502F60); those are never owned
    for (int id = 0; id < kPartCount; ++id) {
        const int cat = decode_part(id).category;
        if (cat < 0 || cat == 4 || cat == 35 || cat == 38 || !save.part_owned(id)) continue;
        ids.push_back(id);
    }
    build_from(std::move(ids), keep);
    fitted_ = std::move(fitted);
}

void PartsList::build_from(std::vector<int> ids, bool keep)
{
    const int was = current();
    ids_ = std::move(ids);
    fitted_.clear();
    counts_ = true;
    const int n = size();
    if (keep && n > 0) {
        // the cursor stays on its row, on the same part if it is still there [I]
        const auto it = std::lower_bound(ids_.begin(), ids_.end(), was);
        cursor_ = std::min(static_cast<int>(it - ids_.begin()), n - 1);
        row_ = std::clamp(row_, 0, std::min(cursor_, std::min(kRows, n) - 1));
        row_ = std::max(row_, cursor_ - (n - std::min(kRows, n)));
    } else {
        cursor_ = row_ = 0;
    }
    start_cursor();
}

void PartsList::build_on_car(std::vector<int> ids, bool keep)
{
    build_from(std::move(ids), keep);
    fitted_ = ids_;
    counts_ = false;
}

const Anim* PartsList::anim(u32 n) const { return anims_ ? anims_->get(n) : nullptr; }

void PartsList::open()
{
    if (!screen_) return;
    screen_->stop(kOut);
    screen_->play(kIn, anim(kInAnim), false);
}
void PartsList::close()
{
    if (!screen_) return;
    slide_.stop();
    frames_.deactivate();
    screen_->play(kOut, anim(kOutAnim), false);
}
bool PartsList::moving() const { return screen_ && (screen_->playing(kIn) || screen_->playing(kOut)); }

void PartsList::advance()
{
    if (screen_)
        for (const std::size_t slot : {kIn, kOut, kBlink}) screen_->advance(slot);
    slide_.advance();
    frames_.advance();
}

void PartsList::start_cursor()
{
    slide_.stop();
    if (screen_) {
        screen_->play(kBlink, anim(kBlinkAnim), true, screen_->item_by_id(kArrows));
        frames_.attach(&*screen_, kCursorGroup);
        frames_.restart(size() > 0 ? row_ : -1, nullptr); // no pulse: the bar is solid in the screenshots [C by eye]
    }
}

bool PartsList::handle(MenuCode code)
{
    const int n = size();
    int to = cursor_;
    if (code == MenuCode::Up) to -= 1;
    else if (code == MenuCode::Down) to += 1;
    else if (code == MenuCode::L2) to -= kRows;
    else if (code == MenuCode::R2) to += kRows;
    else return false;
    // the cursor row moves until it reaches the top or bottom row, then the rows scroll [C by eye: three screenshots]
    to = std::clamp(to, 0, std::max(n - 1, 0));
    play_menu_sound(to == cursor_ ? kMenuSoundRefused : kMenuSoundCursor);
    // 0x221C10: from the last row on down, and from the first on up, the rows slide by one, also for a whole screen
    const int last = std::min(kRows, n) - 1;
    if (screen_ && to != cursor_ && row_ == (to > cursor_ ? last : 0)) slide_.start(*screen_, anim(to > cursor_ ? kDownAnim : kUpAnim), to > cursor_ ? 1 : -1);
    row_ = std::clamp(row_ + (to - cursor_), 0, std::max(last, 0));
    cursor_ = to;
    frames_.set(row_, nullptr);
    return true;
}

bool PartsList::fitted(int id) const { return std::find(fitted_.begin(), fitted_.end(), id) != fitted_.end(); }

void PartsList::fill(const TextBank& bank, const PaintTable* paints, const SaveState& save)
{
    if (!screen_) return;
    ScreenView& v = *screen_;
    const int n = size();
    const int top = cursor_ - row_;
    for (int r = 0; r <= kRows; ++r) {
        const int i = slide_.entry(top, r, kRows);
        const bool shown = i >= 0 && i < n;
        for (i32 id : {kRowGroup + r, kRowBar + r, kIcon + r}) v.set_visible(v.item_by_id(id), shown);
        if (!shown) {
            v.set_visible(v.item_by_id(kEquip + r), false);
            continue;
        }
        const int part = ids_[static_cast<std::size_t>(i)];
        v.set_text(v.item_by_id(kName + 3 * r), part_name(bank, part));
        v.set_text(v.item_by_id(kName + 3 * r + 1), part_value(bank, paints, part));
        v.set_text(v.item_by_id(kName + 3 * r + 2), !counts_ ? std::vector<u16>{}
                                                    : save.part_count(part) == 0 ? bank.string(kNoneOwned)
                                                                    : format_text(bank.string(kCountFormat), {TextArg::num(save.part_count(part))}));
        v.set_property(v.item_by_id(kIcon + r), kPictureProperty, static_cast<float>(part_icon(decode_part(part).category)));
        v.set_visible(v.item_by_id(kEquip + r), fitted(part));
    }
    // L2 PAGE UP / R2 PAGE DOWN while the cursor can move that way; the arrows while rows are hidden that way
    // [C by eye: the three screenshots]
    // Only the bare rows come in and go out: no texts, icons, cursor, labels or arrows [C: 0x21A180].
    const bool still = !moving();
    for (const i32 id : {kMarks, kCursorGroup, kArrows}) v.set_visible(v.item_by_id(id), still);
    v.set_visible(v.item_by_id(kPageUp), still && cursor_ > 0);
    v.set_visible(v.item_by_id(kPageDown), still && cursor_ < n - 1);
    v.set_visible(v.item_by_id(kUpArrow), top > 0);
    v.set_visible(v.item_by_id(kDownArrow), top + kRows < n);
    if (n > 0) {
        const float length = kScrollTrack * static_cast<float>(std::min(kRows, n)) / static_cast<float>(n);
        for (i32 id : {2, 3}) {
            v.set_property(v.item_by_id(id), 3, kScrollTop + kScrollTrack * (static_cast<float>(top) - slide_.behind()) / static_cast<float>(n));
            v.set_property(v.item_by_id(id), 13, length / 16.0f);
        }
    }
}

void PartsList::draw(Renderer2D& r, TextRenderer* text) const
{
    if (screen_) screen_->draw(r, moving() ? nullptr : text);
}

} // namespace txrd2r
