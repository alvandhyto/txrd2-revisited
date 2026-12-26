// The three sliders a colour is mixed with, hue, saturation and value, and the row under them: DRESS UP SHOP's two screens
// 19,314 (a decal) and 19,563 (the car), which have the same items (docs/specs/dress_up_shop.md §7).
#pragma once

#include "formats/car_stickers.hpp"
#include "formats/text.hpp"
#include "menu/frame_cursor.hpp"
#include "menu/screen_view.hpp"

#include <algorithm>

namespace txrd2r {

class ColourSliders {
public:
    static constexpr int kRows = 4, kResetRow = 3;
    static constexpr i32 kFrames = 23;
    static constexpr u32 kFramePulse = 447;

    Hsv8 colour;

    void attach(ScreenView* screen) { screen_ = screen, frames_.attach(screen, kFrames); }
    void open(const Hsv8& with, const Anim* frame_pulse, const Anim* thumb_pulse)
    {
        colour = with;
        frame_pulse_ = frame_pulse, thumb_pulse_ = thumb_pulse;
        frames_.restart(row_, frame_pulse_);
        pulse_thumb();
    }
    void close()
    {
        frames_.deactivate();
        rest_thumbs();
    }
    int row() const { return row_; }
    void step_row(int by) // round the end
    {
        row_ = (row_ + by + kRows) % kRows;
        frames_.set(row_, frame_pulse_);
        pulse_thumb();
    }
    // One step along the row; whether it moved. The hue goes round, the others stop at their ends.
    bool step(int by)
    {
        if (row_ == kResetRow) return false;
        if (row_ == 0) {
            colour.hue = static_cast<u16>((colour.hue + kHues + by) % kHues);
            return true;
        }
        u8& v = row_ == 1 ? colour.saturation : colour.value;
        const int to = std::clamp(v + by, 0, 255);
        const bool moved = to != v;
        v = static_cast<u8>(to);
        return moved;
    }
    void advance()
    {
        frames_.advance();
        screen_->advance(kThumbSlot);
    }
    void fill(const TextBank& bank)
    {
        const int values[3] = {colour.hue, colour.saturation, colour.value};
        for (int i = 0; i < 3; ++i) {
            screen_->set_property(screen_->item_by_id(i), kX, static_cast<float>(values[i] * kTrack / (i == 0 ? kHues : 256)));
            screen_->set_text(screen_->item_by_id(3 + i), format_text(bank.string(kNumber), {TextArg::num(values[i])}));
        }
        paint(kSaturationTrack, {colour.hue, 255, colour.value}, {colour.hue, 0, colour.value});
        paint(kValueTrack, {colour.hue, colour.saturation, 255}, {colour.hue, colour.saturation, 0});
    }

private:
    static constexpr int kHues = 360, kTrack = 248;
    static constexpr i32 kX = 2, kOpacity = 15, kSaturationTrack = 7, kValueTrack = 8;
    static constexpr u32 kNumber = 806;
    static constexpr std::size_t kThumbSlot = 13; // beside the frames'

    void rest_thumbs()
    {
        screen_->stop(kThumbSlot);
        for (i32 i = 0; i < 3; ++i) screen_->set_property(screen_->item_by_id(i), kOpacity, 1);
    }
    void pulse_thumb()
    {
        rest_thumbs();
        if (row_ != kResetRow) screen_->play(kThumbSlot, thumb_pulse_, true, screen_->item_by_id(row_));
    }
    void paint(i32 track, const Hsv8& most, const Hsv8& least) // corners 0 and 1 at the far end
    {
        for (int corner = 0; corner < 4; ++corner) {
            u8 rgb[3];
            hsv8_to_rgb(corner < 2 ? most : least, rgb);
            screen_->set_vertex_colour(screen_->item_by_id(track), corner, {rgb[0], rgb[1], rgb[2], 255});
        }
    }

    ScreenView* screen_ = nullptr;
    FrameCursor frames_;
    const Anim *frame_pulse_ = nullptr, *thumb_pulse_ = nullptr;
    int row_ = 0;
};

} // namespace txrd2r
