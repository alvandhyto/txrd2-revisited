// What is on the screen in a race for one player (docs/specs/race_hud.md).
#pragma once

#include "base/bytes.hpp"
#include "formats/anim.hpp"
#include "game/corner_arrows.hpp"
#include "game/race_records.hpp"
#include "game/race_rules.hpp"
#include "menu/screen_view.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

struct CarSpec;
class Renderer2D;
class TextRenderer;
class Vfs;

// A needle follows its value by at most `step` degrees a frame, between the angles of its smallest and largest value.
struct Needle {
    float start = 0, end = 0, step = 0; // degrees (0x3C0910)
    float least = 0, most = 1;          // the values there
    float angle = 0;
    void follow(float value);
};

// Thousandths in five places, the last first, with the point where most digits fit: 1.234, 12.34, 123.4. (0x1EED80)
inline constexpr int kPointPlace = 14; // the picture of the point
std::array<int, 5> measure_places(int thousandths);

// The clock from "2.983" to GO. (0x1F99A0)
class Countdown {
public:
    static constexpr int kFrames = 210; // until the race starts
    enum class Beep : u8 { None, Second, Go };

    void start() { frame_ = 0, going_ = true; }
    bool going() const { return going_; }
    bool started() const { return frame_ >= kFrames; } // the race itself
    // One frame of `screen`; returns the sound that belongs to it.
    Beep frame(ScreenView& screen);
    bool shown() const { return shown_; }

private:
    int frame_ = kFrames;
    bool going_ = false, shown_ = false;
};

// The drift through a bend: its points, ACTION!, and what it was worth (race_hud.md §4.2).
class DriftBoard {
public:
    explicit DriftBoard(ScreenView screen) : screen_(std::move(screen)) {}
    enum class Hold : u8 { None, Over, GivenUp };
    // A frame after the race's rules. `early`: the race's first frames. `voice`: CA SIGN. `goal`: the points this bend asks for.
    void frame(const RaceTally& t, const AnimBank& anims, bool early, Hold hold, int voice, std::optional<int> goal = std::nullopt);
    int total() const { return total_; } // the points without those that still count down
    void draw(Renderer2D& r) const { screen_.draw(r); }

private:
    enum Mark : u32 { kInBend = 0x8, kRising = 0x10, kDone = 0x20, kWorth = 0x40, kCombo = 0x80, kSpoilt = 0x100 };
    enum Slot : std::size_t { kPointsSlot, kDoneSlot, kActionSlot, kWorthSlot, kComboSlot, kSpoiltSlot };
    void mark(u32 bit, bool on) { marks_ = on ? marks_ | bit : marks_ & ~bit; }
    void write();

    ScreenView screen_;
    u32 marks_ = 0, before_ = 0; // +0x144, +0x148
    int points_ = 0, total_ = 0; // +0x228, +0x22C
    bool falling_ = false;       // +0x23C
};

class RaceHud {
public:
    struct Setup {
        const CarSpec* car = nullptr;
        int car_id = 0;
        const std::vector<u8>* record = nullptr;
        bool night = false, automatic = true;
        int kind = -1;         // of the race (race_rules.md §2); -1 a run by oneself
        int level = 0;         // of a trial, from 0
        bool practice = false; // over some sections
        int voice = 0;         // CA SIGN
        bool meters = true, caution_bars = true, mirror = true; // GAME CONFIG: METER, CAUTION BAR, BACK MIRROR
        bool course_bar = false, arrows = false; // and COURSE BAR, COURSE PICT, where the race has them
        bool rival = false;
        bool metric = false; // the port's own: km/h, km and metres
        std::array<int, 2> titles{}; // of the week, and
        int driver = 0;              // who the rival is: named in a spirit battle
        bool sample = false;         // for the layout editor: the meters of both views at once
        bool versus = false;         // two players: the kinds of dev/ONLINE.md "Battle modes"
        std::array<std::string, 2> players{}; // and their names, the own first
        bool attack = false;    // of the RECORD CHALLENGE: kinds 1 and 2 have panels of their own, with
        RecordList::Parts best; // the best run, without any parts if there is none yet
    };
    // What the meters show.
    struct Values {
        float kmh = 0, rpm = 0;
        float boost = 1; // of the air in the engine: 1 is none
        int gear = 0;
        float throttle = 0, side_brake = 0, brake_fade = 0; // 0 to 1
        float tyre_wear = 0;                                // the mean of the four, 0 to 1
        bool touched_wall = false;                          // in this frame
        // Against a rival, m: how far the player is ahead, and what each has left to the goal
        float gap = 0, left = 0, rival_left = 0;
        int rival_life = kFullSpirit;
        int rival_score = 0; // between two players
        bool rival_touched_wall = false;
        float share = 0, rival_share = 0; // of the way from the start to the goal, 0 to 1
        bool wrong_way = false;           // in the race itself
        bool looks_back = false;          // then there is no mirror
        std::vector<CornersAhead::Corner> corners;
    };

