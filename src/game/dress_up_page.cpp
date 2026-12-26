// Page 8: DRESS UP SHOP (docs/specs/dress_up_shop.md): the shop's menu, and CUTTING SHEET TUNE, which puts decals on the
// bonnet and the body of the current car. STICKER TUNE and BODY COLOR CHANGE are pages 7 and 6.
#include "formats/car_db.hpp"
#include "game/car_panels.hpp"
#include "game/car_view.hpp"
#include "game/colour_sliders.hpp"
#include "game/decals.hpp"
#include "game/net_page.hpp"
#include "game/parts_motion.hpp"
#include "game/sponsors.hpp"
#include "menu/slide.hpp"

#include <algorithm>
#include <map>
#include <optional>

namespace txrd2r {

namespace {

// The screens, in the order they are drawn.
enum ScreenIndex : std::size_t {
    kBack, kColourMenu, kBar, kDecalMenu, kDeskBack, kTitles, kSetPlate, kKeys, kLists, kBonnetPanel, kBodyPanel, kBonnetSheet, kBodySheet,
    kStripMenu, kSetMenu, kMixer, kOnCar,
};
// The game's numbers; its 2 and 10 are never entered. From kFirstOfSets on the same as from kColour on, but for the sets.
enum State {
    kShop = 0, kDecals = 1, kColours = 3, kNoStickers = 4,
    kDesigns = 5, kSets = 6, kInspectSheet = 7, kInspectCar = 8,
    kColour = 9, kStrip = 11, kFinish = 12, kOnTheCar = 13, kStripLayer = 14, kStripAll = 15, kResetLayer = 16, kResetAll = 17, kKeep = 18, kCancel = 19,
    kSetStrip = 20, kSetMode = 21, kSetFinish = 22, kSetOnTheCar = 23, kSetStripAll = 24, kSetResetAll = 25, kSetKeep = 26, kSetCancel = 27,
};

constexpr u32 kSpecRowEntry = 19585;
constexpr int kNoDecalCar = 186; // the SHOP's CUTTING SHEET TUNE refuses it (0x2599F0)
constexpr int kTopLayer = kStickersPerSheet - 1, kDesignRows = 10;

// strings
constexpr u32 kShopNames = 3051, kShopHelp = 3054, kDecalNames = 3057, kDecalHelp = 3061, kStripNames = 3066, kStripHelp = 3070;
constexpr u32 kNormal = 3074, kLuster = 3075, kSetModeNames = 3078, kSetModeHelp = 3080, kCancelQuestion = 3082, kStripLayerQuestion = 3084;
constexpr u32 kFinishQuestion = 3088, kKeepQuestion = 3089, kCategoryNames = 3090, kSetName = 3116, kPlaceText = 3171, kNoSheet = 3172;
constexpr u32 kNoStickersMessage = 3175, kNoDecalsQuestion = 3193, kColourNames = 3205, kColourHelp = 3208, kColourSuffix = 3214;
constexpr u32 kColourPrice = 150;

// items
constexpr i32 kBarFrames = 15, kBarText = 11;
constexpr i32 kDecalFrames = 37, kColourFrames = 39, kColourPriceText = 36, kFourthColour = 35;
constexpr i32 kPlace = 0, kCategory = 1, kCategoryMark = 6, kPlaceGroup = 7, kPlacePlate = 8;
constexpr i32 kListText = 4, kListMark = 15, kListFrames = 49, kFirstLayer = 51, kSideArrows = 57, kListArrows = 58, kLayers = 61, kLayersPlate = 62;
constexpr i32 kPanelMark = 7, kPanelLabel = 8, kSheetMark = 3;
constexpr i32 kStripFrames = 38, kThirdStrip = 34, kFourthStrip = 35, kSetFrames = 25, kSetHelpText = 18, kSetPlatePart = 19;
constexpr i32 kPictureProperty = 0, kPalette = 23;
constexpr std::size_t kArrowSlot = 3, kOutSlot = 6, kFlashSlot = 7, kNameSlot = 8;
constexpr float kDim = 0.3f;

class DressUpPage final : public NetPage {
public:
    DressUpPage() : NetPage({19560, 19658, 19304, 19305, 19306, 19311, 19308, 19307, 19309, 19310, 19315, 19316, 19313, 19312, 19314, 19317}, 19656) {}

private:
    int home() const override { return kShopPage; }
    bool timed(int) const override { return true; }

    // Which list the state works with: the designs, the sets, or everything there is (0x263BC0).
    static int kind_of(int state) { return state < kColour ? state : state < kSetStrip ? static_cast<int>(kDesigns) : static_cast<int>(kSets); }
    int kind() const { return kind_of(state_); }
    static bool at_desk(int state) { return state >= kDesigns && state != kInspectCar && !on_car(state); }
    static bool on_car(int state) { return state == kInspectCar || state == kOnTheCar || state == kSetOnTheCar || state == kKeep || state == kSetKeep; }
    static bool is_question(int state) { return (state >= kStripLayer && state <= kCancel) || state >= kSetStripAll; }
    static bool is_finish(int state) { return state == kFinish || state == kSetFinish; }
    static bool is_strip(int state) { return state == kStrip || state == kSetStrip; }

