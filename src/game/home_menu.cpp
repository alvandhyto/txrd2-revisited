// HOMEMENU: the front end (docs/specs/frontend.md) and its page 15, the main menu.
//
// HOMEMENU holds the front-end state shared by the pages and the current page object, and switches pages when one
// asks (frontend.md §2). Pages written so far: 15, the main menu (below); 22 GAME OPTION, 1 the memory card page,
// 0 the name entry and 12 the Conquest hub (game/*_page.cpp).
//
// The main menu, from the game's own screen files and animations: the icon row with its entrance animations, the
// frame pulsing under the cursor, the art on the right changing per mode, the caption naming the mode, the list of
// Conquest Mode and Record Tour, and the navigation between them (frontend.md §4).
// PLACEHOLDERS, tracked in frontend.md §4.4–4.7: leaving a page isn't animated (the switch is immediate); pages not
// written yet are logged and the menu stays; there are no save files yet, so CONTINUE is always disabled and NEW
// GAME PLUS locked.
#include "game/home_menu.hpp"

#include <cstdlib>
#include "audio/menu_sound.hpp"
#include "save/system_data.hpp"
#include "audio/music_player.hpp"
#include "base/log.hpp"
#include "formats/anim.hpp"
#include "formats/race_table.hpp"
#include "formats/text.hpp"
#include "game/front_end.hpp"
#include "game/menu_music.hpp"
#include "game/race_music.hpp"
#include "game/race_session.hpp"
#include "game/system_config.hpp"
#include "input/menu_code.hpp"
#include "menu/cursor.hpp"
#include "menu/frame_cursor.hpp"
#include "menu/help_bar.hpp"
#include "menu/screen_view.hpp"
#include "menu/text_draw.hpp"
#include "render/renderer2d.hpp"
#include "vfs/vfs.hpp"

#include <iterator>
#include <memory>
#include <optional>
#include <vector>

