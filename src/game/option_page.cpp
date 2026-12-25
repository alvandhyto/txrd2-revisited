// GAME OPTION, page 22 of the front end (docs/specs/frontend.md §6).
//
// The page's logic is OptionMenu (menu/option_menu.cpp); this file is the page object around it: its screens, the
// animations of each state's opening and closing, and what the original's draw method sets every frame (frames,
// option markers, texts, sliders, help-bar message).
// Written so far: the icon row, GAME CONFIG, SOUND CONFIG, VIEW CONFIG, ALL DEFAULT's windows and BUTTON CONFIG for
// the controller. PLACEHOLDERS, tracked in frontend.md §6.9: the Driving Force wheels (states 5, 7 and the Pro's
// buttons), pad 2's column of the button assignment (shown, not driven), LOAD / SAVE SYSTEM DATA (page 1).
#include "base/log.hpp"
#include "formats/text.hpp"
#include "game/front_end.hpp"
#include "game/system_config.hpp"
#include "input/menu_code.hpp"
#include "menu/dialog.hpp"
#include "menu/frame_cursor.hpp"
#include "menu/help_bar.hpp"
#include "menu/key_pictures.hpp"
#include "menu/option_menu.hpp"
#include "menu/screen_view.hpp"
#include "menu/text_draw.hpp"
#include "render/renderer2d.hpp"

#include <array>
#include <optional>
#include <string>

