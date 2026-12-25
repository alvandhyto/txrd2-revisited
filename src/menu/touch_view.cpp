#include "menu/touch_view.hpp"

#include "menu/touch_pictures.hpp"
#include "render/renderer2d.hpp"

#include <cmath>
#include <functional>
#include <string>
#include <tuple>

namespace txrd2r {

namespace {

// As fine as the game's own pictures, so that ours don't look sharper than what is around them.
int pixels(float heights) { return static_cast<int>(std::lround(heights * kScreenHeight)); }

// With the room for its shadow.
const Texture* picture(Renderer2D& r, const std::string& name, float across, float down, const std::function<std::vector<u8>(int, int)>& draw)
{
    const int w = pixels(2 * across), h = pixels(2 * down);
    const std::string key = "touch/" + name + "/" + std::to_string(w) + "x" + std::to_string(h);
    if (const Texture* t = r.find_texture(key)) return t;
    return r.texture_from_rgba(key, static_cast<u32>(w), static_cast<u32>(h), draw(w, h));
}

} // namespace

void draw_touch_controls(Renderer2D& r, const TouchControls& touch, int percent)
{
    const bool driving = touch.use() == TouchUse::Drive || touch.use() == TouchUse::DriveManual, editing = touch.use() == TouchUse::Edit;
    float opacity = 1;
    const auto put = [&](const Texture* t, TouchPoint at, float across, float down) {
        if (t) r.draw_over(*t, at.x - across, at.y - down, 2 * across, 2 * down, opacity);
    };
    // A part of the display is there itself: only a line around it, gold for the chosen one.
    const auto frame = [&](const TouchControl& c, bool lit) {
        const auto one = [&](const std::string& name, std::array<u8, 4> colour) {
            const Texture* t = r.find_texture(name);
            return t ? t : r.texture_from_rgba(name, 1, 1, colour);
        };
        const Texture *dark = one("touch/dark", {35, 31, 32, 255}), *line = lit ? one("touch/gold", {180, 137, 12, 255}) : one("touch/light", {192, 192, 192, 255});
        if (!dark || !line) return;
        for (const auto& [t, out, pen] : {std::tuple{dark, 3 / kScreenHeight, 3 / kScreenHeight}, {line, 2 / kScreenHeight, 1 / kScreenHeight}}) {
            const float x = c.at.x - c.across - out, y = c.at.y - c.down - out, w = 2 * (c.across + out), h = 2 * (c.down + out);
            r.draw_over(*t, x, y, w, pen, opacity);
            r.draw_over(*t, x, y + h - pen, w, pen, opacity);
            r.draw_over(*t, x, y, pen, h, opacity);
            r.draw_over(*t, x + w - pen, y, pen, h, opacity);
        }
    };
    for (const TouchControl& c : touch.controls()) {
        const bool lit = touch.pressed(c.id);
        const bool placed = driving || (editing && c.id < TouchControl::Id::Smaller);
        opacity = !placed ? 1.0f : c.hidden ? 0.25f : static_cast<float>(percent) / 100;
        if (c.id >= TouchControl::Id::Car && c.id <= TouchControl::Id::Fps) {
            opacity = c.hidden ? 0.4f : 1.0f;
            frame(c, lit);
            continue;
        }
        const u16 ways = c.id == TouchControl::Id::DPad ? touch.dpad() : static_cast<u16>(touch.second_word(c.id));
        const float across = c.across + kTouchMargin * c.down, down = c.down * (1 + kTouchMargin);
        const std::string name = std::to_string(static_cast<int>(c.id)) + (lit ? "/lit" : "") + std::to_string(ways);
        const Texture* t = picture(r, name, across, down, [&](int w, int h) { return draw_touch_control(c.id, w, h, lit, ways); });
        if (c.id != TouchControl::Id::Steer) {
            put(t, c.at, across, down);
            continue;
        }
        // The track lies where the thumb is, and its knob under it.
        const TouchPoint middle = touch.steering_middle();
        put(t, middle, across, down);
        const float knob_size = 1.4f * c.down * (1 + kTouchMargin);
        const Texture* knob = picture(r, lit ? "knob/lit" : "knob", knob_size, knob_size, [&](int w, int h) { return draw_steering_knob(w, h, lit); });
        put(knob, {middle.x + touch.steering() * touch.full_lock(), middle.y}, knob_size, knob_size);
    }
}

} // namespace txrd2r
