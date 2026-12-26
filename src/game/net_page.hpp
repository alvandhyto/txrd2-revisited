// What CONNECTION NET's four pages, RIVAL INFO and RECORD CHALLENGE have in common (docs/specs/connection_net.md §6,
// rival_info.md, record_challenge.md): states that go and come with their screens' animations, over the same background,
// which moves in CONNECTION NET.
#pragma once

#include "audio/menu_sound.hpp"
#include "base/log.hpp"
#include "formats/text.hpp"
#include "game/front_end.hpp"
#include "input/menu_code.hpp"
#include "menu/dialog.hpp"
#include "menu/frame_cursor.hpp"
#include "menu/help_bar.hpp"
#include "menu/hud_header.hpp"
#include "menu/screen_view.hpp"
#include "menu/text_draw.hpp"
#include "save/system_data.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace txrd2r {

class NetPage : public FrontEndPage {
public:
    void enter(GameContext& ctx, FrontEnd& fe) final
    {
        fe_ = &fe;
        save_ = ctx.system_data ? &ctx.system_data->state() : nullptr;
        std::string error = "no save";
        std::vector<u32> entries{background_};
        for (const u32 e : entries_) entries.push_back(e);
        for (const u32 e : entries) {
            auto s = save_ ? ScreenView::load(ctx.vfs, e, &error) : std::nullopt;
            if (!s) break;
            screens_.push_back({std::move(*s), false});
        }
        if (screens_.size() != entries.size() || !begin(ctx, &error)) {
            TXRD2R_LOG_ERROR("page %d: %s", fe.page, error.c_str());
            screens_.clear();
            fe.request_page(home(), true);
            left_ = true;
            return;
        }
        hud_.load(ctx.vfs);
        message_.load(ctx.vfs, Dialog::Kind::Message);
        question_.load(ctx.vfs, Dialog::Kind::YesNo);
        ScreenView& back = screens_[0].view;
        screens_[0].shown = true;
        if (background_ == kBackground) {
            if (fe.previous_page == kGaragePage) bring(0, 131);
            else back.finish(anim(131));
            back.play(2, anim(132), true);
            back.play(3, anim(133), true);
        }
        opening_ = true;
        open(-1);
    }

    void tick(GameContext& ctx, FrontEnd& fe) final
    {
        if (left_) return;
        const MenuCode code = reader_.next(ctx.pad);
        if (steady() && !sliding()) handle(code);
        advance();
        const TextBank* bank = fe.text ? fe.text->bank() : nullptr;
        if (!bank || left_) return;
        fill(*bank);
        if (question_.shown()) question_.frame(fe.text, answer_, words(*bank));
        if (message_.shown()) message_.frame(fe.text, 0, words(*bank));
        fe.help_hints = hints();
    }

    void draw(GameContext& ctx, FrontEnd& fe) final
    {
        if (screens_.empty()) return;
        Renderer2D& r = ctx.renderer;
        for (const Screen& s : screens_) {
            if (s.shown) s.view.draw(r, fe.text);
            if (static_cast<std::size_t>(&s - screens_.data()) == behind()) draw_behind(ctx);
        }
        draw_over(ctx);
        const TextBank* bank = fe.text ? fe.text->bank() : nullptr;
        if (with_header()) {
            hud_.set(*save_, bank);
            hud_.draw(r, fe.text);
        }
        if (message_.shown()) message_.draw(r, fe.text);
        if (question_.shown()) question_.draw(r, fe.text);
        if (!fe.help_bar || !bank || !with_help()) return;
        const std::vector<u16> line = help(*bank);
        if (line.empty()) fe.help_bar->draw(r, fe.text, -1, fe.help_hints);
        else fe.help_bar->draw(r, fe.text, line, fe.help_hints);
    }

protected:
    static constexpr int kYes = 0, kNo = 1;
    static constexpr u32 kBackground = 19378, kArrowPulse = 584, kBlank = 814;
    static constexpr u32 kPlainHints = HelpBar::kHintShortcut | HelpBar::kHintOk | HelpBar::kHintCancel, kQuestionHints = HelpBar::kHintOk | HelpBar::kHintCancel;
    static constexpr std::size_t kPulseSlot = 2, kLastLoop = 4, kFirstPartSlot = 5; // 2 to 4: what goes on by itself
    static constexpr u32 kUnreadPalette = 3;
    static constexpr i32 kPicture = 23, kOpacity = 15;

    explicit NetPage(std::vector<u32> entries, u32 background = kBackground) : background_(background), entries_(std::move(entries)) {}

    // The page's own: what else it needs, what it does with the pad, and its states. `from` -1: from another page.
    virtual bool begin(GameContext&, std::string*) { return true; }
    virtual void handle(MenuCode code) = 0;
    virtual void close(int to) = 0;       // the state goes: `to` -1 for another page
    virtual void left(int) {}             // and is gone: what it leaves in the save
    virtual void open(int from) = 0;      // state_ comes
    virtual void move() {}                // once a frame
    virtual void draw_behind(GameContext&) {} // after the screen `behind`, the background for most
    virtual std::size_t behind() const { return 0; }
    virtual void draw_over(GameContext&) {} // over all but the windows
    virtual bool timed(int page) const { return page == kGaragePage || page == kRivalInfoPage; } // with the front end's timer (0x20C5C0)
    virtual int home() const { return kGaragePage; } // where a page that can't open goes
    virtual bool with_header() const { return true; } // the bar with the money and the date
    virtual bool with_help() const { return true; } // the bar at the bottom
    virtual bool sliding() const { return false; } // no input until it is over
    virtual void fill(const TextBank& bank) = 0;
    virtual std::vector<u16> words(const TextBank&) const { return {}; } // of a window
    virtual std::vector<u16> help(const TextBank& bank) const { return bank.string(kBlank); }
    virtual u32 hints() const { return kPlainHints; }

