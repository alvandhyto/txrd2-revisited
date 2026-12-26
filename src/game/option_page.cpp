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
#include "formats/tim2.hpp"
#include "game/front_end.hpp"
#include "game/hud_sample.hpp"
#include "game/system_config.hpp"
#include "input/menu_code.hpp"
#include "menu/dialog.hpp"
#include "menu/frame_cursor.hpp"
#include "menu/help_bar.hpp"
#include "menu/key_pictures.hpp"
#include "menu/keyboard_picture.hpp"
#include "menu/option_menu.hpp"
#include "menu/option_pictures.hpp"
#include "menu/screen_view.hpp"
#include "menu/text_draw.hpp"
#include "render/renderer2d.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>

namespace txrd2r {

namespace {

// frontend.md §6.1: the page's own screens (screen numbers 385–395 and 401 after the 21 shared ones). Ours loads
// the ones the written states draw.
enum Screen : std::size_t {
    kBackground, kIcons, kTab, kGame, kSound, kView, kDefault, kDevice, kPad, kButtons,
    kDeviceExtra, kDeviceTouch, kKeys, // KEYBOARD (ours): a fourth line for the device list, and the button page with keys in it
    kGameExtra, // UNITS (ours): an eleventh line for GAME CONFIG
    kViewExtra, // FPS COUNTER (ours): a third line for VIEW CONFIG
    kIconsExtra, kGraphics, kGraphicsExtra, // GRAPHICS (ours): an eighth icon, GAME CONFIG's page with other rows, and an eleventh for it
    kScreenCount
};
constexpr std::array<u32, kScreenCount> kScreenEntries{19509, 19510, 19512, 19513, 19514, 19515, 19519,
                                                       19511, 19516, 19518, 19511, 19511, 19518, 19513,
                                                       19515, 19510, 19513, 19513};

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
constexpr i32 kGameTexts = 161, kGameCircles = 163, kGameHere = 164, kGameLines = 165; // GAME CONFIG's groups [C: 19,513]
constexpr i32 kTallCircles = 72, kCaSignCircles = 78;                                 // in its circles
constexpr std::array<i32, 4> kLineGroups{31, 62, 111, 151};                           // a line's words, marks, light and back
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
constexpr const char* kTouchName = "TOUCH SCREEN"; // as KEYBOARD, a line lower
constexpr const char* kTouchHelp = "Change the steering and the buttons on the screen.";
constexpr const char* kLayoutHelp = "Drag to move, pinch to resize.";
constexpr int kLayoutHelpLeft = 48, kLayoutHelpTop = 256; // under the editor's own buttons
constexpr const char* kKeysHelp = "Confirm, then press the new key. It works at once.";
constexpr const char* kKeysWaitHelp = "Press the new key, or the same one to remove it.";
constexpr const char* kOwnFunctionNames[] = {"PAUSE", "HAZARD LIGHTS", "MENU OK", "MENU CANCEL", "UP", "DOWN", "LEFT", "RIGHT",
                                               "MENU L1", "MENU R1", "MENU L2", "MENU R2", "SHORT CUT MENU", "MENU START"};
// UNITS' own words, and how far apart GAME CONFIG's lines are with it: eleven in the room of ten.
constexpr const char* kUnitsName = "UNITS";
constexpr const char* kUnitNames[] = {"MILES", "KM"};
constexpr const char* kUnitsHelp = "Select units for speeds and distances.";
constexpr float kCloseLines = 29;
// FPS COUNTER's, and how far under VIEW's line it is.
constexpr const char* kFpsName = "FPS COUNTER";
constexpr const char* kFpsHelp = "Show how many pictures a second are drawn.";
constexpr float kFpsLine = 208;
// GRAPHICS: its icon's words, the page takes its others from Graphics; and its place, that of the fifth icon, whose followers move on.
constexpr const char* kGraphicsName = "GRAPHICS";
constexpr const char* kGraphicsHelp = "Change how the game is drawn.";
constexpr int kGraphicsPlace = 4;
constexpr Rgba kSliderColour{232, 176, 32, 255}; // of the page's highlighted words
constexpr float kIconStep = 72, kIconSize = 64, kIconsLeft = 32, kIconsTop = 184; // [C: 19,510]
constexpr int kIconPixels = 64; // as the icons beside it: a finer one stands out
constexpr float kTabLeft = 56, kTabTop = 24; // of the section's name [C: 19,512]
constexpr i32 kTabName = 1, kViewTab = 4;    // the item, and VIEW CONFIG's picture
constexpr float kDeviceLine = 32; // from one line of the device list to the next [C: 19,511]

constexpr i32 kPictureProperty = 0, kXProperty = 2, kYProperty = 3, kOpacityProperty = 15, kPaletteProperty = 23; // anim.md §3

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
        bool* fps = ctx.extras ? &ctx.extras->fps : nullptr;
        const int most_samples = ctx.renderer.most_samples();
        touch_ = ctx.extras && tap_targets() ? &ctx.extras->touch : nullptr;
        // 0x296F10: back from page 1, the icon cursor and the "from" page come from page 1's stash.
        if (fe.previous_page == kSystemDataPage) {
            menu_.emplace(*fe.config, fe.option_from_stash, ctx.keys, metric, graphics_, most_samples, touch_, fps);
            menu_->restore_icon(fe.option_icon_stash);
        } else {
            menu_.emplace(*fe.config, fe.previous_page, ctx.keys, metric, graphics_, most_samples, touch_, fps);
        }
        if (graphics_) make_graphics_pictures(ctx);
        for (const auto& [ours, cursors] : {std::pair{menu_->with_graphics(), std::array{&icon_frame_, &graphics_frame_}},
                                            {menu_->game_rows() > OptionMenu::kUnitsRow, {&game_frame_, &units_frame_}},
                                            {menu_->view_rows() > OptionMenu::kFpsRow, {&view_frame_, &fps_frame_}},
                                            {menu_->devices() > OptionMenu::kDevices, {&device_frame_, &extra_device_frame_}},
                                            {with_touch(), {&device_frame_, &touch_device_frame_}}})
            if (ours)
                for (FrameCursor* c : cursors) c->set_taps(FrameCursor::Taps::None);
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
        const bool graphics = menu_->state() == OptionState::Graphics;
        if (graphics && tab_) r.draw(*tab_, kTabLeft, kTabTop); // under OPTION
        if ((s > 0 && s < 9) || menu_->state() == OptionState::Keyboard || menu_->state() == OptionState::Touch || graphics) screens_[kTab].draw(r, fe.text);
        switch (menu_->state()) {
        case OptionState::Icons:
        case OptionState::DefaultAsk:
        case OptionState::DefaultDone:
            draw_icons(r);
            yes_no_.draw(r, fe.text);
            message_.draw(r, fe.text);
            break;
        case OptionState::Game: draw_game(r); break;
        case OptionState::Sound: draw_with_default(r, kSound); break;
        case OptionState::View:
            draw_with_default(r, kView);
            if (menu_->view_rows() > OptionMenu::kFpsRow) screens_[kViewExtra].draw(r, fe.text, 0, kFpsLine);
            break;
        case OptionState::Device:
            screens_[kDevice].draw(r, fe.text);
            if (menu_->devices() > OptionMenu::kDevices) screens_[kDeviceExtra].draw(r, fe.text, 0, kDeviceLine);
            if (with_touch()) screens_[kDeviceTouch].draw(r, fe.text, 0, 2 * kDeviceLine);
            if (menu_->device() == OptionMenu::kKeyboardDevice) draw_device(r, "keyboard picture", draw_keyboard_picture);
            if (menu_->device() == OptionMenu::kTouchDevice) draw_device(r, "phone picture", draw_phone_picture);
            break;
        case OptionState::Keyboard: draw_keys(r); break;
        case OptionState::Graphics:
        case OptionState::Touch: draw_rows(r); break;
        case OptionState::Pad: draw_with_default(r, kPad); break;
        case OptionState::Buttons: screens_[kButtons].draw(r, fe.text); break;
        case OptionState::Layout: draw_layout(ctx, fe); return; // without the help bar: the meters have its place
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
        touch_device_frame_.deactivate();
        units_frame_.deactivate();
        fps_frame_.deactivate();
        graphics_frame_.deactivate();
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
            if (over_icons(menu_->requested_state())) return false;
            screen(kIconsExtra).advance(kSlotOut);
            return screen(kIcons).advance(kSlotOut);
        case OptionState::Game: screen(kGameExtra).advance(kSlotOut); return screen(kGame).advance(kSlotOut);
        case OptionState::Sound: return screen(kSound).advance(kSlotOut);
        case OptionState::View: screen(kViewExtra).advance(kSlotOut); return screen(kView).advance(kSlotOut);
        case OptionState::Device: screen(kDeviceExtra).advance(kSlotOut); screen(kDeviceTouch).advance(kSlotOut); return screen(kDevice).advance(kSlotOut);
        case OptionState::Keyboard: return screen(kKeys).advance(kSlotOut);
        case OptionState::Graphics:
        case OptionState::Touch: screen(kGraphicsExtra).advance(kSlotOut); return screen(kGraphics).advance(kSlotOut);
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
            if (!over_icons(previous)) {
                for (const Screen icons : {kIcons, kIconsExtra}) {
                    screen(icons).play(kSlotIn, anim(kIconsIn), false);
                    screen(icons).play(kSlotIconsIn2, anim(kIconsIn2), false);
                    screen(icons).play(kSlotOut, anim(kIconsOut), false); // the exit, held at its first frame
                }
            }
            open_graphics_icon();
            icon_frame_.attach(&screen(kIcons), kIconFrames);
            icon_frame_.set(menu_->icon(), pulse);
            break;
        case OptionState::Game:
            screen(kGame).play(kSlotIn, anim(kGameIn), false);
            screen(kGame).play(kSlotOut, anim(kGameOut), false);
            set_tab(1);
            game_frame_.attach(&screen(kGame), kGameFrames);
            game_frame_.set(menu_->game_row(), pulse);
            if (menu_->game_rows() > OptionMenu::kUnitsRow) open_units();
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
            view_frame_.set(menu_->view_row(), pulse);
            open_fps();
            set_tab(4);
            screen(kDefault).play(kSlotLoop, anim(kDefaultLoop), true);
            break;
        case OptionState::Device:
            screen(kDevice).play(kSlotIn, anim(kDeviceIn), false);
            screen(kDevice).play(kSlotOut, anim(kDeviceOut), false);
            set_tab(2);
            device_frame_.attach(&screen(kDevice), kDeviceFrames);
            device_frame_.set(menu_->device(), pulse);
            open_extra_device(kDeviceExtra, extra_device_frame_, OptionMenu::kKeyboardDevice);
            open_extra_device(kDeviceTouch, touch_device_frame_, OptionMenu::kTouchDevice);
            break;
        case OptionState::Keyboard: open_keys(); break;
        case OptionState::Graphics:
        case OptionState::Touch: open_rows(); break;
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
            screen(kIconsExtra).advance(kSlotIn);
            return busy;
        }
        case OptionState::Game: screen(kGameExtra).advance(kSlotIn); return screen(kGame).advance(kSlotIn);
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
        case OptionState::View: screen(kViewExtra).advance(kSlotIn); return screen(kView).advance(kSlotIn);
        case OptionState::Device: screen(kDeviceExtra).advance(kSlotIn); screen(kDeviceTouch).advance(kSlotIn); return screen(kDevice).advance(kSlotIn);
        case OptionState::Keyboard: return screen(kKeys).advance(kSlotIn);
        case OptionState::Graphics:
        case OptionState::Touch: screen(kGraphicsExtra).advance(kSlotIn); return screen(kGraphics).advance(kSlotIn);
        case OptionState::Pad: return screen(kPad).advance(kSlotIn);
        case OptionState::Buttons: return screen(kButtons).advance(kSlotIn);
        default: return false;
        }
    }

    // The tab's label (19,512 item 1, picture n): 1 GAME CONFIG, 2 BUTTON CONFIG, 3 SOUND CONFIG, 4 VIEW CONFIG.
    void set_tab(int picture)
    {
        screen(kTab).set_visible(item(kTab, kTabName), true);
        screen(kTab).set_property(item(kTab, kTabName), kPictureProperty, static_cast<float>(picture));
    }

    // ---- what the draw method sets each frame (0x296780 and the state draws) ----

    void frame()
    {
        screen(kBackground).advance(kSlotLoop);
        default_visible_ = false;
        own_help_ = nullptr;
        fe_->layout_open = menu_->state() == OptionState::Layout && idle();
        switch (menu_->state()) {
        case OptionState::Icons: frame_icons(); break;
        case OptionState::Game: frame_game(); break;
        case OptionState::Sound: frame_sound(); break;
        case OptionState::View: frame_view(); break;
        case OptionState::Device: frame_device(); break;
        case OptionState::Keyboard: frame_keys(); break;
        case OptionState::Graphics:
        case OptionState::Touch: frame_rows(); break;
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
        offer_to_touch();
    }

    // The sections with something of ours in them have two cursors; for a touch screen (docs/dev/TOUCH.md) they are one list.
    void offer_to_touch()
    {
        TapTargets* const taps = tap_targets();
        if (!taps || !idle()) return;
        const auto lines = [&](TapPlace first, float step, int count, int current, u16 confirm = kPadCross) {
            std::vector<TapPlace> places;
            for (int n = 0; n < count; ++n) places.push_back({first.x0, first.y0 + step * static_cast<float>(n), first.x1, first.y1 + step * static_cast<float>(n)});
            taps->offer(&places_, current, std::move(places), false, false, confirm);
        };
        const auto frame = [&](Screen of, i32 group, std::size_t n) { return screen(of).place_of(screen(of).children(item(of, group))[n]); };
        switch (menu_->state()) {
        case OptionState::Icons: {
            if (!menu_->with_graphics()) return;
            std::vector<TapPlace> places;
            for (int n = 0; n <= OptionMenu::kIconCount; ++n) {
                const float x = kIconsLeft + kIconStep * static_cast<float>(n);
                places.push_back({x, kIconsTop, x + kIconSize, kIconsTop + kIconSize});
            }
            const int icon = menu_->icon();
            taps->offer(&places_, icon == OptionMenu::kGraphicsIcon ? kGraphicsPlace : icon < kGraphicsPlace ? icon : icon + 1, std::move(places), false, false);
            return;
        }
        case OptionState::Game:
            if (menu_->game_rows() > OptionMenu::kUnitsRow) lines(frame(kGame, kGameFrames, 0), kCloseLines, menu_->game_rows(), menu_->game_row(), kPadRight); // its next setting
            return;
        case OptionState::View: {
            if (menu_->view_rows() <= OptionMenu::kFpsRow) return;
            const TapPlace first = screen(kView).place_of(item(kView, 37)), second = screen(kView).place_of(item(kView, 38)); // the lines' lights
            taps->offer(&places_, menu_->view_row(), {first, second, {first.x0, first.y0 + kFpsLine, first.x1, first.y1 + kFpsLine}}, false, false, kPadRight);
            return;
        }
        case OptionState::Device:
            if (menu_->devices() > OptionMenu::kDevices) {
                const TapPlace first = frame(kDevice, kDeviceFrames, 0);
                lines(first, frame(kDevice, kDeviceFrames, 1).y0 - first.y0, menu_->devices(), menu_->device());
            }
            return;
        case OptionState::Graphics:
        case OptionState::Touch: {
            constexpr float kFirst = 68, kHigh = 26; // as draw_rows() has them
            lines({32, kFirst, 560, kFirst + kHigh}, row_step(), row_count(), row_here(), opens(row_here()) ? kPadCross : kPadRight);
            return;
        }
        default: return; // their own cursors tell it
        }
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
        const bool graphics = menu_->icon() == OptionMenu::kGraphicsIcon;
        if (idle() && menu_->state() == OptionState::Icons) graphics_frame_.set(graphics ? kGraphicsPlace : -1, anim(FrameCursor::kPulseAnim));
        graphics_frame_.advance();
        s.set_text(item(kIcons, 24), graphics ? ascii_to_glyphs(kGraphicsName) : str(kIconCaption + static_cast<u32>(menu_->icon())));
        help_message_ = static_cast<int>(kIconHelp) + menu_->icon();
        if (graphics) own_help_ = kGraphicsHelp;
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
        if (menu_->game_rows() > OptionMenu::kUnitsRow) frame_units(idle(), row == OptionMenu::kUnitsRow);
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
            view_frame_.set(row, anim(FrameCursor::kPulseAnim));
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
        if (menu_->view_rows() > OptionMenu::kFpsRow) frame_fps(active, row == OptionMenu::kFpsRow);
    }

    // ---- FPS COUNTER (docs/dev/APP.md): ours, VIEW's line once more under the picture ----

    void open_fps()
    {
        ScreenView& s = screen(kViewExtra);
        s.play(kSlotIn, anim(kViewIn), false);
        s.play(kSlotOut, anim(kViewOut), false);
        for (const i32 id : {10, 19, 28, 38, 46, 50}) s.set_visible(item(kViewExtra, id), false); // VIEW POINT's line and picture
        fps_frame_.attach(&s, kViewFrames);
        fps_frame_.restart(-1, anim(FrameCursor::kPulseAnim));
    }

    void frame_fps(bool active, bool here)
    {
        ScreenView& s = screen(kViewExtra);
        if (active) {
            fps_frame_.set(here ? 0 : -1, anim(FrameCursor::kPulseAnim));
            s.set_visible(item(kViewExtra, 11), menu_->fps() == 0);
            s.set_visible(item(kViewExtra, 12), menu_->fps() != 0);
        }
        fps_frame_.advance();
        set_text(s, 0, active ? ascii_to_glyphs(kFpsName) : std::vector<u16>{}, false);
        for (int k = 0; k < 2; ++k) set_text(s, 1 + k, active ? str(k == 0 ? kOn : kOff) : std::vector<u16>{}, menu_->fps() == k);
        s.set_visible(item(kViewExtra, 37), active && here);
        if (here) own_help_ = kFpsHelp;
    }

    // ---- UNITS (docs/dev/APP.md "Metric units"): ours, GAME CONFIG's first line once more under the others ----

    // The ten lines move together. The circles of the first nine are one tall picture, which can't: CA SIGN's stand in for it.
    void open_units()
    {
        ScreenView &s = screen(kGame), &e = screen(kGameExtra);
        e.play(kSlotIn, anim(kGameIn), false);
        e.play(kSlotOut, anim(kGameOut), false);
        for (const i32 first : kLineGroups)
            for (int r = 0; r < OptionMenu::kGameRows; ++r) {
                s.set_property(item(kGame, first + r), kYProperty, kCloseLines * static_cast<float>(r));
                if (r > 0) e.set_visible(item(kGameExtra, first + r), false);
            }
        for (const i32 first : kLineGroups) e.set_property(item(kGameExtra, first), kYProperty, kCloseLines * OptionMenu::kUnitsRow);
        for (i32 id = kTallCircles; id < kCaSignCircles; ++id) {
            s.set_visible(item(kGame, id), false);
            e.set_visible(item(kGameExtra, id), false);
        }
        for (i32 k = 0; k < 3; ++k) {
            s.set_property(item(kGame, kCaSignCircles + k), kYProperty, kCloseLines * 9);
            const std::size_t circle = item(kGameExtra, kCaSignCircles + k);
            e.set_property(circle, kYProperty, 0);
            e.set_property(circle, kXProperty, k == 0 ? 0.0f : 128.0f); // under ON and OFF
            e.set_visible(circle, k < 2);
        }
        units_frame_.attach(&e, kGameFrames);
        units_frame_.restart(-1, anim(FrameCursor::kPulseAnim));
    }

    void frame_units(bool active, bool here)
    {
        ScreenView& s = screen(kGameExtra);
        if (active) units_frame_.set(here ? 0 : -1, anim(FrameCursor::kPulseAnim));
        units_frame_.advance();
        for (int k = 0; k < 2; ++k) {
            s.set_visible(item(kGameExtra, 41 + k), menu_->units() == k);
            set_text(s, k, active ? ascii_to_glyphs(kUnitNames[k]) : std::vector<u16>{}, menu_->units() == k);
        }
        set_text(s, 2, active ? ascii_to_glyphs(kUnitsName) : std::vector<u16>{}, false);
        s.set_visible(item(kGameExtra, 111), active && here);
        if (here) own_help_ = kUnitsHelp;
    }

    void draw_game(Renderer2D& r)
    {
        if (menu_->game_rows() <= OptionMenu::kUnitsRow) {
            draw_with_default(r, kGame);
            return;
        }
        if (default_visible_) screens_[kDefault].draw(r, fe_->text);
        // Both screens in the original's order: the lines, the circles, then the marks and the words.
        const auto draw = [&](Screen of, std::initializer_list<i32> groups, float down = 0) {
            for (const i32 id : {kGameTexts, kGameFrames, kGameCircles, kGameHere, kGameLines})
                screens_[of].set_visible(item(of, id), std::ranges::find(groups, id) != groups.end());
            screens_[of].draw(r, fe_->text, 0, down);
        };
        for (const Screen of : {kGame, kGameExtra}) draw(of, {kGameHere, kGameLines});
        for (int n = 0; n <= OptionMenu::kUnitsRow; ++n) {
            if (n == 9) draw(kGame, {kGameCircles}); // CA SIGN has three
            else draw(kGameExtra, {kGameCircles}, kCloseLines * static_cast<float>(n));
        }
        for (const Screen of : {kGame, kGameExtra}) draw(of, {kGameTexts, kGameFrames});
    }

    // ---- GRAPHICS (docs/dev/APP.md "Graphics settings"): ours, its icon and its page ----

    void make_graphics_pictures(GameContext& ctx)
    {
        icon_ = ctx.renderer.texture_from_rgba("graphics icon", kIconPixels, kIconPixels, draw_graphics_icon(kIconPixels));
        std::string error;
        const auto data = ctx.vfs.load(kScreenEntries[kTab], &error);
        const auto offset = screen(kTab).file().tim2_offset;
        if (!data || !offset || static_cast<std::size_t>(offset) >= data->size()) return;
        auto pictures = decode_tim2(ByteSpan(*data).subspan(static_cast<std::size_t>(offset)), &error);
        if (!pictures || pictures->pictures.size() <= kViewTab) return;
        Tim2Picture& p = pictures->pictures[kViewTab];
        write_graphics_tab(p.width, p.height, p.rgba);
        tab_ = ctx.renderer.texture_from_rgba("graphics tab", p.width, p.height, p.rgba);
    }

    // States drawn over the icons, which stay as they are.
    static bool over_icons(OptionState s) { return s == OptionState::DefaultAsk || s == OptionState::DefaultDone; }

    // The icons after its place move one on; a second screen has the square there and its frame.
    void open_graphics_icon()
    {
        if (!menu_->with_graphics()) return;
        ScreenView& e = screen(kIconsExtra);
        for (const i32 id : {23, 24, 25, 26}) e.set_visible(item(kIconsExtra, id), false);
        for (int i = 0; i < OptionMenu::kIconCount; ++i) {
            e.set_visible(item(kIconsExtra, 16 + i), i == kGraphicsPlace);
            if (i < kGraphicsPlace) continue;
            const float x = kIconStep * static_cast<float>(i + 1);
            for (const i32 first : {2, 9}) screen(kIcons).set_property(item(kIcons, first + i), kXProperty, x);
            screen(kIcons).set_property(item(kIcons, 16 + i), kXProperty, x + kIconSize / 2);
        }
        graphics_frame_.attach(&e, kIconFrames);
        graphics_frame_.restart(menu_->icon() == OptionMenu::kGraphicsIcon ? kGraphicsPlace : -1, anim(FrameCursor::kPulseAnim));
    }

    void draw_icons(Renderer2D& r)
    {
        screens_[kIcons].draw(r, fe_->text);
        if (!menu_->with_graphics()) return;
        const ScreenView& e = screens_[kIconsExtra];
        e.draw(r);
        const float opacity = e.property(item(kIconsExtra, 26), kOpacityProperty);
        if (!icon_ || opacity <= 0) return;
        const Rgba colour{255, 255, 255, static_cast<u8>(std::lround(255 * std::min(opacity, 1.0f)))};
        const float left = kIconsLeft + kIconStep * kGraphicsPlace;
        std::array<Vertex2D, 4> v;
        for (std::size_t i = 0; i < v.size(); ++i) {
            const float u = static_cast<float>(i & 1), down = static_cast<float>(i >> 1);
            v[i] = {left + kIconSize * u, kIconsTop + kIconSize * down, u, down, colour};
        }
        r.draw_strip(icon_, v.data(), v.size());
    }

    // GRAPHICS and TOUCH SCREEN are pages of the same kind: a name in each row and one of several settings.
    bool on_touch_page() const { return menu_->state() == OptionState::Touch; }
    int row_count() const { return on_touch_page() ? static_cast<int>(TouchSettings::kRows) : static_cast<int>(Graphics::kRows); }
    int row_here() const { return on_touch_page() ? menu_->touch_row() : menu_->graphics_row(); }
    float row_step() const { return row_count() > OptionMenu::kGameRows ? kCloseLines : 32.0f; } // [C: 19,513] for ten
    bool opens(int n) const { return on_touch_page() && n == TouchSettings::kLayout; }
    const char* row_name(int n) const
    {
        return on_touch_page() ? TouchSettings::name(static_cast<TouchSettings::Row>(n)) : Graphics::name(static_cast<Graphics::Row>(n));
    }
    std::string row_text(int n) const
    {
        if (on_touch_page()) return TouchSettings::text(static_cast<TouchSettings::Row>(n), touch_->value(static_cast<TouchSettings::Row>(n)));
        return Graphics::text(static_cast<Graphics::Row>(n), graphics_->value(static_cast<Graphics::Row>(n)));
    }

    // GAME CONFIG's lines without their ON and OFF, and without those that are left over.
    void open_rows()
    {
        ScreenView& s = screen(kGraphics);
        s.play(kSlotIn, anim(kGameIn), false);
        s.play(kSlotOut, anim(kGameOut), false);
        ScreenView& e = screen(kGraphicsExtra); // its first line stands under the others
        e.play(kSlotIn, anim(kGameIn), false);
        e.play(kSlotOut, anim(kGameOut), false);
        for (const Screen of : {kGraphics, kGraphicsExtra})
            for (const i32 id : {kGameFrames, kGameCircles}) screen(of).set_visible(item(of, id), false);
        for (int r = 0; r < OptionMenu::kGameRows; ++r) {
            s.set_visible(item(kGraphics, 151 + r), r < row_count());
            for (const i32 first : kLineGroups) s.set_property(item(kGraphics, first + r), kYProperty, row_step() * static_cast<float>(r));
            e.set_visible(item(kGraphicsExtra, 151 + r), r == 0 && row_count() > OptionMenu::kGameRows);
        }
        for (const i32 first : kLineGroups) e.set_property(item(kGraphicsExtra, first), kYProperty, row_step() * OptionMenu::kGameRows);
        if (!on_touch_page()) screen(kTab).set_visible(item(kTab, kTabName), tab_ == nullptr); // ours has the name
        screen(kDefault).play(kSlotLoop, anim(kDefaultLoop), true);
    }

    void frame_rows()
    {
        ScreenView& s = screen(kGraphics);
        const bool active = idle();
        advance_default();
        for (int r = 0; r < OptionMenu::kGameRows; ++r) {
            s.set_visible(item(kGraphics, 111 + r), active && r == row_here());
            set_text(s, r < 9 ? 3 * r + 2 : 30, active && r < row_count() ? ascii_to_glyphs(row_name(r)) : std::vector<u16>{}, false); // the tenth has three settings
        }
        ScreenView& e = screen(kGraphicsExtra);
        for (int r = 0; r < OptionMenu::kGameRows; ++r) e.set_visible(item(kGraphicsExtra, 111 + r), active && r == 0 && row_here() == OptionMenu::kGameRows);
        set_text(e, 2, active && row_count() > OptionMenu::kGameRows ? ascii_to_glyphs(row_name(OptionMenu::kGameRows)) : std::vector<u16>{}, false);
        own_help_ = on_touch_page() ? TouchSettings::help(static_cast<TouchSettings::Row>(menu_->touch_row()))
                                    : Graphics::help(static_cast<Graphics::Row>(menu_->graphics_row()));
    }

    // The race's display that the editor moves, and what to do; the rest is TouchControls'.
    void draw_layout(GameContext& ctx, FrontEnd& fe)
    {
        if (!sample_ && !no_sample_) {
            std::string error;
            sample_ = HudSample::load(ctx, &error);
            no_sample_ = !sample_;
            if (no_sample_) TXRD2R_LOG_ERROR("layout editor: %s", error.c_str());
        }
        if (sample_) sample_->draw(ctx.renderer);
        constexpr u32 kCentred = 0x12;
        if (idle() && fe.text) fe.text->draw({kLayoutHelpLeft, kLayoutHelpTop, 456, kLayoutHelpTop + 16, 0, kCentred, 1, 0}, ascii_to_glyphs(kLayoutHelp));
    }

    // Each row's setting, and beside the chosen row's that there are others.
    void draw_rows(Renderer2D& r)
    {
        draw_with_default(r, kGraphics);
        screens_[kGraphicsExtra].draw(r, fe_->text);
        if (!idle() || !fe_->text || (on_touch_page() ? !touch_ : !graphics_)) return;
        constexpr int kLeft = 336, kRight = 560, kFirst = 73, kArrow = 16, kSliderRight = 480; // px, of GAME CONFIG's page
        constexpr u32 kCentred = 0x12, kAtLeft = 0x11, kAtRight = 0x14;
        for (int n = 0; n < row_count(); ++n) {
            const int y = kFirst + static_cast<int>(row_step()) * n;
            const bool slider = !on_touch_page() && n == Graphics::kSmoke;
            fe_->text->draw({slider ? kSliderRight : kLeft, y, slider ? kRight - kArrow : kRight, y + 16, 0, kCentred, 1, kHighlightPalette}, ascii_to_glyphs(row_text(n)));
            if (slider) {
                constexpr float kX = kLeft + 24, kWide = kSliderRight - kX, kHigh = 6;
                const auto choices = Graphics::choices(Graphics::kSmoke);
                const float share = static_cast<float>(std::ranges::find(choices, graphics_->smoke) - choices.begin()) / static_cast<float>(choices.size() - 1);
                const float top = static_cast<float>(y) + 5;
                r.fill(kX, top, kWide, kHigh, {0, 0, 0, 160});
                r.fill(kX + 1, top + 1, (kWide - 2) * share, kHigh - 2, kSliderColour);
            }
            if (n != row_here() || opens(n)) continue;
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
        // The drawing on the right: picture 6 + device. KEYBOARD and TOUCH SCREEN have their own (draw_device).
        const bool keyboard = menu_->device() == OptionMenu::kKeyboardDevice;
        const bool touch = menu_->device() == OptionMenu::kTouchDevice;
        s.set_visible(item(kDevice, 30), !keyboard && !touch);
        if (!keyboard && !touch) s.set_property(item(kDevice, 30), kPictureProperty, static_cast<float>(6 + menu_->device()));
        ScreenView& extra = screen(kDeviceExtra);
        if (active) extra_device_frame_.set(keyboard ? 2 : -1, anim(FrameCursor::kPulseAnim));
        extra_device_frame_.advance();
        set_text(extra, 2, active ? ascii_to_glyphs(kKeyboardName) : std::vector<u16>{}, false);
        if (keyboard) own_help_ = kKeyboardHelp;
        if (active) touch_device_frame_.set(touch ? 2 : -1, anim(FrameCursor::kPulseAnim));
        touch_device_frame_.advance();
        set_text(screen(kDeviceTouch), 2, active ? ascii_to_glyphs(kTouchName) : std::vector<u16>{}, false);
        if (touch) own_help_ = kTouchHelp;
    }

    // ---- KEYBOARD (docs/dev/APP.md "Keyboard"): ours, made of the game's own pictures ----

    bool with_touch() const { return menu_->devices() > OptionMenu::kTouchDevice; }

    // The device list's third line once more, drawn lower.
    void open_extra_device(Screen of, FrameCursor& cursor, int device)
    {
        ScreenView& s = screen(of);
        s.play(kSlotIn, anim(kDeviceIn), false);
        s.play(kSlotOut, anim(kDeviceOut), false);
        for (const i32 id : {24, 25, 30}) s.set_visible(item(of, id), false);
        cursor.attach(&s, kDeviceFrames);
        // restart: with no line to mark, the frames still have to be hidden
        cursor.restart(menu_->device() == device ? 2 : -1, anim(FrameCursor::kPulseAnim));
    }

    // Our drawing in the place of the game's (item 30), which is hidden but still moves and fades with the list.
    void draw_device(Renderer2D& r, const std::string& name, std::vector<u8> (*draw)())
    {
        const Texture* t = r.find_texture(name);
        if (!t) t = r.texture_from_rgba(name, kKeyboardPictureWidth, kKeyboardPictureHeight, draw());
        if (!t) return;
        const ScreenView& s = screens_[kDevice];
        const std::size_t place = item(kDevice, 30);
        const float x = s.property(place, kXProperty), y = s.property(place, kYProperty);
        const float x1 = x + static_cast<float>(t->width), y1 = y + static_cast<float>(t->height);
        const Rgba c{255, 255, 255, static_cast<u8>(std::clamp(s.property(place, kOpacityProperty), 0.0F, 1.0F) * 255 + 0.5F)};
        const Vertex2D corners[] = {{x, y, 0, 0, c}, {x1, y, 1, 0, c}, {x, y1, 0, 1, c}, {x1, y1, 1, 1, c}};
        r.draw_strip(t, corners, 4);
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
    const Texture *icon_ = nullptr, *tab_ = nullptr; // GRAPHICS' own pictures; the renderer keeps them
    std::unique_ptr<HudSample> sample_; // the layout editor's
    bool no_sample_ = false;
    TouchSettings* touch_ = nullptr; // the same for TOUCH SCREEN
    FrameCursor extra_device_frame_, touch_device_frame_, units_frame_, fps_frame_, graphics_frame_;
    char places_ = 0; // its address names the lists of offer_to_touch()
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