namespace txrd2r {

namespace {

// frontend.md §4.1–4.2.
constexpr i32 kCaptionItem = 20;           // text box on 19,643
constexpr u32 kCaptionFirstString = 2589;  // + cursor: CONQUEST MODE ... GAME OPTION
constexpr u32 kListFirstString = 2595;     // CONTINUE, NEW GAME, NEW GAME PLUS
// Icons: 0 CONQUEST MODE, 1 RECORD CHALLENGE, 2 RECORD TOUR, 3 VS BATTLE, 4 REPLAY THEATER, 5 GAME OPTION.
constexpr int kConquest = 0, kRecordTour = 2, kVsBattle = 3;
constexpr int kListContinue = 0, kListNewGame = 1;

// frontend.md §4.3: enabled masks and the groups that show them.
constexpr u32 kAllIcons = 0x3F;
constexpr u32 kVsBattleBit = 1u << kVsBattle;
constexpr i32 kIconMaskGroup = 22;  // on 19,643
constexpr i32 kListMaskGroup = 27;  // on 19,644
constexpr i32 kNewGamePlusGroup = 26; // on 19,644
constexpr float kDisabledOpacity = 0.3f;

// frontend.md §4.4 step 7, §5: the help bar's hints. Bit 0 SELECT SHORT CUT MENU, bit 1 OK, bit 2 CANCEL.
constexpr u32 kHintsIcons = HelpBar::kHintOk, kHintsList = HelpBar::kHintOk | HelpBar::kHintCancel;

// frontend.md §4.5: the pages the icons lead to.
constexpr int kPageForIcon[] = {-1, 30, -1, 47, 35, 22};
constexpr int kPageRecordTour = 33;
constexpr int kPageConquestContinue = 12, kPageConquestNew = 0; // CONTINUE goes to 13 in a case not traced

// VS BATTLE's list, the port's own words
constexpr const char* kVersusList[] = {"HOST A RACE", "JOIN A RACE"};
constexpr const char* kVersusHelp[] = {"Open a room for a friend to join over the network.", "Join a friend's room by its code."};

enum class State { Icons = 0, List = 1 };

constexpr i32 kArtOldItem = 18, kArtNewItem = 19; // sprites on 19,642
constexpr i32 kArtFirstPicture = 12;
constexpr std::size_t kArtSlot = 13;              // the widget's animation track
constexpr u32 kArtAnim = 745;

constexpr i32 kIconFramesGroup = 23; // on 19,643
constexpr i32 kListFramesGroup = 28; // on 19,644

// Entrance animations: (screen, slot, animation, loop).
struct Entrance {
    std::size_t screen;
    std::size_t slot;
    u32 anim;
    bool loop;
};
// frontend.md §4.2, §4.7: slot 1 of the icons (748) and of the list (750) are the exit animations, held at frame 0
// until the state closes.
constexpr Entrance kBackgroundEntrance[] = {{0, 0, 743, false}, {0, 1, 744, true}};
constexpr Entrance kIconRowEntrance[] = {{1, 0, 746, false}, {1, 1, 748, false}, {1, 2, 747, false}};
constexpr Entrance kListEntrance[] = {{2, 0, 749, false}, {2, 1, 750, false}};
constexpr std::size_t kExitSlot = 1;

class MainMenuPage final : public FrontEndPage {
public:
    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        fe_ = &fe;
        online_ = ctx.extras != nullptr;
        // frontend.md §4.3 (0x23EB40): Conquest's CONTINUE needs a game started in the save state (word +0 = 1).
        has_save_to_continue_ = ctx.system_data && ctx.system_data->state().conquest_started();
        for (const u32 entry : kMainMenuScreens) {
            std::string error;
            auto view = ScreenView::load(ctx.vfs, entry, &error);
            if (!view) {
                TXRD2R_LOG_ERROR("main menu screen %u: %s", entry, error.c_str());
                return;
            }
            screens_.push_back(std::move(*view));
        }
        // frontend.md §4.3 (0x23FC40): the starting cursor is the icon of the page the player comes back from.
        switch (fe.previous_page) {
        case 22: cursor_ = 5; break;
        case 35: cursor_ = 4; break;
        case 47: cursor_ = 3; break;
        case 33: cursor_ = 2; break;
        case 30: cursor_ = 1; break;
        default: cursor_ = 0; break;
        }
        open_icon_row(/*from_list=*/false);
    }

    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.size() != kMainMenuScreens.size()) return;
        // frontend.md §4.3: VS BATTLE needs both controllers.
        // The port's own races over a network, which need one.
        icon_mask_ = ctx.pad.controllers >= 2 || online_ ? (icon_mask_ | kVsBattleBit) : (icon_mask_ & ~kVsBattleBit);
        // frontend.md §4.7: no input while a state closes or opens.
        const MenuCode code = reader_.next(ctx.pad);
        if (!closing_ && !opening_) handle(code);

        ScreenView& bg = screens_[0];
        ScreenView& icons = screens_[1];
        // Closing (0x23F530): the exit animation of the state being left runs to its end, then the new state opens.
        if (closing_) {
            bool busy = false;
            if (state_ == State::Icons && target_ == State::List) busy = icons.advance(kExitSlot);
            if (state_ == State::List && target_ == State::Icons) busy = screens_[2].advance(kExitSlot);
            if (!busy) {
                closing_ = false;
                const State from = state_;
                if (target_ == State::List) open_list();
                else open_icon_row(from == State::List);
            }
        }
        // Opening (frontend.md §4.2, 0x23F670): the entrance animations move until they're done, then the art
        // sprite showing the current mode is made visible.
        if (opening_) {
            bool busy = false;
            if (state_ == State::Icons) {
                busy |= bg.advance(0);
                busy |= icons.advance(0);
                if (!opened_from_list_) busy |= icons.advance(2);
            } else {
                busy |= screens_[2].advance(0);
            }
            if (!busy) {
                opening_ = false;
                if (state_ == State::Icons) bg.set_property(bg.item_by_id(kArtNewItem), 15, 1.0f);
            }
        }
        bg.advance(1); // the looping background animation
        // The art widget (0x2210F0): while the old and new pictures differ, the change animation moves; when it's
        // done both sprites show the new one.
        if (art_previous_ != art_current_ && !bg.advance(kArtSlot)) art_previous_ = art_current_;
        bg.set_property(bg.item_by_id(kArtOldItem), 0, static_cast<float>(kArtFirstPicture + art_previous_));
        bg.set_property(bg.item_by_id(kArtNewItem), 0, static_cast<float>(kArtFirstPicture + art_current_));
        // The frame under the cursor pulses.
        (state_ == State::List ? list_frame_ : icon_frame_).advance();

