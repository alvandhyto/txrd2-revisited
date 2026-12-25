// What the pages PARTS LIBRARY and PARTS SHOP have in common (docs/specs/frontend.md §17.10 and §24.6): their screens, the
// ways in and out, and the cursors that wait for them.
#pragma once

#include "game/front_end.hpp"
#include "menu/frame_cursor.hpp"
#include "menu/screen_view.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace txrd2r {

class PartsPage : public FrontEndPage {
protected:
    // A screen's animations: the way in (slot 0, a second one in slot 3), a loop (slot 2) and the way out (slot 1).
    static constexpr std::size_t kIn = 0, kOut = 1, kLoop = 2, kIn2 = 3, kPageSlots = 4;
    static constexpr int kArrowBlink = 584;
    struct ScreenAnims {
        u32 entry;
        int in, in2, loop, out; // -1: none
        i32 arrows = -1;        // the arrows of what scrolls or counts; they blink in the loop's slot
    };

    // `table` has to outlive the page.
    explicit PartsPage(std::span<const ScreenAnims> table) : table_(table) {}

    // The screens of the table and `more`; false when one is missing.
    bool load_screens(const Vfs& vfs, const std::vector<u32>& more);

    const Anim* anim(int n) const { return fe_ && n >= 0 ? fe_->anim(static_cast<u32>(n)) : nullptr; }
    ScreenView& view(u32 entry) { return views_.at(entry); }
    void visible(u32 entry, i32 item, bool on) { view(entry).set_visible(view(entry).item_by_id(item), on); }
    void property(u32 entry, i32 item, i32 which, float value) { view(entry).set_property(view(entry).item_by_id(item), which, value); }
    void put(u32 entry, i32 item, std::vector<u16> glyphs, u32 palette = 0)
    {
        view(entry).set_text(view(entry).item_by_id(item), std::move(glyphs), palette);
    }

    // 0x222580: one of a group's icons, the others faint; -1: all of them
    void light(u32 entry, i32 group, int index)
    {
        ScreenView& v = view(entry);
        const auto icons = v.children(v.item_by_id(group));
        for (std::size_t i = 0; i < icons.size(); ++i) v.set_property(icons[i], 15, index < 0 || static_cast<int>(i) == index ? 1.0f : 0.3f);
    }

    const ScreenAnims* anims_of(u32 entry) const
    {
        const auto it = std::find_if(table_.begin(), table_.end(), [&](const ScreenAnims& o) { return o.entry == entry; });
        return it == table_.end() ? nullptr : &*it;
    }
    // Starts a screen's way in. `wait`: nothing can be pressed before it is over.
    void open(u32 entry, bool wait = true);
    // §24.6: the arrows blink from the start again after each slide
    void blink_arrows(u32 entry);
    // Plays a screen's way out, then does `then`; at once for one without.
    void close(u32 entry, std::function<void()> then);
    // a screen is on its way in or out
    bool moving() const { return after_ || !opening_.empty(); }
    // this one is on its way out
    bool leaving(u32 entry) { return after_ && out_ == &view(entry); }
    // A cursor, from when the screens are in.
    void pulse(FrameCursor& frames, u32 entry, i32 group, int at);
    // Another animation to wait for before the keys work.
    void wait_for(u32 entry, std::size_t slot) { opening_.push_back({&view(entry), slot}); }
    // Once a tick, after the keys. `list_moving`: the shared list, which has its own ways (after_ without out_).
    void advance_screens(bool list_moving);

    FrontEnd* fe_ = nullptr;
    std::map<u32, ScreenView> views_;
    FrameCursor cursor_frames_, header_frames_, window_frames_;
    bool outside_ = true; // the screens came all together, not one after another
    std::vector<std::pair<ScreenView*, std::size_t>> opening_; // ways in that keep the keys away
    ScreenView* out_ = nullptr;                                // the screen on its way out, or the shared list
    std::function<void()> after_;                              // what comes when it is gone

private:
    std::span<const ScreenAnims> table_;
    std::vector<std::pair<FrameCursor*, int>> cursors_; // the cursors that show when the ways in are over
};

} // namespace txrd2r
