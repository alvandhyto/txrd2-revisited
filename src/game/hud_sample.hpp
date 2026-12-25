// A race's display for the layout editor, which moves its parts (docs/dev/TOUCH.md "Button layout").
#pragma once

#include "game/course_guide.hpp"
#include "game/race_hud.hpp"
#include "menu/text_draw.hpp"

#include <memory>
#include <optional>
#include <string>

namespace txrd2r {

struct GameContext;

class HudSample {
public:
    static std::unique_ptr<HudSample> load(GameContext& ctx, std::string* error);
    void draw(Renderer2D& r);

private:
    HudSample(RaceHud hud, std::optional<CourseGuide> guide, TextRenderer text) : hud_(std::move(hud)), guide_(std::move(guide)), text_(std::move(text)) {}

    RaceHud hud_;
    std::optional<CourseGuide> guide_;
    TextRenderer text_;
};

} // namespace txrd2r