    bool begin(GameContext& ctx, std::string* error) override
    {
        vfs_ = &ctx.vfs;
        pad_ = &ctx.pad;
        cars_ = CarDatabase::load(ctx.vfs, error);
        auto row = ScreenView::load(ctx.vfs, kSpecRowEntry, error);
        record_ = save_->driven_record();
        if (!ctx.exe) *error = "no program to read the decal sets from";
        auto sets = ctx.exe ? DecalSets::load(*ctx.exe, error) : std::nullopt;
        if (!cars_ || !row || !sets || record_.size() < kDecalsOfRecord + kDecalBytes) return false;
        spec_row_ = std::move(*row);
        sets_ = std::move(*sets);
        car_ = SaveState::record_car(record_).car;
        const CarSpec* spec = cars_->car(car_);
        if (!spec) return false;
        maker_ = spec->maker;
        bar_frames_.attach(&view(kBar), kBarFrames);
        decal_frames_.attach(&view(kDecalMenu), kDecalFrames);
        colour_frames_.attach(&view(kColourMenu), kColourFrames);
        strip_frames_.attach(&view(kStripMenu), kStripFrames);
        set_frames_.attach(&view(kSetMenu), kSetFrames);
        list_frames_.attach(&view(kLists), kListFrames);
        for (FrameCursor* f : {&bar_frames_, &decal_frames_, &colour_frames_, &strip_frames_, &set_frames_, &list_frames_}) f->deactivate(); // no list has its cursor yet
        sliders_.attach(&view(kMixer));
        layers_.screen = &view(kLists), layers_.forward = anim(0x1A), layers_.back = anim(0x1B);
        if (fe_->previous_page == kSponsorStickersPage) shop_row_ = 1;
        if (fe_->previous_page == kBodyColourPage) {
            shop_row_ = 2;
            state_ = kColours;
        } else {
            fe_->colour_row = 0;
        }
        return true;
    }

    // ---- the screens of a state

    std::size_t panel(int side) const { return static_cast<std::size_t>((kind() == kInspectSheet ? kBonnetSheet : kBonnetPanel) + side); }
    void show_screens()
    {
        for (std::size_t s = kBack; s <= kOnCar; ++s) {
            bool on = false;
            if (state_ == kShop || state_ == kNoStickers) on = s == kBack || s == kBar;
            else if (state_ == kDecals) on = s == kBack || s == kBar || s == kDecalMenu;
            else if (state_ == kColours) on = s == kBack || s == kBar || s == kColourMenu;
            else if (on_car(state_)) on = s == kOnCar;
            else on = s == kDeskBack || s == kTitles || s == kLists || s == panel(side_) || (s == kSetPlate && kind() == kSets) || (s == kKeys && keys_shown()) ||
                      (s == kStripMenu && strip_shown()) || (s == kSetMenu && state_ == kSetMode) || (s == kMixer && state_ == kColour);
            if (on) appear(s);
            else vanish(s);
        }
    }
    bool strip_shown() const { return is_strip(state_) || (state_ >= kStripLayer && state_ <= kResetAll) || state_ == kSetStripAll || state_ == kSetResetAll; }
    bool keys_shown() const { return kind() != kInspectSheet && !strip_shown() && state_ != kSetMode && state_ != kColour; }