namespace txrd2r {

namespace {

// frontend.md §6.1: the page's own screens (screen numbers 385–395 and 401 after the 21 shared ones). Ours loads
// the ones the written states draw.
enum Screen : std::size_t {
    kBackground, kIcons, kTab, kGame, kSound, kView, kDefault, kDevice, kPad, kButtons,
    kDeviceExtra, kKeys, // KEYBOARD (ours): a fourth line for the device list, and the button page with keys in it
    kViewExtra, // UNITS (ours): a third line for VIEW CONFIG
    kViewLast, kGraphics, // GRAPHICS (ours): a fourth one, and GAME CONFIG's page with other rows
    kScreenCount
};
constexpr std::array<u32, kScreenCount> kScreenEntries{19509, 19510, 19512, 19513, 19514, 19515, 19519,
                                                       19511, 19516, 19518, 19511, 19518, 19515,
                                                       19515, 19513};

// Animation slots and numbers (frontend.md §6.7).
constexpr std::size_t kSlotIn = 1, kSlotOut = 2, kSlotLoop = 3, kSlotIconsIn2 = 5;
constexpr u32 kBackgroundIn = 471, kBackgroundLoop = 472;
constexpr u32 kIconsIn = 473, kIconsIn2 = 474, kIconsOut = 475;
constexpr u32 kGameIn = 476, kGameOut = 477;
constexpr u32 kSoundIn = 478, kSoundOut = 479, kSliderAnim = 480;
constexpr u32 kViewIn = 481, kViewOut = 482;
constexpr u32 kDeviceIn = 483, kDeviceOut = 484, kPadIn = 485, kPadOut = 486, kButtonsIn = 489, kButtonsOut = 490;
constexpr u32 kButtonsDefaultBlink = 434, kAltPulse = 585;
constexpr std::size_t kSlotDefault2 = 4, kSecondFrameSlot = 15;
constexpr u32 kDefaultLoop = 491; // R1 DEFAULT

// frontend.md §6.7: the frame widgets' groups.
constexpr i32 kIconFrames = 27, kGameFrames = 162, kSoundFrames = 86, kViewFrames = 48;
constexpr i32 kDeviceFrames = 28, kPadFrames = 39, kButtonFrames = 215; // 216 for pad 2

// Strings (text.md): captions, help messages, labels.
constexpr u32 kIconCaption = 2719, kIconHelp = 2726;
constexpr u32 kGameLabel = 2733, kGameHelp = 2748, kAt = 2743, kCaSignFirst = 2745;
constexpr u32 kOn = 798, kOff = 799;
constexpr u32 kViewLabel = 2759, kViewPointLabel = 2760, kViewHelp = 2762, kDriversView = 2765;
constexpr u32 kBgmLabel = 2767, kSfxLabel = 2768, kWindowLabel = 2769, kClose = 2770, kSoundHelp = 2772;
constexpr u32 kNumber = 806; // "{fffa}"
constexpr u32 kDefaultQuestion = 2789, kDefaultDone = 2790, kBlankHelp = 814;
constexpr u32 kDeviceName = 2776, kDeviceHelp = 2779, kPadLabel = 2782, kPadHelp = 2784;
constexpr u32 kFunctionName = 2791, kButtonsHelp = 2802, kButtonsRedundant = 2803;
constexpr u32 kHighlightPalette = 3;

// KEYBOARD's own words; the ten functions and everything around them use the game's.
constexpr const char* kKeyboardName = "KEYBOARD";
constexpr const char* kKeyboardHelp = "Assign keys to functions.";
constexpr const char* kKeysHelp = "Confirm, then press the new key. It works at once.";
constexpr const char* kKeysWaitHelp = "Press the new key, or the same one to remove it.";
constexpr const char* kOwnFunctionNames[] = {"PAUSE", "MENU OK", "MENU CANCEL", "UP", "DOWN", "LEFT", "RIGHT",
                                               "MENU L1", "MENU R1", "MENU L2", "MENU R2", "SHORT CUT MENU", "MENU START"};
// UNITS' own words, and how far under the screen's first line it is drawn: below the picture of the view point.
constexpr const char* kUnitsName = "UNITS";
constexpr const char* kUnitNames[] = {"MILES", "KM"};
constexpr const char* kUnitsHelp = "Select units for speeds and distances.";
constexpr float kUnitsLine = 208;
// GRAPHICS: the line under that; the page takes its other words from Graphics.
constexpr const char* kGraphicsName = "GRAPHICS";
constexpr const char* kGraphicsHelp = "Confirm to set how the game is drawn.";
constexpr float kGraphicsLine = kUnitsLine + 32;
constexpr float kDeviceLine = 32; // from one line of the device list to the next [C: 19,511]

constexpr i32 kPictureProperty = 0, kOpacityProperty = 15, kPaletteProperty = 23; // anim.md §3

// text.md §3 [I]: 0xFFFA inserts a number argument; ours writes it in decimal.
std::vector<u16> format_number(const std::vector<u16>& format, int value)
{
    std::vector<u16> out;
    for (const u16 g : format) {
        if (g == 0xFFFA) {
            const auto digits = ascii_to_glyphs(std::to_string(value));
            out.insert(out.end(), digits.begin(), digits.end());
        } else {
            out.push_back(g);
        }
    }
    return out;
}

class OptionPage final : public FrontEndPage {
public:
    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        fe_ = &fe;
        keys_ = ctx.keys;
        for (std::size_t i = 0; i < kScreenCount; ++i) {
            std::string error;
            auto view = ScreenView::load(ctx.vfs, kScreenEntries[i], &error);
            if (!view) {
                TXRD2R_LOG_ERROR("game option screen %u: %s", kScreenEntries[i], error.c_str());
                return;
            }
            screens_.push_back(std::move(*view));
        }
        yes_no_.load(ctx.vfs, Dialog::Kind::YesNo);
        message_.load(ctx.vfs, Dialog::Kind::Message);
        graphics_ = ctx.extras ? &ctx.extras->graphics : nullptr;
        bool* metric = ctx.extras ? &ctx.extras->metric : nullptr;
        const int most_samples = ctx.renderer.most_samples();
        // 0x296F10: back from page 1, the icon cursor and the "from" page come from page 1's stash.
        if (fe.previous_page == kSystemDataPage) {
            menu_.emplace(*fe.config, fe.option_from_stash, ctx.keys, metric, graphics_, most_samples);
            menu_->restore_icon(fe.option_icon_stash);
        } else {
            menu_.emplace(*fe.config, fe.previous_page, ctx.keys, metric, graphics_, most_samples);
        }
        open(OptionState::Icons, OptionState::Icons);
        opening_ = true;
        frame(); // the page draws in the frame it starts
    }

    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.size() != kScreenCount || !menu_) return;
        const KeyBindings before = ctx.keys ? *ctx.keys : KeyBindings{};
        const Extras extras = ctx.extras ? *ctx.extras : Extras{};
        tick_menu(ctx, fe);
        if (ctx.extras && !(*ctx.extras == extras) && !ctx.extras->save(ctx.extras_file))
            TXRD2R_LOG_ERROR("can't write %s", ctx.extras_file.c_str());
        if (ctx.keys && !(*ctx.keys == before) && !ctx.keys->save(ctx.keys_file))
            TXRD2R_LOG_ERROR("can't write %s", ctx.keys_file.c_str());
    }

    void tick_menu(GameContext& ctx, FrontEnd& fe)
    {
        // The page frame logic first (0x20C610, frontend.md §4.7): close, switch, open, opening; no input meanwhile.
        if (closing_ && !close_step()) {
            closing_ = false;
            const OptionState previous = menu_->state();
            menu_->complete_switch();
            open(menu_->state(), previous);
            opening_ = true;
        }
        if (opening_ && !opening_step()) opening_ = false;
        MenuCode code = reader_.next(ctx.pad);
        if (menu_->waiting_for_key()) {
            // Any key is the answer; a button of the pad ends the wait without one.
            if (ctx.pad.key_pressed || ctx.pad.pressed) {
                menu_->bind_key(ctx.pad.key_pressed);
                key_still_down_ = true;
            }
            code = MenuCode::None;
        } else if (key_still_down_) {
            // The key just chosen does nothing in the menu until it is let go.
            key_still_down_ = ctx.pad.held != 0;
            code = MenuCode::None;
        }
        // +0x1E8: the kind of this frame's handled move, 4 when there was none.
        last_kind_ = 4;
        // The shared windows set the front end's busy bit while they open or close: no input then (0x2126B0).
        if (idle() && !yes_no_.busy() && !message_.busy()) {
            menu_->input(code);
            last_kind_ = menu_->last_move_kind();
            if (menu_->requested_page() >= 0) {
                if (menu_->requested_page() == kSystemDataPage) {
                    fe.system_data_job = menu_->icon() == OptionMenu::kSave ? 2 : 1; // frontend.md §8
                    fe.option_icon_stash = menu_->icon();
                    fe.option_from_stash = menu_->from_page();
                }
                fe.request_page(menu_->requested_page(), menu_->requested_page_timer());
            }
            else if (menu_->switch_pending()) begin_close();
        }
        frame();
    }

    void draw(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.size() != kScreenCount || !menu_) return;
        Renderer2D& r = ctx.renderer;
        // The page's draw method (0x296780): background, the tab in states 1..8, then the state's own screens.
        screens_[kBackground].draw(r, fe.text);
        const int s = static_cast<int>(menu_->state());
        if ((s > 0 && s < 9) || menu_->state() == OptionState::Keyboard || menu_->state() == OptionState::Graphics) screens_[kTab].draw(r, fe.text);
        switch (menu_->state()) {
        case OptionState::Icons:
        case OptionState::DefaultAsk:
        case OptionState::DefaultDone:
            screens_[kIcons].draw(r, fe.text);
            yes_no_.draw(r, fe.text);
            message_.draw(r, fe.text);
            break;
        case OptionState::Game: draw_with_default(r, kGame); break;
        case OptionState::Sound: draw_with_default(r, kSound); break;
        case OptionState::View:
            draw_with_default(r, kView);
            if (menu_->view_rows() > OptionMenu::kUnitsRow) screens_[kViewExtra].draw(r, fe.text, 0, kUnitsLine);
            if (menu_->view_rows() > OptionMenu::kGraphicsRow) screens_[kViewLast].draw(r, fe.text, 0, kGraphicsLine);
            break;
        case OptionState::Device:
            screens_[kDevice].draw(r, fe.text);
            if (menu_->devices() > OptionMenu::kDevices) screens_[kDeviceExtra].draw(r, fe.text, 0, kDeviceLine);
            break;
        case OptionState::Keyboard: draw_keys(r); break;
        case OptionState::Graphics: draw_graphics(r); break;
        case OptionState::Pad: draw_with_default(r, kPad); break;
        case OptionState::Buttons: screens_[kButtons].draw(r, fe.text); break;
        default: break;
        }
        if (!fe.help_bar) return;
        if (own_help_) fe.help_bar->draw(r, fe.text, ascii_to_glyphs(own_help_), fe.help_hints);
        else fe.help_bar->draw(r, fe.text, help_message_, fe.help_hints);
    }