        // Enabled masks, applied every frame after the animations (frontend.md §4.3, 0x222580).
        apply_mask(icons, kIconMaskGroup, icon_mask_);
        ScreenView& list_screen = screens_[2];
        apply_mask(list_screen, kListMaskGroup, list_mask_);
        list_screen.set_visible(list_screen.item_by_id(kNewGamePlusGroup), show_new_game_plus());

        // The help bar's hints (frontend.md §4.4 step 7, §5): OK always, CANCEL in the list.
        fe.help_hints = state_ == State::List ? kHintsList : kHintsIcons;

        // Texts, set every frame like the original.
        if (const TextBank* bank = fe.text ? fe.text->bank() : nullptr) {
            icons.set_text(icons.item_by_id(kCaptionItem), bank->string(kCaptionFirstString + static_cast<u32>(cursor_)));
            ScreenView& list = screens_[2];
            for (i32 i = 0; i < 3; ++i)
                if (cursor_ == kVsBattle) list.set_text(list.item_by_id(i), i < 2 ? ascii_to_glyphs(kVersusList[i]) : std::vector<u16>{});
                else list.set_text(list.item_by_id(i), (i < 2 || show_new_game_plus())
                                                      ? bank->string(kListFirstString + static_cast<u32>(i))
                                                      : std::vector<u16>{});
        }
    }

    void draw(GameContext& ctx, FrontEnd& fe) override
    {
        // Screens of a page draw in list order (frontend.md §2); the list only in its state.
        for (std::size_t i = 0; i < screens_.size(); ++i)
            if (i != 2 || state_ == State::List) screens_[i].draw(ctx.renderer, fe.text);
        // The page's draw ends with the shared help bar (0x228520 with −1), so it sits on top.
        if (!fe.help_bar) return;
        if (state_ == State::List && cursor_ == kVsBattle) fe.help_bar->draw(ctx.renderer, fe.text, ascii_to_glyphs(kVersusHelp[list_cursor_ == 0 ? 0 : 1]), fe.help_hints);
        else fe.help_bar->draw(ctx.renderer, fe.text, -1, fe.help_hints);
    }