    void open(int from) override
    {
        show_screens();
        fading_ = from == kDecals && at_desk(state_);
        switch (state_) {
        case kShop:
            if (from < 0) {
                bring(kBack, 0x2A0);
                view(kBack).play(2, anim(0x2A1), true);
                run(kBar, 6, 0x2A5);
            }
            if (from != kNoStickers) run(kBar, 5, 0x2A4);
            bar_frames_.restart(shop_row_, pulse());
            break;
        case kNoStickers: message_.open(fe_->anims); break;
        case kDecals:
            if (from == kShop) bring(kDecalMenu, 0x10);
            else appear(kDecalMenu, 0x10);
            decal_frames_.restart(decal_row_, pulse());
            break;
        case kColours:
            if (from < 0) {
                appear(kBack, 0x2A0);
                view(kBack).play(2, anim(0x2A1), true);
                appear(kBar, 0x2A6);
            }
            bring(kColourMenu, 0x1BA);
            colour_frames_.restart(fe_->colour_row, pulse());
            break;
        case kDesigns:
        case kSets:
        case kInspectSheet: open_desk(from); break;
        case kInspectCar:
        case kOnTheCar:
        case kSetOnTheCar:
            if (from != kKeep && from != kSetKeep) {
                record_ = save_->driven_record();
                car_view_.start_view(CarView::View::Arrival);
                bring(kOnCar, 0x30);
            }
            show(kOnCar, 1, state_ != kInspectCar);
            break;
        case kColour:
            bring(kMixer, 0x2A);
            open_mixer();
            break;
        case kStrip:
        case kSetStrip:
            if (from == kDesigns || from == kSets) bring(kStripMenu, 0x28);
            show(kStripMenu, kThirdStrip, state_ == kStrip);
            show(kStripMenu, kFourthStrip, state_ == kStrip);
            if (from == kDesigns || from == kSets || !strip_enabled(strip_row_))
                for (strip_row_ = 0; !strip_enabled(strip_row_);) ++strip_row_;
            strip_frames_.restart(strip_row_, pulse());
            break;
        case kSetMode:
            bring(kSetMenu, 0x26);
            kept_side_ = side();
            set_row_ = 0;
            set_frames_.restart(set_row_, pulse());
            lay_set();
            break;
        case kFinish:
        case kSetFinish:
            kept_luster_ = luster_row_;
            question_.open(fe_->anims, static_cast<int>(kNormal), static_cast<int>(kLuster));
            if (!luster_allowed(working_)) question_.dim_no();
            break;
        default: // the questions
            answer_ = kNo;
            question_.open(fe_->anims);
            break;
        }
    }
    void open_desk(int from)
    {
        const bool sheets = state_ == kInspectSheet;
        if (from == kDecals) {
            start_work();
            bring(kDeskBack, 0x12);
            view(kDeskBack).play(2, anim(0x13), true);
            bring(kTitles, 0x14);
            view(kTitles).finish(anim(0x16));
            bring(kLists, 0x17);
            view(kLists).play(2, anim(0x1C), true);
            view(kLists).play(kArrowSlot, anim(kArrowPulse), true, view(kLists).item_by_id(kListArrows));
            if (state_ == kSets) bring(kSetPlate, 0x25);
            bring(panel(side_), sheets ? 0x2C : 0x1F);
        }
        if (!sheets && (from == kDecals || is_strip(from) || from == kSetMode || from == kColour)) bring(kKeys, 0x1D);
        list_frames_.restart(row_, anim(585));
        for (const i32 item : {kPlaceGroup, kPlacePlate}) show(kTitles, item, state_ != kSets);
        show(kLists, kLayers, state_ == kDesigns);
        show(kLists, kLayersPlate, state_ == kDesigns);
    }

    void close(int to) override
    {
        fading_ = to == kDecals && at_desk(state_);
        switch (state_) {
        case kShop:
            bar_frames_.deactivate();
            if (to >= 0 ? to != kNoStickers : for_stickers_) run(kBar, 5, 0x2A6);
            break;
        case kDecals:
            decal_frames_.deactivate();
            if (to == kShop) take(kDecalMenu, 0x11);
            break;
        case kColours:
            colour_frames_.deactivate();
            if (to == kShop) take(kColourMenu, 0x1BB);
            break;
        case kDesigns:
        case kSets:
            if (is_strip(to) || to == kColour || to == kSetMode) take(kKeys, 0x1E);
            if (to == kColour || to == kSetMode) list_frames_.deactivate();
            break;
        case kColour:
            sliders_.close();
            take(kMixer, 0x2B);
            break;
        case kStrip:
        case kSetStrip:
            strip_frames_.deactivate();
            if (to == kDesigns || to == kSets) take(kStripMenu, 0x29);
            break;
        case kSetMode:
            set_frames_.deactivate();
            take(kSetMenu, 0x27);
            break;
        default: break;
        }
    }

    // ---- the decals being worked on

    DecalSide& side() { return working_[static_cast<std::size_t>(side_)]; }
    const DecalSide& side() const { return working_[static_cast<std::size_t>(side_)]; }
    CarSticker& layer() { return side().layer[static_cast<std::size_t>(layer_)]; }
    bool any_decal() const { return working_[0].any() || working_[1].any(); }

    void start_work() // 0x258F40, 0x258DF0, 0x258CD0
    {
        record_ = save_->driven_record();
        original_ = working_ = read_decals(record_);
        for (auto& s : categories_) s.fill(0);
        places_ = {};
        side_ = 0;
        set_ = {};
        row_ = 0;
        luster_row_ = any_decal() && (working_[0].luster & 1) != 0 ? 1 : 0;
        if (state_ == kInspectSheet) {
            layer_ = kTopLayer;
            choose_category(0);
        } else {
            go_to_layer(0);
        }
        layers_.place(layer_);
    }

    // Another layer: what it wears, or its category as it was left. (0x265030)
    void go_to_layer(int n)
    {
        layer_ = n;
        const CarSticker& s = layer();
        int category = categories_[static_cast<std::size_t>(side_)][static_cast<std::size_t>(n)];
        if (s.design >= 0) category = decal_category(side_, s.design);
        list_category(n != kTopLayer && category >= kLowerLayerCategories ? 0 : category);
        design_ = s.design;
        settle_row();
    }
    void list_category(int category)
    {
        category_ = category;
        designs_ = decals_to_choose(side_, category, state_ == kInspectSheet ? -1 : maker_, *save_);
        categories_[static_cast<std::size_t>(side_)][static_cast<std::size_t>(layer_)] = category;
    }
    void choose_category(int category) // 0x264F30
    {
        list_category(category);
        design_ = kind() == kDesigns || designs_.empty() ? -1 : designs_.front();
        settle_row();
    }