private:
    const Anim* anim(u32 n) const { return fe_ ? fe_->anim(n) : nullptr; }
    ScreenView& screen(Screen s) { return screens_[s]; }
    std::size_t item(Screen s, i32 id) const { return screens_[s].item_by_id(id); }
    const TextBank* bank() const { return fe_ && fe_->text ? fe_->text->bank() : nullptr; }
    std::vector<u16> str(u32 id) const
    {
        const TextBank* b = bank();
        return b ? b->string(id) : std::vector<u16>{};
    }

    // 0x20C4C0: nothing under way (no state switch, no page change).
    bool idle() const { return !closing_ && !opening_ && fe_ && fe_->requested_page < 0; }

    void draw_with_default(Renderer2D& r, Screen s)
    {
        // R1 DEFAULT (19,519) is drawn, and its loop advanced, only while the page is idle.
        if (default_visible_) screens_[kDefault].draw(r, fe_->text);
        screens_[s].draw(r, fe_->text);
    }

    FrameCursor* frame_of(OptionState s)
    {
        switch (s) {
        case OptionState::Icons: return &icon_frame_;
        case OptionState::Game: return &game_frame_;
        case OptionState::Sound: return &sound_frame_;
        case OptionState::View: return &view_frame_;
        case OptionState::Device: return &device_frame_;
        case OptionState::Pad: return &pad_frame_;
        case OptionState::Buttons: return &button_frames_[0];
        default: return nullptr;
        }
    }

    // ---- state switches (frontend.md §6.7) ----

    void begin_close()
    {
        // 0x295530: the frame widget of the state being left is switched off first.
        if (FrameCursor* f = frame_of(menu_->state())) f->deactivate();
        extra_device_frame_.deactivate();
        units_frame_.deactivate();
        if (menu_->state() == OptionState::Buttons) button_frames_[1].deactivate();
        closing_ = true;
        if (menu_->state() == OptionState::Sound) {
            screen(kSound).stop(kSlotLoop);
            slider(0, true, false);
            slider(0, false, false);
        }
    }

    // Returns whether the close is still running.
    bool close_step()
    {
        if (menu_->entering()) return false; // leaving the page: no exit animation
        switch (menu_->state()) {
        case OptionState::Icons:
            return static_cast<int>(menu_->requested_state()) < 9 && screen(kIcons).advance(kSlotOut);
        case OptionState::Game: return screen(kGame).advance(kSlotOut);
        case OptionState::Sound: return screen(kSound).advance(kSlotOut);
        case OptionState::View:
            screen(kViewExtra).advance(kSlotOut);
            screen(kViewLast).advance(kSlotOut);
            return screen(kView).advance(kSlotOut);
        case OptionState::Device: screen(kDeviceExtra).advance(kSlotOut); return screen(kDevice).advance(kSlotOut);
        case OptionState::Keyboard: return screen(kKeys).advance(kSlotOut);
        case OptionState::Graphics: return screen(kGraphics).advance(kSlotOut);
        case OptionState::Pad: return screen(kPad).advance(kSlotOut);
        case OptionState::Buttons: return screen(kButtons).advance(kSlotOut);
        case OptionState::DefaultAsk: return yes_no_.close();
        case OptionState::DefaultDone: return message_.close();
        default: return false;
        }
    }

    // 0x295E20; `previous` is the state just left.
    void open(OptionState s, OptionState previous)
    {
        const Anim* pulse = anim(FrameCursor::kPulseAnim);
        switch (s) {
        case OptionState::Icons:
            if (menu_->entering()) {
                screen(kBackground).play(kSlotIn, anim(kBackgroundIn), false);
                screen(kBackground).play(kSlotLoop, anim(kBackgroundLoop), true);
            }
            // Coming back from ALL DEFAULT's windows the icons stay as they are.
            if (static_cast<int>(previous) < 9) {
                screen(kIcons).play(kSlotIn, anim(kIconsIn), false);
                screen(kIcons).play(kSlotIconsIn2, anim(kIconsIn2), false);
                screen(kIcons).play(kSlotOut, anim(kIconsOut), false); // the exit, held at its first frame
            }
            icon_frame_.attach(&screen(kIcons), kIconFrames);
            icon_frame_.set(menu_->icon(), pulse);
            break;
        case OptionState::Game:
            screen(kGame).play(kSlotIn, anim(kGameIn), false);
            screen(kGame).play(kSlotOut, anim(kGameOut), false);
            set_tab(1);
            game_frame_.attach(&screen(kGame), kGameFrames);
            game_frame_.set(menu_->game_row(), pulse);
            screen(kDefault).play(kSlotLoop, anim(kDefaultLoop), true);
            break;
        case OptionState::Sound:
            screen(kSound).play(kSlotIn, anim(kSoundIn), false);
            screen(kSound).play(kSlotOut, anim(kSoundOut), false);
            set_tab(3);
            sound_frame_.attach(&screen(kSound), kSoundFrames);
            sound_frame_.set(menu_->sound_row(), pulse);
            slider(menu_->bgm(), true, false);
            slider(menu_->se(), false, false);
            screen(kDefault).play(kSlotLoop, anim(kDefaultLoop), true);
            break;
        case OptionState::View:
            screen(kView).play(kSlotIn, anim(kViewIn), false);
            screen(kView).play(kSlotOut, anim(kViewOut), false);
            view_frame_.attach(&screen(kView), kViewFrames);
            view_frame_.set(view_frame_row(), pulse);
            open_units();
            open_last_line();
            set_tab(4);
            screen(kDefault).play(kSlotLoop, anim(kDefaultLoop), true);
            break;
        case OptionState::Device:
            screen(kDevice).play(kSlotIn, anim(kDeviceIn), false);
            screen(kDevice).play(kSlotOut, anim(kDeviceOut), false);
            set_tab(2);
            device_frame_.attach(&screen(kDevice), kDeviceFrames);
            device_frame_.set(menu_->device(), pulse);
            open_extra_device();
            break;
        case OptionState::Keyboard: open_keys(); break;
        case OptionState::Graphics: open_graphics(); break;
        case OptionState::Pad:
            screen(kPad).play(kSlotIn, anim(kPadIn), false);
            screen(kPad).play(kSlotOut, anim(kPadOut), false);
            pad_frame_.attach(&screen(kPad), kPadFrames);
            pad_frame_.set(menu_->pad_row(), pulse);
            screen(kDefault).play(kSlotLoop, anim(kDefaultLoop), true);
            break;
        case OptionState::Buttons: {
            ScreenView& b = screen(kButtons);
            b.play(kSlotIn, anim(kButtonsIn), false);
            b.play(kSlotOut, anim(kButtonsOut), false);
            button_frames_[0].attach(&b, kButtonFrames);
            button_frames_[0].set(menu_->button_row(0), pulse);
            button_frames_[1].attach(&b, kButtonFrames + 1, kSecondFrameSlot);
            button_frames_[1].set(menu_->button_row(1), anim(kAltPulse));
            refresh_buttons();
            b.set_property(item(kButtons, 223), kPictureProperty, static_cast<float>(15 + menu_->device()));
            // The two "R1 DEFAULT" labels inside 19,518 blink with their own animations.
            b.play(kSlotLoop, anim(kDefaultLoop), true, item(kButtons, 0));
            b.play(kSlotDefault2, anim(kButtonsDefaultBlink), true, item(kButtons, 1));
            break;
        }
        case OptionState::DefaultAsk: yes_no_.open(fe_->anims, Dialog::kYes, Dialog::kNo, false); break;
        case OptionState::DefaultDone: message_.open(fe_->anims); break;
        default: break;
        }
    }

    // 0x2959E0: returns whether the opening is still running.
    bool opening_step()
    {
        switch (menu_->state()) {
        case OptionState::Icons: {
            bool busy = screen(kBackground).advance(kSlotIn);
            busy |= screen(kIcons).advance(kSlotIn);
            busy |= screen(kIcons).advance(kSlotIconsIn2);
            return busy;
        }
        case OptionState::Game: return screen(kGame).advance(kSlotIn);
        case OptionState::Sound:
            if (screen(kSound).advance(kSlotIn)) return true;
            // Then both sliders show their values, the selected row's last (it owns the shared blink slot).
            if (menu_->sound_row() == 0) {
                slider(menu_->se(), false, true);
                slider(menu_->bgm(), true, true);
            } else {
                slider(menu_->bgm(), true, true);
                slider(menu_->se(), false, true);
            }
            return false;
        case OptionState::View:
            screen(kViewExtra).advance(kSlotIn);
            screen(kViewLast).advance(kSlotIn);
            return screen(kView).advance(kSlotIn);
        case OptionState::Device: screen(kDeviceExtra).advance(kSlotIn); return screen(kDevice).advance(kSlotIn);
        case OptionState::Keyboard: return screen(kKeys).advance(kSlotIn);
        case OptionState::Graphics: return screen(kGraphics).advance(kSlotIn);
        case OptionState::Pad: return screen(kPad).advance(kSlotIn);
        case OptionState::Buttons: return screen(kButtons).advance(kSlotIn);
        default: return false;
        }
    }

    // The tab's label (19,512 item 1, picture n): 1 GAME CONFIG, 2 BUTTON CONFIG, 3 SOUND CONFIG, 4 VIEW CONFIG.
    void set_tab(int picture)
    {
        screen(kTab).set_property(item(kTab, 1), kPictureProperty, static_cast<float>(picture));
    }

    // ---- what the draw method sets each frame (0x296780 and the state draws) ----

    void frame()
    {
        screen(kBackground).advance(kSlotLoop);
        default_visible_ = false;
        own_help_ = nullptr;
        switch (menu_->state()) {
        case OptionState::Icons: frame_icons(); break;
        case OptionState::Game: frame_game(); break;
        case OptionState::Sound: frame_sound(); break;
        case OptionState::View: frame_view(); break;
        case OptionState::Device: frame_device(); break;
        case OptionState::Keyboard: frame_keys(); break;
        case OptionState::Graphics: frame_graphics(); break;
        case OptionState::Pad: frame_pad(); break;
        case OptionState::Buttons: frame_buttons(); break;
        case OptionState::DefaultAsk:
            frame_icons();
            yes_no_.frame(fe_->text, menu_->dialog_cursor(), static_cast<int>(kDefaultQuestion));
            help_message_ = static_cast<int>(kBlankHelp);
            break;
        case OptionState::DefaultDone:
            frame_icons();
            message_.frame(fe_->text, -1, static_cast<int>(kDefaultDone));
            help_message_ = static_cast<int>(kBlankHelp);
            break;
        default: break;
        }
        if (FrameCursor* f = frame_of(menu_->state())) f->advance();
        if (menu_->state() == OptionState::Buttons) button_frames_[1].advance();
    }

    void advance_default()
    {
        if (!idle()) return;
        default_visible_ = true;
        screen(kDefault).advance(kSlotLoop);
    }

    // 0x295300.
    void frame_icons()
    {
        ScreenView& s = screen(kIcons);
        if (idle() && menu_->state() == OptionState::Icons)
            icon_frame_.set(menu_->icon(), anim(FrameCursor::kPulseAnim));
        s.set_text(item(kIcons, 24), str(kIconCaption + static_cast<u32>(menu_->icon())));
        help_message_ = static_cast<int>(kIconHelp) + menu_->icon();
    }

    // 0x294F30.
    void frame_game()
    {
        ScreenView& s = screen(kGame);
        const int row = menu_->game_row();
        help_message_ = static_cast<int>(kGameHelp) + row;
        advance_default();
        if (idle()) game_frame_.set(row, anim(FrameCursor::kPulseAnim));
        for (int r = 0; r < OptionMenu::kGameRows; ++r) {
            const int v = menu_->game_value(r);
            // The marker of the row's value: group 62 + r holds one dot per value (items 41 + 2r + k).
            const i32 first_dot = 41 + 2 * r;
            for (int k = 0; k < OptionMenu::game_value_count(r); ++k) s.set_visible(item(kGame, first_dot + k), k == v);
            if (r < 9) {
                const u32 a = r == 8 ? kAt : kOn;
                const u32 b = r == 8 ? kAt + 1 : kOff;
                set_text(s, 3 * r, idle() ? str(a) : std::vector<u16>{}, v == 0);
                set_text(s, 3 * r + 1, idle() ? str(b) : std::vector<u16>{}, v == 1);
                set_text(s, 3 * r + 2, idle() ? str(kGameLabel + static_cast<u32>(r)) : std::vector<u16>{}, false);
            } else {
                for (int k = 0; k < 3; ++k)
                    set_text(s, 27 + k, idle() ? str(kCaSignFirst + static_cast<u32>(k)) : std::vector<u16>{}, v == k);
                set_text(s, 30, idle() ? str(kGameLabel + 9) : std::vector<u16>{}, false);
            }
        }
        // The arrows of the selected row (groups 111 + r), only while idle.
        for (int r = 0; r < OptionMenu::kGameRows; ++r) s.set_visible(item(kGame, 111 + r), idle() && r == row);
    }

    // 0x294C10.
    void frame_sound()
    {
        ScreenView& s = screen(kSound);
        const int row = menu_->sound_row();
        help_message_ = static_cast<int>(kSoundHelp) + row;
        const bool active = idle();
        if (active) {
            advance_default();
            if (last_kind_ != 4) {
                // A handled move: the frames start again and the moved value is shown.
                sound_frame_.restart(row, anim(FrameCursor::kPulseAnim));
                s.stop(kSlotLoop);
                if (row == 2) {
                    s.set_visible(item(kSound, 16), menu_->window() == 0);
                    s.set_visible(item(kSound, 17), menu_->window() != 0);
                } else {
                    slider(row == 0 ? menu_->bgm() : menu_->se(), row == 0, true);
                }
            }
            sound_frame_.set(row, anim(FrameCursor::kPulseAnim));
            if ((row == 0 && menu_->bgm() > 0) || (row == 1 && menu_->se() > 0)) s.advance(kSlotLoop);
        }
        set_text(s, 1, active ? str(kBgmLabel) : std::vector<u16>{}, false);
        set_text(s, 3, active ? str(kSfxLabel) : std::vector<u16>{}, false);
        set_text(s, 6, active ? str(kWindowLabel) : std::vector<u16>{}, false);
        set_text(s, 0, active ? format_number(str(kNumber), menu_->bgm()) : std::vector<u16>{}, false);
        set_text(s, 2, active ? format_number(str(kNumber), menu_->se()) : std::vector<u16>{}, false);
        set_text(s, 4, active ? str(kClose) : std::vector<u16>{}, menu_->window() == 0);
        set_text(s, 5, active ? str(kClose + 1) : std::vector<u16>{}, menu_->window() != 0);
        for (int r = 0; r < OptionMenu::kSoundRows; ++r) s.set_visible(item(kSound, 70 + r), active && r == row);
    }

    // 0x293D90.
    void frame_view()
    {
        ScreenView& s = screen(kView);
        const int row = menu_->view_row();
        help_message_ = static_cast<int>(kViewHelp) + row;
        const bool active = idle();
        if (active) {
            advance_default();
            view_frame_.set(view_frame_row(), anim(FrameCursor::kPulseAnim));
            s.set_visible(item(kView, 11), menu_->view() == 0);
            s.set_visible(item(kView, 12), menu_->view() != 0);
            for (int k = 0; k < OptionMenu::kViewPoints; ++k)
                s.set_visible(item(kView, 13 + k), menu_->view_point() == k);
        }
        set_text(s, 0, active ? str(kViewLabel) : std::vector<u16>{}, false);
        set_text(s, 3, active ? str(kViewPointLabel) : std::vector<u16>{}, false);
        set_text(s, 1, active ? str(kDriversView) : std::vector<u16>{}, menu_->view() == 0);
        set_text(s, 2, active ? str(kDriversView + 1) : std::vector<u16>{}, menu_->view() != 0);
        for (int k = 0; k < OptionMenu::kViewPoints; ++k)
            set_text(s, 4 + k, active ? format_number(str(kNumber), k + 1) : std::vector<u16>{},
                     menu_->view_point() == k);
        // The picture of the view point (item 30, pictures 8–12), and the selected row's arrows.
        s.set_property(item(kView, 30), kPictureProperty, static_cast<float>(8 + menu_->view_point()));
        for (int r = 0; r < OptionMenu::kViewRows; ++r) s.set_visible(item(kView, 37 + r), active && r == row);
        if (menu_->view_rows() > OptionMenu::kUnitsRow) frame_units(active, row == OptionMenu::kUnitsRow);
        if (menu_->view_rows() > OptionMenu::kGraphicsRow) frame_last_line(active, row == OptionMenu::kGraphicsRow);
    }

    // ---- UNITS (docs/dev/APP.md "Metric units"): ours, VIEW's line once more under the picture ----

    int view_frame_row() const { return menu_->view_row() < OptionMenu::kViewRows ? menu_->view_row() : -1; }

    void open_units()
    {
        ScreenView& s = screen(kViewExtra);
        s.play(kSlotIn, anim(kViewIn), false);
        s.play(kSlotOut, anim(kViewOut), false);
        for (const i32 id : {10, 19, 28, 38, 46, 50}) s.set_visible(item(kViewExtra, id), false);
        units_frame_.attach(&s, kViewFrames);
        units_frame_.restart(-1, anim(FrameCursor::kPulseAnim));
    }

    void frame_units(bool active, bool here)
    {
        ScreenView& s = screen(kViewExtra);
        if (active) {
            units_frame_.set(here ? 0 : -1, anim(FrameCursor::kPulseAnim));
            s.set_visible(item(kViewExtra, 11), menu_->units() == 0);
            s.set_visible(item(kViewExtra, 12), menu_->units() != 0);
        }
        units_frame_.advance();
        set_text(s, 0, active ? ascii_to_glyphs(kUnitsName) : std::vector<u16>{}, false);
        for (int k = 0; k < 2; ++k)
            set_text(s, 1 + k, active ? ascii_to_glyphs(kUnitNames[k]) : std::vector<u16>{}, menu_->units() == k);
        s.set_visible(item(kViewExtra, 37), active && here);
        if (here) own_help_ = kUnitsHelp;
    }

    // ---- GRAPHICS (docs/dev/APP.md "Graphics settings"): ours, the line that opens it and the page ----

    void open_last_line()
    {
        ScreenView& s = screen(kViewLast);
        s.play(kSlotIn, anim(kViewIn), false);
        s.play(kSlotOut, anim(kViewOut), false);
        for (const i32 id : {10, 38, 46, 48, 49, 50}) s.set_visible(item(kViewLast, id), false);
    }

    void frame_last_line(bool active, bool here)
    {
        ScreenView& s = screen(kViewLast);
        set_text(s, 0, active ? ascii_to_glyphs(kGraphicsName) : std::vector<u16>{}, false);
        set_text(s, 1, {}, false);
        set_text(s, 2, active && here ? ascii_to_glyphs("OPEN") : std::vector<u16>{}, true);
        s.set_visible(item(kViewLast, 37), active && here);
        if (here) own_help_ = kGraphicsHelp;
    }

    // GAME CONFIG's lines without their ON and OFF, and without those that are left over.
    void open_graphics()
    {
        ScreenView& s = screen(kGraphics);
        s.play(kSlotIn, anim(kGameIn), false);
        s.play(kSlotOut, anim(kGameOut), false);
        for (const i32 id : {162, 163}) s.set_visible(item(kGraphics, id), false);
        for (int r = Graphics::kRows; r < OptionMenu::kGameRows; ++r) s.set_visible(item(kGraphics, 151 + r), false);
        screen(kDefault).play(kSlotLoop, anim(kDefaultLoop), true);
    }

    void frame_graphics()
    {
        ScreenView& s = screen(kGraphics);
        const bool active = idle();
        advance_default();
        for (int r = 0; r < OptionMenu::kGameRows; ++r) {
            s.set_visible(item(kGraphics, 111 + r), active && r == menu_->graphics_row());
            if (r < Graphics::kRows)
                set_text(s, 3 * r + 2, active ? ascii_to_glyphs(Graphics::name(static_cast<Graphics::Row>(r))) : std::vector<u16>{}, false);
        }
        own_help_ = Graphics::help(static_cast<Graphics::Row>(menu_->graphics_row()));
    }

    // Each row's setting, and beside the chosen row's that there are others.
    void draw_graphics(Renderer2D& r)
    {
        draw_with_default(r, kGraphics);
        if (!idle() || !fe_->text || !graphics_) return;
        constexpr int kLeft = 336, kRight = 560, kFirst = 73, kLine = 32, kArrow = 16; // px, of GAME CONFIG's page
        constexpr u32 kCentred = 0x12, kAtLeft = 0x11, kAtRight = 0x14;
        for (int n = 0; n < Graphics::kRows; ++n) {
            const auto row = static_cast<Graphics::Row>(n);
            const int y = kFirst + kLine * n;
            fe_->text->draw({kLeft, y, kRight, y + 16, 0, kCentred, 1, kHighlightPalette},
                            ascii_to_glyphs(Graphics::text(row, graphics_->value(row))));
            if (n != menu_->graphics_row()) continue;
            fe_->text->draw({kLeft, y, kLeft + kArrow, y + 16, 0, kAtLeft, 1, 0}, ascii_to_glyphs("<"));
            fe_->text->draw({kRight - kArrow, y, kRight, y + 16, 0, kAtRight, 1, 0}, ascii_to_glyphs(">"));
        }
    }

    // The device list (0x296780's case 3).
    void frame_device()
    {
        ScreenView& s = screen(kDevice);
        help_message_ = static_cast<int>(kDeviceHelp) + menu_->device();
        const bool active = idle();
        if (active) device_frame_.set(menu_->device(), anim(FrameCursor::kPulseAnim));
        for (int i = 0; i < OptionMenu::kDevices; ++i)
            set_text(s, i, active ? str(kDeviceName + static_cast<u32>(i)) : std::vector<u16>{}, false);
        // The drawing on the right: picture 6 + device. KEYBOARD has none.
        const bool keyboard = menu_->device() == OptionMenu::kKeyboardDevice;
        s.set_visible(item(kDevice, 30), !keyboard);
        if (!keyboard) s.set_property(item(kDevice, 30), kPictureProperty, static_cast<float>(6 + menu_->device()));
        ScreenView& extra = screen(kDeviceExtra);
        if (active) extra_device_frame_.set(keyboard ? 2 : -1, anim(FrameCursor::kPulseAnim));
        extra_device_frame_.advance();
        set_text(extra, 2, active ? ascii_to_glyphs(kKeyboardName) : std::vector<u16>{}, false);
        if (keyboard) own_help_ = kKeyboardHelp;
    }

    // ---- KEYBOARD (docs/dev/APP.md "Keyboard"): ours, made of the game's own pictures ----

    // The device list's third line once more, drawn one line lower.
    void open_extra_device()
    {
        ScreenView& s = screen(kDeviceExtra);
        s.play(kSlotIn, anim(kDeviceIn), false);
        s.play(kSlotOut, anim(kDeviceOut), false);
        for (const i32 id : {24, 25, 30}) s.set_visible(item(kDeviceExtra, id), false);
        extra_device_frame_.attach(&s, kDeviceFrames);
        // restart: with no line to mark, the frames still have to be hidden
        extra_device_frame_.restart(menu_->device() == OptionMenu::kKeyboardDevice ? 2 : -1, anim(FrameCursor::kPulseAnim));
    }

    // The button page without what belongs to two controllers: the button pictures with their arrows, 1P and 2P, the
    // CONTROLLER title and the second R1 DEFAULT.
    void open_keys()
    {
        ScreenView& s = screen(kKeys);
        s.play(kSlotIn, anim(kButtonsIn), false);
        s.play(kSlotOut, anim(kButtonsOut), false);
        for (const i32 id : {213, 214, 215, 216, 223, 224, 225, 1}) s.set_visible(item(kKeys, id), false);
        s.play(kSlotLoop, anim(kDefaultLoop), true, item(kKeys, 0));
    }

    void frame_keys()
    {
        ScreenView& s = screen(kKeys);
        const bool active = idle();
        for (int n = 0; n < OptionMenu::kKeyRowsShown; ++n) {
            const int row = menu_->key_first_row() + n;
            const bool here = row == menu_->key_row();
            for (const i32 first : {132, 162}) s.set_visible(item(kKeys, first + n), active && here);
            for (const i32 first : {72, 102}) s.set_visible(item(kKeys, first + n), false);
            std::vector<u16> name;
            if (row < kButtonConfigFunctions) name = str(kFunctionName + static_cast<u32>(row));
            else name = ascii_to_glyphs(kOwnFunctionNames[row - kButtonConfigFunctions]);
            set_text(s, 42 + n, active ? std::move(name) : std::vector<u16>{}, false);
        }
        for (const i32 id : {218, 219, 212}) s.set_visible(item(kKeys, id), active);
        if (active) s.advance(kSlotLoop);
        own_help_ = menu_->waiting_for_key() ? kKeysWaitHelp : kKeysHelp;
    }

    void draw_keys(Renderer2D& r)
    {
        screens_[kKeys].draw(r, fe_->text);
        if (!idle() || !fe_->text || !keys_) return;
        for (int n = 0; n < OptionMenu::kKeyRowsShown; ++n) {
            const int row = menu_->key_first_row() + n;
            for (int slot = 0; slot < kKeysEach; ++slot) {
                const bool here = row == menu_->key_row() && slot == menu_->key_slot();
                TextBox box = key_box(n, slot);
                box.palette = here ? kHighlightPalette : 0;
                const u32 key = keys_->keys[static_cast<std::size_t>(row)][static_cast<std::size_t>(slot)];
                if (here && menu_->waiting_for_key()) {
                    fe_->text->draw(box, ascii_to_glyphs("KEY?"));
                    continue;
                }
                if (!key) {
                    fe_->text->draw(box, ascii_to_glyphs("-"));
                    continue;
                }
                const int high = 19, wide = std::min(key_width(key, high), static_cast<int>(box.x1 - box.x0));
                const float x = static_cast<float>(box.x0), y = static_cast<float>(box.y0 - 2);
                if (const Texture* t = r.key_picture(key, wide, high)) r.draw_scaled(*t, x, y, static_cast<float>(wide), static_cast<float>(high));
                if (here) { // the chosen one of the two
                    TextBox line = box;
                    line.x0 = box.x0 - 14;
                    fe_->text->draw(line, ascii_to_glyphs(">"));
                }
            }
        }
    }

    // Where a row's keys are drawn: its left part, in the style of the function names.
    static TextBox key_box(int n, int slot)
    {
        const int x = 64 + 82 * slot, y = 69 + 28 * n;
        return {x, y, x + 66, y + 20, 0, 0x11, 1, 0};
    }

    // 0x294710: the controller's two switches.
    void frame_pad()
    {
        ScreenView& s = screen(kPad);
        const int row = menu_->pad_row();
        help_message_ = static_cast<int>(kPadHelp) + row;
        const bool active = idle();
        if (active) {
            advance_default();
            pad_frame_.set(row, anim(FrameCursor::kPulseAnim));
        }
        for (int r = 0; r < OptionMenu::kPadRows; ++r) {
            const int v = menu_->pad_value(r);
            if (active) {
                s.set_visible(item(kPad, 8 + 2 * r), v == 0);
                s.set_visible(item(kPad, 9 + 2 * r), v != 0);
            }
            set_text(s, 3 * r, active ? str(kOn) : std::vector<u16>{}, v == 0);
            set_text(s, 3 * r + 1, active ? str(kOff) : std::vector<u16>{}, v != 0);
            set_text(s, 3 * r + 2, active ? str(kPadLabel + static_cast<u32>(r)) : std::vector<u16>{}, false);
            s.set_visible(item(kPad, 28 + r), active && r == row);
        }
    }

    // 0x294280: the button assignment, pad 1 on the left, pad 2 on the right.
    void frame_buttons()
    {
        ScreenView& s = screen(kButtons);
        const bool active = idle();
        for (int p = 0; p < 2; ++p) {
            for (int r = 0; r < OptionMenu::kButtonRows; ++r)
                s.set_visible(item(kButtons, (p ? 162 : 132) + r), active && r == menu_->button_row(p));
            if (active) {
                s.set_visible(item(kButtons, kButtonFrames + p), true);
                button_frames_[static_cast<std::size_t>(p)].set(menu_->button_row(p),
                                                               anim(p ? kAltPulse : FrameCursor::kPulseAnim));
            }
        }
        if (active && last_kind_ != 4) refresh_buttons();
        for (int r = 0; r < OptionMenu::kButtonRows; ++r)
            set_text(s, 42 + r, active && menu_->button_row_enabled(r) ? str(kFunctionName + static_cast<u32>(r))
                                                                        : std::vector<u16>{}, false);
        for (const i32 id : {218, 219, 212}) s.set_visible(item(kButtons, id), active);
        if (active) {
            s.advance(kSlotLoop);
            s.advance(kSlotDefault2);
        }
        help_message_ = static_cast<int>(menu_->buttons_redundant() ? kButtonsRedundant : kButtonsHelp);
    }

    // 0x294060: each row shows its button (picture 18 + value); a button named twice marks both rows.
    void refresh_buttons()
    {
        ScreenView& s = screen(kButtons);
        for (int r = 0; r < OptionMenu::kButtonRows; ++r)
            for (int p = 0; p < 2; ++p) {
                const std::size_t marker = item(kButtons, (p ? 102 : 72) + r);
                const std::size_t glyph = item(kButtons, (p ? 12 : 2) + r);
                s.set_visible(marker, false);
                if (!menu_->button_row_enabled(r)) {
                    s.set_visible(glyph, false);
                    continue;
                }
                const int v = menu_->button_value(p, r);
                s.set_visible(glyph, true);
                s.set_property(glyph, kPictureProperty, static_cast<float>(18 + v));
                for (int k = 0; k < OptionMenu::kButtonRows; ++k)
                    if (v != OptionMenu::kButtonNone && k != r && menu_->button_value(p, k) == v)
                        s.set_visible(marker, true);
            }
    }

    void set_text(ScreenView& s, i32 box, std::vector<u16> glyphs, bool highlighted)
    {
        s.set_text(s.item_by_id(box), std::move(glyphs), highlighted ? kHighlightPalette : 0);
    }

    // 0x294990: a volume slider on 19,514. `bgm`: the BGM row (bar 51, squares 21–35) or the SFX row (bar 53, squares
    // 36–50). The bar's palette follows the value; every square is shown, and with `animate` the squares before the
    // last filled one are hidden and that one blinks (animation 480 in slot 3). [I] for the meaning of the pictures.
    void slider(int value, bool bgm, bool animate)
    {
        ScreenView& s = screen(kSound);
        s.set_property(item(kSound, bgm ? 51 : 53), kPaletteProperty, static_cast<float>(value));
        const std::size_t group = item(kSound, bgm ? 55 : 56);
        s.set_property(group, kOpacityProperty, 1.0f);
        const i32 base = bgm ? 21 : 36;
        const std::size_t count = s.children(group).size();
        for (std::size_t k = 0; k < count; ++k) {
            const std::size_t sq = item(kSound, base + static_cast<i32>(k));
            s.set_property(sq, kOpacityProperty, 1.0f);
            s.set_visible(sq, true);
        }
        const int last = value > 0 ? value - 1 : 0;
        if (!animate) return;
        for (int k = 0; k < last; ++k) s.set_visible(item(kSound, base + k), false);
        s.play(kSlotLoop, anim(kSliderAnim), true, item(kSound, base + last));
    }

    FrontEnd* fe_ = nullptr;
    std::vector<ScreenView> screens_;
    std::optional<OptionMenu> menu_;
    Dialog yes_no_, message_; // shared screens 7 and 6
    MenuCodeReader reader_;
    const char* own_help_ = nullptr; // a help line of ours instead of help_message_
    bool key_still_down_ = false;
    const KeyBindings* keys_ = nullptr; // the ones in use; null without KEYBOARD
    Graphics* graphics_ = nullptr; // the settings in use; null without GRAPHICS
    FrameCursor extra_device_frame_, units_frame_;
    FrameCursor icon_frame_, game_frame_, sound_frame_, view_frame_, device_frame_, pad_frame_;
    std::array<FrameCursor, 2> button_frames_;
    bool closing_ = false, opening_ = false;
    bool default_visible_ = false;
    int last_kind_ = 4;
    int help_message_ = -1;
};

} // namespace

std::unique_ptr<FrontEndPage> make_option_page() { return std::make_unique<OptionPage>(); }

} // namespace txrd2r
