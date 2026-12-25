// The help bar along the bottom of every front-end page (docs/specs/frontend.md §5, 0x228520).
#pragma once

#include "menu/screen_view.hpp"

#include <optional>
#include <vector>

namespace txrd2r {

class Vfs;

class HelpBar {
public:
    // 19,584: copyright and three hints. 19,583: the same with a message in text box 0.
    static constexpr u32 kPlainScreen = 19584, kMessageScreen = 19583;
    // Hint bits (the front end's +0x7C): 0 SELECT SHORT CUT MENU, 1 "○✕ OK", 2 "△□ CANCEL".
    static constexpr u32 kHintShortcut = 1, kHintOk = 2, kHintCancel = 4;

    void load(const Vfs& vfs);
    // Draws the bar on top of everything: `message` −1 for the plain bar, otherwise a string id for the message bar.
    // Bit n of `hints` lights hint n (palette 0) or greys it (palette 1).
    void draw(Renderer2D& r, TextRenderer* text, int message, u32 hints);
    // The message bar with a composed text (an emulation's number written into it, for one; 0x228210).
    void draw(Renderer2D& r, TextRenderer* text, std::vector<u16> message, u32 hints);

private:
    std::optional<ScreenView> plain_, message_;
};

} // namespace txrd2r