private:
    const Anim* anim(u32 n) const { return fe_ ? fe_->anim(n) : nullptr; }
    const Anim* pulse() const { return anim(FrameCursor::kPulseAnim); }

    void play_entrance(const Entrance* list, std::size_t count)
    {
        for (std::size_t i = 0; i < count; ++i) screens_[list[i].screen].play(list[i].slot, anim(list[i].anim), list[i].loop);
    }

    bool show_new_game_plus() const { return new_game_plus_ && cursor_ == kConquest; }

    static void apply_mask(ScreenView& screen, i32 group, u32 mask)
    {
        const auto kids = screen.children(screen.item_by_id(group));
        for (std::size_t i = 0; i < kids.size() && i < 32; ++i)
            screen.set_property(kids[i], 15, ((mask >> i) & 1u) ? 1.0f : kDisabledOpacity);
    }

    // frontend.md §4.4: one menu code per frame.
    void handle(MenuCode code)
    {
        // The navigator of the current state: left/right on the icon row, up/down in the list.
        int step = 0;
        if (state_ == State::Icons) step = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        else step = code == MenuCode::Up ? -1 : code == MenuCode::Down ? 1 : 0;
        if (step != 0) {
            const u32 mask = state_ == State::Icons ? icon_mask_ : list_mask_;
            const int from = state_ == State::Icons ? cursor_ : list_cursor_;
            const CursorMove m = move_cursor(mask, from, step);
            play_menu_sound(m.kind == MoveKind::Stayed ? kMenuSoundRefused : kMenuSoundCursor);
            if (m.index != from) {
                if (state_ == State::Icons) select_mode(m.index);
                else select_list(m.index);
            }
            return;
        }
        if (code == MenuCode::Back) {
            play_menu_sound(state_ == State::List ? kMenuSoundBack : kMenuSoundRefused);
            if (!history_.empty()) {
                const State to = history_.back();
                history_.pop_back();
                set_state(to);
            }
            return;
        }
        if (code == MenuCode::Confirm) {
            play_menu_sound(kMenuSoundConfirm);
            confirm();
        }
    }

    // frontend.md §4.5 (0x23EB40).
    void confirm()
    {
        const State from = state_;
        State to = from;
        if (from == State::Icons) {
            if (cursor_ == kConquest || cursor_ == kRecordTour || (cursor_ == kVsBattle && online_)) {
                to = State::List;
                list_cursor_ = 0;
            } else {
                request_page(kPageForIcon[cursor_]);
            }
        } else if (cursor_ == kVsBattle) {
            if (fe_) fe_->versus_joins = list_cursor_ == 1;
            request_page(kVersusPage);
        } else if (cursor_ == kRecordTour) {
            request_page(kPageRecordTour);
        } else if (cursor_ == kConquest) {
            if (list_cursor_ == kListContinue) request_page(kPageConquestContinue);
            else request_page(kPageConquestNew);
        }
        if (to == State::List) list_mask_ = build_list_mask();
        history_.push_back(from);
        set_state(to);
    }

    u32 build_list_mask() const
    {
        if (cursor_ == kVsBattle) return 0b11;
        u32 m = 1u << kListNewGame;
        if (has_save_to_continue_) m |= 1u << kListContinue;
        if (cursor_ == kConquest && new_game_plus_) m |= 1u << 2;
        return m;
    }

    void request_page(int page)
    {
        // frontend.md §4.5: a page request with the front end's timer (0x20C5C0 with 1).
        requested_page_ = page;
        if (fe_) fe_->request_page(page, true);
    }

    void set_state(State s)
    {
        if (s == state_) {
            if (s == State::List) select_list(step_enabled(list_mask_, list_cursor_, 0));
            return;
        }
        // frontend.md §4.7: close the current state first; its frames are hidden (0x221AA0).
        (state_ == State::List ? list_frame_ : icon_frame_).deactivate();
        closing_ = true;
        target_ = s;
    }

    void select_list(int c)
    {
        list_cursor_ = c;
        list_frame_.set(list_cursor_, pulse());
    }

    // frontend.md §4.2 (0x23F830): coming back from the list keeps the background as it is.
    void open_icon_row(bool from_list)
    {
        state_ = State::Icons;
        opening_ = true;
        opened_from_list_ = from_list;
        if (!from_list) play_entrance(kBackgroundEntrance, std::size(kBackgroundEntrance));
        play_entrance(kIconRowEntrance, std::size(kIconRowEntrance));
        art_previous_ = art_current_ = cursor_;
        screens_[0].play(kArtSlot, anim(kArtAnim), false);
        icon_frame_.attach(&screens_[1], kIconFramesGroup);
        icon_frame_.set(cursor_, pulse());
    }

    void select_mode(int c)
    {
        cursor_ = c;
        art_previous_ = art_current_;
        art_current_ = c;
        screens_[0].play(kArtSlot, anim(kArtAnim), false);
        icon_frame_.set(cursor_, pulse());
    }

    void open_list()
    {
        state_ = State::List;
        opening_ = true;
        play_entrance(kListEntrance, std::size(kListEntrance));
        list_frame_.attach(&screens_[2], kListFramesGroup);
        // Selecting the state re-checks its cursor against the mask (frontend.md §4.3, 0x217230).
        select_list(step_enabled(list_mask_, list_cursor_, 0));
    }