    // The list: the designs and NO SHEET after them, or the sets. It goes round.
    int count() const { return kind() == kSets ? sets_->count(side_) : static_cast<int>(designs_.size()) + (kind() == kDesigns ? 1 : 0); }
    int cursor() const
    {
        if (kind() == kSets) return set_[static_cast<std::size_t>(side_)];
        return static_cast<int>(std::find(designs_.begin(), designs_.end(), design_) - designs_.begin());
    }
    void settle_row() // after a jump
    {
        rows_.stop();
        if (count() <= kDesignRows) row_ = cursor();
        list_frames_.restart(row_, anim(585));
    }
    void step_list(int by)
    {
        const int n = count();
        if (n < 2) return play_menu_sound(kMenuSoundRefused);
        play_menu_sound(kMenuSoundCursor);
        const int to = (cursor() + by + n) % n;
        if (kind() == kSets) set_[static_cast<std::size_t>(side_)] = to;
        else design_ = to < static_cast<int>(designs_.size()) ? designs_[static_cast<std::size_t>(to)] : -1;
        if (n <= kDesignRows) row_ = to;
        else if (row_ == (by > 0 ? kDesignRows - 1 : 0)) rows_.start(view(kLists), anim(by > 0 ? 0x18 : 0x19), by);
        else row_ += by;
        list_frames_.set(row_, anim(585));
    }

    // Bonnet or body: the old one's panel goes, then the other comes. (0x25D100, 0x265310)
    void go_to_side(int to)
    {
        if (to == side_) return;
        play_menu_sound(kMenuSoundCursor);
        next_side_ = to;
        const std::size_t old = panel(side_);
        run(old, kOutSlot, old == kBonnetPanel ? 0x20 : old == kBodyPanel ? 0x23 : old == kBonnetSheet ? 0x2D : 0x2F);
        view(kTitles).play(kNameSlot, anim(to == 1 ? 0x15 : 0x16), false);
    }
    void move_side()
    {
        if (next_side_ == side_ || view(panel(side_)).playing(kOutSlot)) return;
        vanish(panel(side_));
        places_[static_cast<std::size_t>(side_)] = {layer_, category_, design_};
        side_ = next_side_;
        const Place& p = places_[static_cast<std::size_t>(side_)];
        if (kind() == kInspectSheet) {
            list_category(p.category);
            design_ = p.design >= 0 ? p.design : designs_.empty() ? -1 : designs_.front();
            settle_row();
        } else if (kind() == kSets) {
            settle_row();
        } else {
            go_to_layer(p.layer);
            layers_.place(layer_);
        }
        const std::size_t now = panel(side_);
        run(now, 5, now == kBonnetPanel ? 0x1F : now == kBodyPanel ? 0x22 : now == kBonnetSheet ? 0x2C : 0x2E);
    }
    bool side_moving() const { return next_side_ != side_ || (at_desk(state_) && const_cast<DressUpPage*>(this)->view(panel(side_)).playing(5)); }
    void flash() { run(panel(side_), kFlashSlot, side_ == 0 ? 0x21 : 0x24); }

    Hsv8 own_colour(int design)
    {
        const std::pair<int, int> key{side_, design};
        if (const auto it = own_.find(key); it != own_.end()) return it->second;
        const auto c = sticker_own_colour(*vfs_, side_ == 0 ? StickerSheet::Bonnet : StickerSheet::Body, design, nullptr);
        return own_[key] = c.value_or(Hsv8{});
    }
    // A design as it goes on: one whose colour can change gets it written out.
    CarSticker fresh(int design)
    {
        CarSticker s;
        if (design < 0) return s;
        s.design = design;
        if (decal_recolours(side_, design)) {
            const Hsv8 c = own_colour(design);
            s.hue = c.hue, s.saturation = c.saturation, s.value = c.value;
        }
        return s;
    }

    void put_set(bool clear) // the set's empty layers too (0x264080)
    {
        const auto& set = sets_->designs(side_, set_[static_cast<std::size_t>(side_)]);
        for (std::size_t i = 0; i < set.size(); ++i)
            if (set[i] >= 0 || clear) side().layer[i] = fresh(set[i]);
    }
    void lay_set() // OVERWRITE or REATTACH, shown at once
    {
        side() = kept_side_;
        put_set(set_row_ == 1);
    }

    void open_mixer()
    {
        kept_layer_ = layer();
        const Hsv8 own = own_colour(design_);
        const bool same = kept_layer_.design == design_ && kept_layer_.hue < kStickerOwnColours;
        sliders_.open(same ? Hsv8{kept_layer_.hue, kept_layer_.saturation, kept_layer_.value} : own, anim(ColourSliders::kFramePulse), pulse());
        mix();
    }
    void mix()
    {
        const Hsv8& c = sliders_.colour;
        layer() = {design_, c.hue, c.saturation, c.value};
    }

    void write()
    {
        write_decals(working_, record_);
        for (u32 i = kDecalsOfRecord; i < kDecalsOfRecord + kDecalBytes; ++i) save_->set_driven_record_byte(i, record_[i]);
    }
    void set_luster(bool on)
    {
        for (DecalSide& s : working_) s.luster = on ? 0x1F : 0;
    }

    // ---- the pad