    const Anim* anim(u32 n) const { return fe_ ? fe_->anim(n) : nullptr; }
    ScreenView& view(std::size_t i) { return screens_[i].view; } // 1 is the first of the page's own
    void put(std::size_t s, i32 item, std::vector<u16> glyphs, u32 palette = 0) { view(s).set_text(view(s).item_by_id(item), std::move(glyphs), palette); }
    void show(std::size_t s, i32 item, bool visible) { view(s).set_visible(view(s).item_by_id(item), visible); }
    void set(std::size_t s, i32 item, i32 property, int value) { view(s).set_property(view(s).item_by_id(item), property, static_cast<float>(value)); }
    bool shown(std::size_t s) const { return screens_[s].shown; }

    void bring(std::size_t s, u32 with)
    {
        screens_[s].shown = true;
        view(s).play(0, anim(with), false);
        moving_.push_back({s, 0, false});
    }
    // A part of a screen comes or goes, and the state waits for it: in a slot of its own, from kFirstPartSlot.
    void run(std::size_t s, std::size_t slot, u32 with)
    {
        screens_[s].shown = true;
        view(s).play(slot, anim(with), false);
        moving_.push_back({s, slot, false});
    }
    // At once: as `with` leaves it.
    void appear(std::size_t s, u32 with = 0)
    {
        screens_[s].shown = true;
        if (with != 0) view(s).finish(anim(with));
    }
    void vanish(std::size_t s) { screens_[s].shown = false; }
    void take(std::size_t s, u32 with)
    {
        if (!screens_[s].shown) return;
        view(s).play(1, anim(with), false);
        moving_.push_back({s, 1, true});
    }
    // The list's or the text's arrows blink from the start again.
    void blink(std::size_t s, i32 group) { view(s).play(kPulseSlot, anim(kArrowPulse), true, view(s).item_by_id(group)); }

    // A list's cursor to entry `to`, `rows` of them shown; whether the rows have to move.
    struct ListPlace {
        int top = 0, row = 0;
        int cursor() const { return top + row; }
        bool step(int by, int rows) // by one
        {
            if (row + by >= 0 && row + by < rows) {
                row += by;
                return false;
            }
            top += by;
            return true;
        }
        void page(int by, int rows, int n) // a page of them on or back, the row stays; from the last page to the list's end (0x2216D0)
        {
            const int last = std::max(n - rows, 0);
            if (by > 0 ? top >= last : top <= 0) row = by > 0 ? std::min(rows, n) - 1 : 0;
            else top = std::clamp(top + by * rows, 0, last);
        }
        void place(int to, int rows, int n) // at once
        {
            if (to < top || to >= top + rows) top = std::clamp(to, 0, std::max(n - rows, 0));
            row = to - top;
        }
    };

    void go(int state)
    {
        next_ = state;
        page_ = -1;
        closing_ = true;
        close(state);
    }
    void leave(int page)
    {
        next_ = -1;
        page_ = page;
        closing_ = true;
        close(-1);
    }
    bool steady() const { return !opening_ && !closing_ && !message_.busy() && !question_.busy(); }

    // A bar beside a list: how much of it shows, and where. (0x2217F0)
    void place_thumb(std::size_t s, i32 first, i32 second, i32 track, float top, int shown_rows, int n)
    {
        ScreenView& v = view(s);
        const float length = 32.0f * v.property(v.item_by_id(track), 13), begins = v.property(v.item_by_id(track), 3);
        const float part = n > shown_rows ? static_cast<float>(shown_rows) / static_cast<float>(n) : 1.0f;
        for (const i32 id : {first, second}) {
            const std::size_t t = v.item_by_id(id);
            v.set_property(t, 3, begins + length * top / static_cast<float>(std::max(n, 1)));
            v.set_property(t, 13, length * part / 16.0f);
        }
    }

    FrontEnd* fe_ = nullptr;
    SaveState* save_ = nullptr;
    Dialog message_, question_;
    int state_ = 0, answer_ = kYes;

private:
    struct Screen {
        ScreenView view;
        bool shown;
    };
    struct Moving {
        std::size_t screen, slot;
        bool out;
    };

    void advance()
    {
        for (Screen& s : screens_)
            for (std::size_t slot = kPulseSlot; slot <= kLastLoop; ++slot) s.view.advance(slot);
        move();
        std::erase_if(moving_, [&](const Moving& m) {
            if (view(m.screen).advance(m.slot)) return false;
            if (m.out) screens_[m.screen].shown = false;
            return true;
        });
        if (closing_) {
            const bool window = message_.shown() ? message_.close() : question_.shown() && question_.close();
            if (window || !moving_.empty()) return;
            closing_ = false;
            left(next_);
            if (next_ < 0) {
                left_ = true;
                fe_->request_page(page_, timed(page_));
                return;
            }
            opening_ = true;
            const int from = std::exchange(state_, next_);
            open(from);
        } else if (opening_) {
            opening_ = !moving_.empty();
        }
    }

    u32 background_;
    std::vector<u32> entries_;
    std::vector<Screen> screens_;
    std::vector<Moving> moving_;
    HudHeader hud_;
    MenuCodeReader reader_;
    int next_ = 0, page_ = -1;
    bool opening_ = false, closing_ = false, left_ = false;
};

} // namespace txrd2r