public:
    // For tests.
    int cursor() const { return cursor_; }
    int list_cursor() const { return list_cursor_; }
    bool in_list() const { return state_ == State::List; }
    int requested_page() const { return requested_page_; }

private:
    std::vector<ScreenView> screens_; // 19,642 background, 19,643 icons, 19,644 list
    FrontEnd* fe_ = nullptr;
    FrameCursor icon_frame_, list_frame_;
    int cursor_ = 0; // frontend.md §4.3: 0 when coming from the title
    int art_previous_ = 0, art_current_ = 0;
    State state_ = State::Icons;
    bool opening_ = false;
    bool opened_from_list_ = false;
    bool closing_ = false;   // frontend.md §4.7
    State target_ = State::Icons;
    int list_cursor_ = 0;
    u32 icon_mask_ = kAllIcons; // +0xD0
    u32 list_mask_ = 0;         // +0xD4
    std::vector<State> history_;
    MenuCodeReader reader_;
    int requested_page_ = -1;
    // PLACEHOLDERS until save data exists (frontend.md §4.3).
    bool has_save_to_continue_ = false;
    bool new_game_plus_ = false;
    bool online_ = false; // VS BATTLE over a network (docs/dev/ONLINE.md); off without the port's extras
};

// PLACEHOLDER for pages not implemented yet: their own screens (after the 21 every page shares), from the page list
// at 0x3C74F0 (frontend.md §2), drawn as loaded with no logic. Back returns to the main menu.
std::vector<u32> placeholder_screens(int page)
{
    // Archive entries, through the screen table at 0x3C5270 (frontend.md §1).
    switch (page) {
    // pages 10, 25 and 44 share one list: the garage and its PLAYER'S CAR and TUNE UP (frontend.md §14)
    case 10:
    case 25:
    case 44: return {19678, 19679, 19718, 19590, 19724, 19534, 19535, 19420, 19565, 19605};
    case 3: return {19375, 19376, 19377, 19378, 19379, 19380, 19381, 19382, 19383, 19390, 19318, 19319, 19320, 19321,
                    19322, 19323, 19324, 19325, 19399, 19400, 19402, 19401};
    case 14: return {19543, 19546, 19547, 19548, 19549, 19550, 19551, 19411, 19394, 19396, 19397, 19398, 19395, 19391,
                     19392, 19393, 19598, 19599};
    // page 38, TUNE UP's SETTINGS (frontend.md §19): its screens after the shared 21
    case 38: return {19709, 19710, 19711, 19542, 19536, 19537, 19538, 19539, 19540, 19541, 19553, 19693, 19694, 19695,
                     19696, 19697, 19698, 19699, 19703, 19704, 19705, 19700, 19701, 19702, 19445, 19446, 19420};
    case 21: return {19680, 19681, 19682, 19683, 19684, 19685}; // TUNE UP's NUMBER PLATE (frontend.md §18)
    // page 23, TUNE UP's PARTS LIBRARY and its sub-pages (frontend.md §17): 40 screens after the shared 21
    case 23: return {19565, 19566, 19567, 19568, 19569, 19570, 19571, 19572, 19573, 19574, 19575, 19576, 19577, 19678,
                     19468, 19469, 19471, 19472, 19473, 19474, 19475, 19476, 19477, 19480, 19404, 19482, 19484, 19493,
                     19488, 19494, 19491, 19495, 19496, 19507, 19508, 19420, 19605, 19606, 19608, 19609};
    case 40: return {19453, 19455, 19552};
    case 27: return {19543, 19544, 19545, 19546, 19598};
    case 4: return {19645, 19647, 19384, 19385, 19386, 19387, 19388, 19389, 19602};
    case 43: return {19453, 19454, 19455, 19456, 19457, 19458, 19459, 19460, 19461, 19462, 19463, 19464, 19612};
    case 13: return {19620, 19618, 19619, 19623, 19621, 19622};
    case 33: return {19590, 19591, 19724, 19445, 19446, 19440, 19441, 19442, 19443, 19444, 19447, 19448, 19597};
    case 47: return {19413, 19414, 19592, 19593, 19590, 19591, 19724, 19297, 19298, 19299, 19300, 19301, 19302, 19303,
                     19613};
    default: return {};
    }
}