    bool sliding() const override { return side_moving() || layers_.moving(); }
    void handle(MenuCode code) override
    {
        const int across = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        const int down = code == MenuCode::Up ? -1 : code == MenuCode::Down ? 1 : 0;
        if (code == MenuCode::Confirm) return confirm();
        if (code == MenuCode::Back) return back();
        if (is_question(state_) || is_finish(state_)) {
            if (down != 0) answer(down < 0 ? kYes : kNo);
            return;
        }
        switch (state_) {
        case kShop:
            if (across != 0) step(shop_row_, 3, across, bar_frames_);
            break;
        case kDecals:
            if (down != 0) step(decal_row_, 4, down, decal_frames_);
            break;
        case kColours:
            if (down != 0) step(fe_->colour_row, 3, down, colour_frames_);
            break;
        case kStrip:
        case kSetStrip:
            if (down != 0) step(strip_row_, state_ == kStrip ? 4 : 2, down, strip_frames_);
            break;
        case kSetMode:
            if (down == 0) break;
            step(set_row_, 2, down, set_frames_);
            lay_set();
            break;
        case kColour:
            if (down != 0) {
                play_menu_sound(kMenuSoundCursor);
                sliders_.step_row(down);
            } else if (across != 0 && sliders_.row() != ColourSliders::kResetRow) {
                play_menu_sound(sliders_.step(across) ? kMenuSoundCursor : kMenuSoundRefused);
                mix();
            }
            break;
        case kDesigns:
        case kSets:
        case kInspectSheet: at_the_desk(code, across, down); break;
        default: break;
        }
    }
    void step(int& row, int rows, int by, FrameCursor& frames)
    {
        play_menu_sound(kMenuSoundCursor);
        row = (row + by + rows) % rows;
        frames.set(row, pulse());
    }
    void at_the_desk(MenuCode code, int across, int down)
    {
        if (down != 0) return step_list(down);
        if (code == MenuCode::L2 || code == MenuCode::R2) return go_to_side(code == MenuCode::L2 ? 0 : 1);
        if (state_ != kSets && (code == MenuCode::L1 || code == MenuCode::R1)) {
            const int n = layer_ == kTopLayer ? kDecalCategories : kLowerLayerCategories;
            play_menu_sound(kMenuSoundCursor);
            return choose_category((category_ + (code == MenuCode::L1 ? n - 1 : 1)) % n);
        }
        if (state_ == kDesigns && across != 0) {
            play_menu_sound(kMenuSoundCursor);
            rows_.stop(); // the strip of layers moves in the same slot
            go_to_layer((layer_ + across + kStickersPerSheet) % kStickersPerSheet);
            layers_.go(layer_, across);
        } else if (state_ != kInspectSheet && code == MenuCode::Select) {
            play_menu_sound(kMenuSoundConfirm);
            go(state_ == kDesigns ? kStrip : kSetStrip);
        } else if (state_ != kInspectSheet && code == MenuCode::Start) {
            play_menu_sound(kMenuSoundConfirm);
            finish();
        }
    }
    void answer(int to)
    {
        play_menu_sound(to == now_answer() ? kMenuSoundRefused : kMenuSoundCursor);
        (is_finish(state_) ? luster_row_ : answer_) = to;
        if (is_finish(state_)) answer_ = to;
    }
    int now_answer() const { return is_finish(state_) ? luster_row_ : answer_; }

    void finish() // 0x2590A0
    {
        const bool sets = state_ == kSets;
        if (any_decal()) {
            if (!luster_allowed(working_)) luster_row_ = 0;
            answer_ = luster_row_;
            return go(sets ? kSetFinish : kFinish);
        }
        set_luster(false);
        write();
        go(sets ? kSetOnTheCar : kOnTheCar);
    }

    bool strip_enabled(int row) const
    {
        if (state_ == kSetStrip || row >= 2) return true;
        return row == 1 ? side().any() : side().layer[static_cast<std::size_t>(layer_)].design >= 0;
    }

