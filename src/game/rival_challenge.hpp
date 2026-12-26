// "RIVAL ENCOUNTER!!": somebody asks for a race in a shop or at the course selection (docs/specs/frontend.md §11.2).
#pragma once

#include "formats/car_model.hpp"
#include "formats/race_table.hpp"
#include "game/career.hpp"
#include "game/sponsor_team.hpp"
#include "menu/dialog.hpp"
#include "menu/screen_view.hpp"

#include <optional>
#include <vector>

namespace txrd2r {

class AnimBank;
class Renderer2D;
class SaveState;
class TextRenderer;
class Vfs;

// The race's picture on a driver's panel, by its kind. (0x269C70)
int race_picture(int race_kind);
// What a driver's panel says is at stake: a part on two lines, a car, or money. (0x26AC4C)
std::vector<u16> stake_text(const TextBank& bank, const PaintTable* paints, const Career::Stake& stake);

class RivalChallenge {
public:
    // False with nothing to show when nobody waits at `place`, one of SaveState's meetings.
    bool open(const Vfs& vfs, const AnimBank* anims, const SaveState& save, int place);
    bool shown() const { return driver_ >= 0; }

    void ask(); // on to the question
    bool asking() const { return asking_; }
    void choose(int answer) { answer_ = answer; } // 0 yes, 1 no
    int answer() const { return answer_; }
    // The race is agreed on, or not. Either way nobody waits any more once the question has gone. (0x2F2BC0, 0x2F2F90)
    void settle(SaveState& save);
    bool closing(); // call until false

    void tick(TextRenderer* text, const SaveState& save);
    bool busy() const { return opening_ || question_.busy(); }
    void draw(Renderer2D& r, TextRenderer* text) const;

private:
    enum ScreenIndex : std::size_t { kBackdrop, kSpeech, kPanel, kScreenCount };
    void fill(const TextBank& bank, const SaveState& save);

    std::vector<ScreenView> screens_;
    std::optional<RaceTables> tables_;
    std::optional<PaintTable> paints_;
    std::optional<SponsorTeam> team_;
    const AnimBank* anims_ = nullptr;
    Dialog question_;
    int place_ = 0, driver_ = -1, answer_ = 0;
    bool asking_ = false, opening_ = false;
};

} // namespace txrd2r