class PlaceholderPage final : public FrontEndPage {
public:
    explicit PlaceholderPage(int page) : page_(page) {}
    void enter(GameContext& ctx, FrontEnd&) override
    {
        std::vector<u32> list = placeholder_screens(page_);
        // Dev switch (dev/APP.md): draw only the listed archive entries, to look at a page's screens one at a time.
        if (const char* only = std::getenv("TXRD2R_DEV_SCREENS")) {
            list.clear();
            for (const char* q = only; *q;) {
                char* e = nullptr;
                list.push_back(static_cast<u32>(std::strtoul(q, &e, 10)));
                q = *e ? e + 1 : e;
            }
        }
        for (const u32 n : list) {
            std::string error;
            if (auto v = ScreenView::load(ctx.vfs, n, &error)) screens_.push_back(std::move(*v));
            else TXRD2R_LOG_ERROR("page %d screen %u: %s", page_, n, error.c_str());
        }
        TXRD2R_LOG_INFO("front end: page %d is a placeholder (%zu screens)", page_, screens_.size());
    }
    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (reader_.next(ctx.pad) == MenuCode::Back) fe.request_page(kMainMenuPage, false);
    }
    void draw(GameContext& ctx, FrontEnd& fe) override
    {
        for (auto& s : screens_) s.draw(ctx.renderer, fe.text);
    }

private:
    int page_;
    std::vector<ScreenView> screens_;
    MenuCodeReader reader_;
};


// HOMEMENU: the front-end state, the shared resources and the current page (frontend.md §2).
class HomeMenuMode final : public Mode {
public:
    TouchUse touch_use() const override { return page_ && fe_.layout_open ? TouchUse::Edit : TouchUse::Menu; }
    bool settled() const override { return !page_ || page_->settled(); }

    void enter(GameContext& ctx) override
    {
        text_ = std::make_unique<TextRenderer>(ctx.vfs, ctx.renderer);
        std::string error;
        const auto bank_data = ctx.vfs.load(kAnimBankEntry, &error);
        if (bank_data) anims_ = AnimBank::decode(*bank_data, &error);
        if (!anims_) TXRD2R_LOG_ERROR("animation bank: %s", error.c_str());
        help_bar_.load(ctx.vfs);
        fe_.text = text_.get();
        fe_.anims = anims_ ? &*anims_ : nullptr;
        fe_.help_bar = &help_bar_;
        fe_.config = ctx.config ? ctx.config : &own_config_;
        fe_.extras = ctx.extras;
        // frontend.md §3 (0x2119A0): the first visit opens page 1, the autoload of the system data, with no page
        // before it; later visits open the page the front end asked to come back to, the main menu so far.
        // PLACEHOLDER: the "where from" byte's other values (1-3: pages chosen from game state) aren't traced.
        if (!ctx.home_menu_visited) {
            ctx.home_menu_visited = true;
            switch_to(ctx, kSystemDataPage);
        } else {
            if (ctx.race && ctx.race->record) fe_.record = *ctx.race->record;
            if (ctx.race && (ctx.race->practice || ctx.race->versus || ctx.race->record)) ctx.race.reset(); // it leaves nothing for the Conquest
            if (!ctx.race && ctx.home_menu_return_page == kTestRunPage) fe_.custom = std::move(ctx.test_run.custom);
            ctx.test_run.custom.reset();
            if (ctx.race) settle_race(ctx, *ctx.race);
            if (ctx.race && tell_of_boss(ctx, *ctx.race)) return;
            const int back = ctx.home_menu_return_page;
            ctx.home_menu_return_page = -1;
            if (back < 0 || !switch_to(ctx, back)) switch_to(ctx, kMainMenuPage);
        }
    }

