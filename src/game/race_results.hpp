// What a race of the Conquest or a practice run came to, and the menu after it (docs/specs/race_results.md).
#pragma once

#include "formats/anim.hpp"
#include "game/race_session.hpp"
#include "input/menu_code.hpp"
#include "menu/frame_cursor.hpp"
#include "menu/screen_view.hpp"

#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class Renderer2D;
class TextRenderer;
class Vfs;

class RaceResults {
public:
    static constexpr int kUnplaced = 5, kRetired = 6; // places; 0 the first

    // `race` has its report, and of the RECORD CHALLENGE its outcome. `course`: the row of its table. `day` and `money` as at the start of the race.
    static std::optional<RaceResults> load(const Vfs& vfs, const RaceSession& race, int course, int day, u32 money, std::string* error);

    // Once a frame. True once something is chosen that leaves the menu, and the picture is dark.
    bool frame(MenuCode code);
    enum class Choice : u8 { Continue, Retry, Replay, SaveReplay, Exit, SaveGhost }; // by the game's numbers
    Choice choice() const;
    void draw(Renderer2D& r, TextRenderer& text);

    static int place_of(const Purse& purse, const RaceReport& report); // 0x1EABE0
    int place() const { return place_; }
    bool menu_open() const { return state_ == State::Menu; }
    float darkness() const; // 0 to 1, over everything
    const ScreenView& sheet() const { return sheet_; }
    const ScreenView& title() const { return title_; }

private:
    enum class State : u8 { Sheet, Menu };
    enum class Phase : u8 { Opening, Idle, Closing, Leaving };

    RaceResults() = default;
    void set_up(const RaceSession& race, int course, int day);
    void open(State state);
    void answer(MenuCode code);
    struct Menu; // of a kind of run
    const Menu& menu() const;
    bool can(int item) const; // whether the menu's item may be chosen
    void set_sheet_texts(const TextBank& bank);
    void set_practice_texts(const TextBank& bank);
    void set_rival_texts(const TextBank& bank);
    void set_record_texts(const TextBank& bank);
    void set_record_header(const TextBank& bank);
    void set_texts(const TextBank& bank);

    ScreenView backdrop_, plate_, sheet_, header_, title_, sheet_bar_, menu_, menu_bar_;
    AnimBank anims_;
    FrameCursor cursor_;
    Purse purse_;
    TestRun run_;
    u32 money_ = 0, strip_ = 0;
    int course_ = 0, place_ = kUnplaced;
    bool won_ = false, practice_ = false, rival_ = false, sponsor_ = false; // rival_: against a driver, sponsor_: for a contract
    int time_limit_ = 0;
    std::optional<RecordChoice> record_; // of the RECORD CHALLENGE
    RaceSession::RecordOutcome outcome_;
    int car_ = 0;
    u32 maker_ = 0; // a string
    RaceReport report_;
    int item_ = 0; // the menu's cursor
    State state_ = State::Sheet;
    Phase phase_ = Phase::Opening;
    int fade_ = 0;
    bool texts_set_ = false;
};

} // namespace txrd2r
