// The news show of a new morning in the Conquest (docs/specs/frontend.md §10.6): the used car dealer's cars worth telling
// and the races held today, one picture each, before the hub's menu.
#pragma once

#include "formats/car_model.hpp"
#include "formats/race_table.hpp"
#include "game/car_record.hpp"
#include "game/car_view.hpp"
#include "menu/hud_header.hpp"
#include "menu/screen_view.hpp"
#include "save/save_state.hpp"

#include <array>
#include <map>
#include <optional>
#include <vector>

namespace txrd2r {

struct GameContext;
class TextBank;
class TextRenderer;

class NewsShow {
public:
    // What there is to show of a list of events, in its order: the cars by kind 0 to 7, then the races by rank.
    static std::vector<SaveState::Event> to_show(const std::vector<SaveState::Event>& events);
    // The picture, 0 to 18, of a race of the second rank. (0x2411D0)
    static int banner(int race);

    // Looks through the save's events. `save` has to stay as long as the show.
    void start(GameContext& ctx, const SaveState& save, const CarDatabase* cars);
    bool showing() const { return at_ < events_.size(); }
    bool next(); // false when that was the last one
    void frame(GameContext& ctx, const TextBank& bank);
    void draw(GameContext& ctx, TextRenderer* text);

private:
    void show(); // the screens and pictures of the one now
    void show_car(const SaveState::Event& e);
    void show_race(const SaveState::Event& e);
    void show_price(ScreenView& texts, u32 thousands);
    ScreenView& screen(int number) { return screens_.at(number); }
    void picture(int number, i32 item, int picture);

    const SaveState* save_ = nullptr;
    const CarDatabase* cars_ = nullptr;
    std::optional<RaceTables> tables_;
    std::optional<PartPrices> prices_;
    std::optional<PaintTable> paints_;
    std::vector<SaveState::Event> events_;
    std::size_t at_ = 0;
    std::map<int, ScreenView> screens_; // by their number, 87 to 104
    std::vector<int> shown_;            // back to front
    HudHeader hud_;
    CarView view_{"news-car", kGarageStudioEntry};
    u32 seed_ = 0;
};

} // namespace txrd2r