    void tick(GameContext& ctx) override
    {
        if (ctx.system_data) ctx.system_data->state().count_frame(); // 0x20B2E8
        if (!page_) return;
        page_->tick(ctx, fe_);
        if (page_->state_number() != state_) music_of_state(ctx);
        if (fe_.requested_page >= 0) {
            const int to = fe_.requested_page;
            fe_.requested_page = -1;
            // PLACEHOLDER (frontend.md §4.7 [?]): the original lets the front end's timer (40 frames when asked for)
            // and the page logic run before the switch; ours switches at once.
            if (to == kMoviePage) {
                // 0x20B2E0: page 53 hands over to MOVIE; the front end's +0x6C says where to come back.
                ctx.home_menu_return_page = fe_.return_page;
                ctx.movie_request = {static_cast<u8>(fe_.movie_after_page)};
                fe_.movie_after_page = -1;
                modes().request(ModeId::Movie);
            } else if (to == kCarRunPage) {
                // A race of the Conquest comes back to its entry sheet (§25.2), practice to GO PASS (§26.3), a test run to TEST RUN [I]
                // and one against a rival to the parking areas (parking.md §5)
                ctx.home_menu_return_page = !ctx.race ? kTestRunPage : ctx.race->back_page >= 0 ? ctx.race->back_page : ctx.race->practice ? kGoPassPage : ctx.race->driver >= 0 ? kParkingPage : kRaceEntryPage;
                ctx.test_run = ctx.race ? ctx.race->run : fe_.test_run;
                modes().request(ctx.race ? begin_race(ctx, *ctx.race) : ModeId::CarRun);
            } else if (!switch_to(ctx, to)) {
                TXRD2R_LOG_INFO("front end: page %d requested (not implemented yet)", to);
            }
        }
    }

    void draw(GameContext& ctx) override
    {
        if (page_) page_->draw(ctx, fe_);
    }

private:
    // music.md §3
    MenuMusic menu_music(GameContext& ctx)
    {
        if (!ctx.system_data) return {};
        if (!race_tables_) {
            std::string error;
            race_tables_ = RaceTables::load(ctx.vfs, &error);
            if (!race_tables_) TXRD2R_LOG_ERROR("menu music: %s", error.c_str());
        }
        return MenuMusic::of(ctx.system_data->state(), race_tables_ ? &*race_tables_ : nullptr);
    }
    void ask_for(GameContext& ctx, std::optional<int> track)
    {
        if (ctx.music && track) ctx.music->play(*track, *track == MenuMusic::kPrizeGet ? MenuMusic::kPrizeGetTimes : 0);
    }
    void music_of_state(GameContext& ctx)
    {
        state_ = page_->state_number();
        const int place = fe_.page == kTestRunPage ? fe_.previous_page : fe_.sponsors_from;
        ask_for(ctx, menu_music(ctx).in_state(fe_.page, fe_.previous_page, place, state_));
    }