    void confirm() // 0x2599F0
    {
        const bool refused = (state_ == kShop && shop_row_ == 0 && car_ == kNoDecalCar) || (is_strip(state_) && !strip_enabled(strip_row_)) ||
                             (is_finish(state_) && luster_row_ == 1 && !luster_allowed(working_)) || (state_ == kInspectSheet && count() == 0);
        play_menu_sound(refused ? kMenuSoundRefused : kMenuSoundConfirm);
        if (refused) return;
        switch (state_) {
        case kShop:
            if (shop_row_ == 0) return go(kDecals);
            if (shop_row_ == 2) return go(kColours);
            if (SponsorBook(*save_).contracts().empty()) return go(kNoStickers);
            for_stickers_ = true;
            return leave(kSponsorStickersPage);
        case kDecals: return go(kDesigns + decal_row_);
        case kColours: return leave(kBodyColourPage);
        case kNoStickers: return go(kShop);
        case kDesigns:
            if (decal_recolours(side_, design_)) {
                flash();
                return go(kColour);
            }
            layer() = fresh(design_);
            return flash();
        case kSets:
            if (side().any()) return go(kSetMode);
            put_set(true);
            return flash();
        case kInspectSheet:
        case kInspectCar: return go(kDecals);
        case kColour:
            if (sliders_.row() != ColourSliders::kResetRow) return go(kDesigns);
            sliders_.colour = own_colour(design_);
            return mix();
        case kStrip: return go(kStripLayer + strip_row_);
        case kSetStrip: return go(kSetStripAll + strip_row_);
        case kSetMode:
            flash();
            return go(kSets);
        case kFinish:
        case kSetFinish:
            set_luster(luster_row_ == 1);
            write();
            return go(state_ == kFinish ? kOnTheCar : kSetOnTheCar);
        case kOnTheCar: return go(kKeep);
        case kSetOnTheCar: return go(kSetKeep);
        default: break;
        }
        // the questions
        const bool yes = answer_ == kYes;
        switch (state_) {
        case kStripLayer:
            if (yes) layer() = {};
            break;
        case kStripAll:
        case kSetStripAll:
            if (yes) side().layer.fill({});
            break;
        case kResetLayer:
            if (yes) layer() = original_[static_cast<std::size_t>(side_)].layer[static_cast<std::size_t>(layer_)];
            break;
        case kResetAll:
        case kSetResetAll:
            if (yes) side() = original_[static_cast<std::size_t>(side_)];
            break;
        case kKeep:
        case kSetKeep: return go(yes ? static_cast<int>(kDecals) : kind());
        default: // the cancelling
            if (!yes) return go(kind());
            if (!(working_ == original_)) {
                working_ = original_;
                write();
            }
            return go(kDecals);
        }
        go(kind() == kDesigns ? kStrip : kSetStrip);
    }
    void back() // 0x259720
    {
        play_menu_sound(kMenuSoundBack);
        if (is_question(state_)) {
            answer_ = kNo;
            return;
        }
        switch (state_) {
        case kShop: return leave(kShopPage);
        case kDecals:
        case kColours:
        case kNoStickers: return go(kShop);
        case kDesigns: return go(kCancel);
        case kSets: return go(kSetCancel);
        case kInspectSheet:
        case kInspectCar: return go(kDecals);
        case kColour: layer() = kept_layer_; break;
        case kSetMode: side() = kept_side_; break;
        case kFinish:
        case kSetFinish: luster_row_ = kept_luster_; break;
        default: break;
        }
        go(kind());
    }

    // ---- once a frame

    void move() override
    {
        for (FrameCursor* f : {&bar_frames_, &decal_frames_, &colour_frames_, &strip_frames_, &set_frames_, &list_frames_}) f->advance();
        sliders_.advance();
        layers_.advance();
        rows_.advance();
        view(kTitles).advance(kNameSlot);
        if (at_desk(state_)) move_side();
        if (!on_car(state_)) return;
        if (steady() && !is_question(state_)) {
            const auto held = [&](u16 button) { return pad_->down(button) ? 1 : 0; };
            const auto pushed = [](u8 stick) { return stick < 128 - MenuCodeReader::kStickThreshold ? -1 : stick > 128 + MenuCodeReader::kStickThreshold ? 1 : 0; };
            car_view_.look_around(std::clamp(held(kPadRight) - held(kPadLeft) + pushed(pad_->lx), -1, 1), std::clamp(held(kPadDown) - held(kPadUp) + pushed(pad_->ly), -1, 1));
        }
        car_view_.turn();
    }

    bool lists_shown() const { return at_desk(state_) && !(fading_ && !steady()); }

    void fill(const TextBank& bank) override
    {
        const auto text = [&bank](u32 id) { return bank.string(id); };
        put(kBar, kBarText, text(kShopNames + static_cast<u32>(shop_row_)));
        for (i32 i = 0; i < 4; ++i) put(kDecalMenu, i, text(kDecalNames + static_cast<u32>(i)));
        for (i32 i = 0; i < 3; ++i) {
            std::vector<u16> name = text(kColourNames + static_cast<u32>(i));
            for (const u32 part : {kBlank, kColourSuffix}) {
                const std::vector<u16> more = text(part);
                name.insert(name.end(), more.begin(), more.end());
            }
            put(kColourMenu, i, std::move(name));
        }
        put(kColourMenu, kColourPriceText, cp_text(bank, kColourPrice, 0, 4));
        show(kColourMenu, kFourthColour, false);
        if (!at_desk(state_)) return;
        fill_lists(bank);
        fill_panel();
        sliders_.fill(bank);
        for (i32 i = 0; i < 4; ++i) {
            const u32 id = kind() == kDesigns ? kStripNames + static_cast<u32>(i) : i == 0 ? kStripNames + 1 : i == 1 ? kStripNames + 3 : kBlank;
            put(kStripMenu, i, text(id));
            view(kStripMenu).set_property(view(kStripMenu).item_by_id(i), kOpacity, !strip_shown() || strip_enabled_here(i) ? 1.0f : kDim);
        }
        for (i32 i = 0; i < 2; ++i) put(kSetMenu, i, text(kSetModeNames + static_cast<u32>(i)));
        put(kSetMenu, kSetHelpText, text(kSetModeHelp + static_cast<u32>(set_row_)));
        set(kSetMenu, kSetPlatePart, kPalette, 1);
    }
    bool strip_enabled_here(int row) const { return kind() == kSets || row >= 2 || (row == 1 ? side().any() : side().layer[static_cast<std::size_t>(layer_)].design >= 0); }