    static std::optional<RaceHud> load(const Vfs& vfs, const Setup& setup, std::string* error);

    void start_countdown(); // comes out of the dark
    bool race_started() const { return countdown_.started(); }
    // Failed: a bend of kind 6 with too few points. Again: given up to start over, which nothing tells of.
    enum class End : u8 { Decided, Failed, GivenUp, Again };
    // The race is over. The picture goes dark in the 90 frames that follow.
    void end(End how) { over_ = 1, given_up_ = how >= End::GivenUp, failed_ = how == End::Failed, again_ = how == End::Again; }
    float darkness() const { return static_cast<float>(dark_) / 128; } // 0 to 1, over everything
    // Once a frame. Returns the countdown's sound. `tally`: the player's, null without a referee.
    Countdown::Beep frame(const Values& now, bool drivers_view, const RaceTally* tally = nullptr);
    // What still goes on under the pause menu: REVERSE. (0x2008D0)
    void paused_frame() { show_reverse(turned_); }
    // `paused`: the arrows are away.
    void draw(Renderer2D& r, TextRenderer& text, bool paused = false);
    const ScreenView& meters() const { return meters_; }
    const ScreenView& panel() const { return panel_; }
    bool tells_cleared() const { return cleared_shown_; }

private:
    struct Dial {
        u32 entry = 0;
        float x = 0, y = 0;
    };
    struct Bar {
        i32 id;
        std::size_t slot, anim;
        bool full = false;
    };
    struct Spirit { // what a bar shows, and what a wall just took
        int life = kFullSpirit, lost = 0;
    };
    void drain(Spirit& s, int life, bool touched_wall);
    struct Panel; // the panel of a kind of race
    static const Panel& panel_of(const Setup& setup);
    RaceHud(ScreenView meters, ScreenView countdown, ScreenView panel, ScreenView end, ScreenView reverse, CornerArrows arrows,
            const Panel& layout, AnimBank anims);
    void lean_out();
    void picture(ScreenView& screen, i32 id, int picture);
    void palette(i32 id, int palette);
    void show(i32 id, bool shown);
    void fill(Bar& bar, float share);
    void write_time(i32 first, int time);
    void write_points(i32 units, int points);
    void write_points(i32 units, int points, int zero);
    bool tells_gates() const { return attack_ && (kind_ == 1 || kind_ == 2); }
    void show_record(const RaceTally& t);
    void tell_section(int gate, int own);
    int thousandths(float gap) const;
    void write_measure(i32 last, int thousandths, int zero = 0, int point = kPointPlace);
    void show_duel(const Values& now);
    void show_spirits(float gap);
    void show_course_bar(const Values& now);
    void draw_lying_bar(Renderer2D& r) const;
    void show_reverse(bool turned);
    void show_cleared(const RaceTally& t);
    void warn(std::size_t slot, std::size_t anim, bool on);

    ScreenView meters_, start_, panel_, end_, reverse_;
    CornerArrows arrows_;
    const Panel* layout_;
    std::optional<DriftBoard> drift_;
    std::optional<ScreenView> cleared_; // of kind 6
    int bend_goal_ = 0;                 // of the bend the car is or was in last
    bool made_ = false, cleared_shown_ = false;
    int kind_ = -1, voice_ = 0;
    int frames_ = 0; // of the countdown and on

    AnimBank anims_;
    Countdown countdown_;
    Needle speed_, revs_, boost_;
    Bar brakes_{37, 0, 0}, tyres_{38, 1, 2};
    u32 speed_dial_ = 0, revs_dial_ = 0, boost_dial_ = 0; // archive entries; boost 0: the car has none
    u32 name_ = 0, model_ = 0, maker_ = 0;                // strings
    bool texts_set_ = false;
    bool one_gear_ = false;
    bool with_meters_ = true, with_bars_ = true, with_mirror_ = true;
    bool metric_ = false;
    bool with_course_bar_ = false, with_arrows_ = false, rival_ = false;
    bool drivers_view_ = false;
    bool turned_ = false;  // against the way of the race, and for how many frames
    int turned_for_ = 0;
    int coming_ = 0;       // frames until it is light
    int over_ = 0;         // frames since the end, counted from 1
    bool given_up_ = false, failed_ = false, again_ = false, end_shown_ = false;
    std::array<Spirit, 2> spirits_;
    std::array<int, 2> titles_{};
    int driver_ = 0;
    bool versus_ = false, sample_ = false;
    std::array<std::string, 2> players_;
    int dark_ = 0;         // of 128
    bool attack_ = false;
    RecordList::Parts best_;
    int gates_ = 0;        // passed so far, and
    int told_for_ = 0;     // for how many frames the last of them was told of; 0 for not at all
};

} // namespace txrd2r