    bool switch_to(GameContext& ctx, int page)
    {
        std::unique_ptr<FrontEndPage> next;
        if (page == kMainMenuPage) next = make_main_menu_page();
        else if (page == kOptionPage) next = make_option_page();
        else if (page == kSystemDataPage) next = make_system_data_page();
        else if (page == kNameEntryPage) next = make_name_entry_page();
        else if (page == kParkingPage) next = make_parking_page();
        else if (page == kSponsorPage) next = make_sponsor_page();
        else if (page == kMysteriousShopPage) next = make_mysterious_shop_page();
        else if (page == kRivalInfoPage) next = make_rival_info_page();
        else if (page == kRecordPage) next = make_record_challenge_page();
        else if (page == kRecordCarPage) next = make_record_car_page();
        else if (page == kRecordCoursePage) next = make_record_course_page();
        else if (page == kRecordExchangePage) next = make_record_exchange_page();
        else if (page == kRecordFactoryPage) next = make_record_factory_page();
        else if (page == kDollPage) next = make_doll_page();
        else if (page == kPlayerStatsPage) next = make_player_stats_page();
        else if (page == kSponsorInfoPage) next = make_sponsor_info_page();
        else if (page == kPrizeInfoPage) next = make_prize_info_page();
        else if (page == kConnectionPage) next = make_connection_page();
        else if (page == kNewsPage) next = make_news_page();
        else if (page == kBoardsPage) next = make_boards_page();
        else if (page == kMailPage) next = make_mail_page();
        else if (page == kConquestHubPage) next = make_conquest_hub_page();
        else if (page == kNightHubPage) next = make_night_hub_page();
        else if (page == kShopPage) next = make_shop_page();
        else if (page == kDressUpPage) next = make_dress_up_page();
        else if (page == kSponsorStickersPage) next = make_sponsor_stickers_page();
        else if (page == kBodyColourPage) next = make_body_colour_page();
        else if (page == kGaragePage) next = make_garage_page();
        else if (page == kPlayerCarPage) next = make_player_car_page();
        else if (page == kTuneUpPage) next = make_tune_up_page();
        else if (page == kPartsLibraryPage) next = make_parts_library_page();
        else if (page == kPartsShopPage) next = make_parts_shop_page();
        else if (page == kNumberPlatePage) next = make_number_plate_page();
        else if (page == kSettingsPage) next = make_settings_page();
        else if (page == kRomSettingsPage) next = make_rom_settings_page();
        else if (page == kGoPassPage) next = make_go_pass_page();
        else if (page == kRaceEntryPage) next = make_race_entry_page();
        else if (page == kTestRunPage) next = make_test_run_page();
        else if (page == kPracticePage) next = make_practice_page();
        else if (page == kCourseDataPage) next = make_course_data_page();
        else if (page == kNewCarDealerPage) next = make_car_dealer_page();
        else if (page == kTunedCarDealerPage) next = make_tuned_car_dealer_page();
        else if (page == kUsedCarDealerPage) next = make_used_car_dealer_page();
        else if (page == kVersusPage && ctx.extras) next = make_versus_page();
        else if (!placeholder_screens(page).empty()) next = std::make_unique<PlaceholderPage>(page);
        if (!next) return false;
        const bool result_plays = page == kVersusPage && ctx.music && (ctx.music->track() == RaceMusic::kWon || ctx.music->track() == RaceMusic::kLost);
        if (!result_plays) ask_for(ctx, menu_music(ctx).on_the_way(fe_.page, page, fe_.sponsors_from)); // that page ends it
        // 0x20E710: the requested page becomes the current one, the old one is where it was entered from.
        fe_.previous_page = fe_.page;
        fe_.page = page;
        page_ = std::move(next);
        page_->enter(ctx, fe_);
        music_of_state(ctx);
        return true;
    }

    FrontEnd fe_;
    std::unique_ptr<FrontEndPage> page_;
    int state_ = 0; // of the page, when the music was last asked for
    std::optional<RaceTables> race_tables_; // once they are needed
    std::unique_ptr<TextRenderer> text_;
    std::optional<AnimBank> anims_;
    HelpBar help_bar_;
    SystemConfig own_config_; // when the app gives none (tests)
};

} // namespace

int FrontEnd::tuning_page() const { return custom ? kRecordFactoryPage : kTuneUpPage; }

std::vector<u8> FrontEnd::tuned_record(const SaveState* save) const
{
    if (custom) return custom->record;
    return save ? save->driven_record() : std::vector<u8>{};
}

void FrontEnd::set_tuned_byte(SaveState& save, u32 offset, u8 value)
{
    if (!custom) save.set_driven_record_byte(offset, value);
    else if (offset < custom->record.size()) custom->record[offset] = value;
}

std::unique_ptr<FrontEndPage> make_main_menu_page() { return std::make_unique<MainMenuPage>(); }



std::unique_ptr<Mode> make_home_menu_mode() { return std::make_unique<HomeMenuMode>(); }

} // namespace txrd2r