    void fill_lists(const TextBank& bank)
    {
        const bool shown = lists_shown(), sets = kind() == kSets, sheets = kind() == kInspectSheet;
        const int n = count(), top = cursor() - row_;
        put(kTitles, kPlace, format_text(bank.string(kPlaceText), {TextArg::num(std::min(cursor() + 1, n)), TextArg::num(n)}));
        put(kTitles, kCategory, bank.string(kCategoryNames + static_cast<u32>(category_)));
        for (i32 r = 0; r <= kDesignRows; ++r) {
            int i = rows_.entry(top, r, kDesignRows);
            const bool there = shown && n > 0 && (n > kDesignRows ? r < kDesignRows || rows_.active() : r < n);
            i = n > 0 ? ((i % n) + n) % n : 0;
            const int design = there && !sets && i < static_cast<int>(designs_.size()) ? designs_[static_cast<std::size_t>(i)] : -1;
            std::vector<u16> name;
            if (there) name = sets ? format_text(bank.string(kSetName), {TextArg::num(i + 1)}) : design < 0 ? bank.string(kNoSheet) : decal_name(bank, side_, design);
            put(kLists, kListText + r, std::move(name));
            show(kLists, kListMark + r, design >= 0 && (sheets ? on_the_car([&](const CarSticker& s) { return s.design == design; }) : layer().design == design));
        }
        show(kTitles, kCategoryMark, shown && !sets &&
             (sheets ? on_the_car([&](const CarSticker& s) { return s.design >= 0 && decal_category(side_, s.design) == category_; })
                     : layer().design >= 0 && decal_category(side_, layer().design) == category_));
        show(kLists, kSideArrows, kind() == kDesigns && steady());
        show(kLists, kListArrows, n > kDesignRows && steady());
        for (int i = 0; i <= kStickersPerSheet; ++i) {
            const bool from_left = i == kStickersPerSheet && layers_.moving() && !layers_.moving_forward();
            set(kLists, kFirstLayer + i, kPictureProperty, (layers_.shown + (from_left ? kTopLayer : i)) % kStickersPerSheet);
        }
    }
    template <typename F>
    bool on_the_car(F&& f) const // of the side, as the car came
    {
        const auto& l = original_[static_cast<std::size_t>(side_)].layer;
        return std::any_of(l.begin(), l.end(), f);
    }

    void fill_panel()
    {
        const std::size_t p = panel(side_);
        if (kind() == kInspectSheet) return show(p, kSheetMark, decal_marked(side_, design_));
        bool marked = decal_marked(side_, design_);
        if (kind() == kSets) {
            const auto& set = sets_->designs(side_, set_[static_cast<std::size_t>(side_)]);
            marked = std::any_of(set.begin(), set.end(), [&](int d) { return decal_marked(side_, d); });
        }
        show(p, kPanelMark, marked);
        show(p, kPanelLabel, kind() == kDesigns);
        set(p, kPanelLabel, kPictureProperty, decal_recolours(side_, design_) ? 2 : 3);
    }

    // The sheet itself: what the cursor is on, and beside or under it what the car wears. (0x25CC10)
    std::size_t behind() const override { return on_car(state_) ? kOnCar : at_desk(state_) ? static_cast<std::size_t>(kBodySheet) : static_cast<std::size_t>(kDecalMenu); }
    void draw_behind(GameContext& ctx) override
    {
        if (on_car(state_)) {
            const SaveState::GarageCar g = SaveState::record_car(record_);
            car_view_.show(ctx, *cars_, g.car, g.colour, car_tuning(record_));
            car_view_.draw(ctx, 0, 0, 640, 448);
            view(kOnCar).draw_layers(ctx.renderer, 0, 14, fe_->text); // the hints are before the car, the backdrop (15) behind it
        } else if (at_desk(state_)) {
            if (lists_shown() && !side_moving()) draw_sheets(ctx);
        } else if (const TextBank* bank = fe_->text ? fe_->text->bank() : nullptr) {
            draw_car_spec_row(*spec_row_, *cars_->car(car_), car_, *bank, ctx.renderer, fe_->text, record_);
        }
    }
    void draw_sheets(GameContext& ctx)
    {
        std::array<CarSticker, kStickersPerSheet> chosen{};
        if (kind() == kSets) {
            const auto& set = sets_->designs(side_, set_[static_cast<std::size_t>(side_)]);
            for (std::size_t i = 0; i < set.size(); ++i) chosen[i].design = set[i];
        } else {
            chosen[0].design = design_;
            if (state_ == kColour) chosen[0] = layer();
        }
        const bool bonnet = side_ == 0;
        if (kind() == kInspectSheet) return draw_sheet(ctx, 0, chosen, bonnet ? 320.0f : 232.0f, bonnet ? 120.0f : 168.0f);
        draw_sheet(ctx, 0, chosen, bonnet ? 224.0f : 232.0f, 120.0f);
        draw_sheet(ctx, 1, side().layer, bonnet ? 424.0f : 232.0f, bonnet ? 120.0f : 232.0f);
    }
    void draw_sheet(GameContext& ctx, std::size_t n, const std::array<CarSticker, kStickersPerSheet>& layers, float x, float y)
    {
        struct Size {
            u32 width, height, from, rows;
            float w, h;
        };
        static constexpr Size kSizes[2] = {{256, 256, 0, 256, 192, 192}, {512, 256, 128, 128, 384, 96}}; // the body's upper half is the other side's
        const Size& z = kSizes[side_];
        Sheet& s = sheets_[n];
        const std::string key = std::string("decal-sheet-") + (n == 0 ? "a-" : "b-") + (side_ == 0 ? "bonnet" : "body");
        Texture* t = ctx.renderer.streaming_texture(key, z.width, z.rows);
        if (!t) return;
        if (s.side != side_ || s.layers != layers) {
            s.side = side_, s.layers = layers;
            const auto picture = compose_sticker_sheet(ctx.vfs, side_ == 0 ? StickerSheet::Bonnet : StickerSheet::Body, layers.data(), false, 0, z.width, z.height, nullptr);
            s.empty = !picture;
            if (picture) ctx.renderer.update_streaming_texture(*t, ByteSpan(picture->rgba).subspan(std::size_t{4} * z.width * z.from, std::size_t{4} * z.width * z.rows));
        }
        if (!s.empty) ctx.renderer.draw_scaled(*t, x, y, z.w, z.h);
    }

    bool with_header() const override { return !at_desk(state_); }
    bool with_help() const override { return !at_desk(state_) || kind() == kInspectSheet || strip_shown(); }
    std::vector<u16> words(const TextBank& bank) const override
    {
        const auto layer_text = [&](u32 id) { return format_text(bank.string(id), {TextArg::num(layer_ + 1)}); };
        switch (state_) {
        case kStripLayer: return layer_text(kStripLayerQuestion);
        case kResetLayer: return layer_text(kStripLayerQuestion + 2);
        case kStripAll:
        case kSetStripAll: return bank.string(kStripLayerQuestion + 1);
        case kResetAll:
        case kSetResetAll: return bank.string(kStripLayerQuestion + 3);
        case kFinish:
        case kSetFinish: return bank.string(kFinishQuestion);
        case kKeep:
        case kSetKeep: return bank.string(any_decal() ? kKeepQuestion : kNoDecalsQuestion);
        case kCancel:
        case kSetCancel: return bank.string(kCancelQuestion);
        default: return bank.string(kNoStickersMessage);
        }
    }
    std::vector<u16> help(const TextBank& bank) const override
    {
        switch (state_) {
        case kShop: return bank.string(kShopHelp + static_cast<u32>(shop_row_));
        case kDecals: return bank.string(kDecalHelp + static_cast<u32>(decal_row_));
        case kColours: return bank.string(kColourHelp + static_cast<u32>(fe_->colour_row));
        case kStrip: return bank.string(kStripHelp + static_cast<u32>(strip_row_));
        case kSetStrip: return bank.string(kStripHelp + 1 + 2 * static_cast<u32>(strip_row_));
        default: return bank.string(kBlank);
        }
    }
    u32 hints() const override { return kQuestionHints; }

    const Anim* pulse() const { return anim(FrameCursor::kPulseAnim); }

    struct Place { // where a side was left
        int layer = 0, category = 0, design = -1;
    };
    struct Sheet {
        int side = -1;
        bool empty = true;
        std::array<CarSticker, kStickersPerSheet> layers{};
    };

    const Vfs* vfs_ = nullptr;
    const PadState* pad_ = nullptr;
    std::optional<CarDatabase> cars_;
    std::optional<ScreenView> spec_row_;
    std::optional<DecalSets> sets_;
    std::vector<u8> record_; // the car's
    int car_ = -1, maker_ = -1;

    int shop_row_ = 0, decal_row_ = 0, strip_row_ = 0, set_row_ = 0;
    int luster_row_ = 0, kept_luster_ = 0; // NORMAL, LUSTER
    bool for_stickers_ = false;            // the page is left for STICKER TUNE
    bool fading_ = false;                  // the desk comes or goes: nothing on it yet
    CarDecals original_, working_;
    DecalSide kept_side_;    // under a set that is tried on
    CarSticker kept_layer_;  // under the colour being mixed
    int side_ = 0, next_side_ = 0, layer_ = 0, category_ = 0, design_ = -1;
    std::array<int, 2> set_{};
    std::array<std::array<int, kStickersPerSheet>, 2> categories_{}; // each layer's, as it was left
    std::array<Place, 2> places_{};
    std::vector<int> designs_; // of the category
    int row_ = 0;              // the cursor's on the screen
    std::map<std::pair<int, int>, Hsv8> own_;
    std::array<Sheet, 2> sheets_;

    FrameCursor bar_frames_, decal_frames_, colour_frames_, strip_frames_, set_frames_, list_frames_;
    ColourSliders sliders_;
    Slide layers_;
    RowSlide rows_;
    CarView car_view_{"decals", kDressUpStudioEntry};
};

} // namespace

std::unique_ptr<FrontEndPage> make_dress_up_page() { return std::make_unique<DressUpPage>(); }

} // namespace txrd2r
