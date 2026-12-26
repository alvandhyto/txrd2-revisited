#include "game/record_lists.hpp"

#include "game/course_map.hpp"

#include <algorithm>
#include <array>

namespace txrd2r {

std::vector<u16> course_name(const TextBank& bank, int course)
{
    constexpr u32 kFirst = 713;
    return bank.string(kFirst + kCourseOrder[static_cast<std::size_t>(std::clamp(course, 0, static_cast<int>(kCourseOrder.size()) - 1))]);
}

u32 weather_name(int weather)
{
    constexpr std::array<u32, 6> kNames{825, 826, 829, 827, 828, 830};
    return kNames[static_cast<std::size_t>(std::clamp(weather, 0, 5))];
}

void SlidingPicture::attach(ScreenView& screen, i32 old_item, i32 new_item, const Anim* on, const Anim* back, int first, std::size_t slot)
{
    slot_ = slot;
    screen_ = &screen;
    old_ = screen.item_by_id(old_item);
    new_ = screen.item_by_id(new_item);
    on_ = on;
    back_ = back;
    screen.finish(on); // the new one is away
    show(first);
}

void SlidingPicture::show(int which)
{
    constexpr i32 kPicture = 0;
    shown_ = before_ = which;
    moving_ = false;
    screen_->stop(slot_);
    for (const std::size_t item : {old_, new_}) screen_->set_property(item, kPicture, static_cast<float>(which));
}

void SlidingPicture::set(int to, bool on)
{
    constexpr i32 kPicture = 0;
    if (to == shown_) return;
    screen_->set_property(new_, kPicture, static_cast<float>(to));
    screen_->play(slot_, on ? on_ : back_, false);
    before_ = shown_;
    shown_ = to;
    moving_ = true;
}

void SlidingPicture::frame()
{
    if (moving_ && !screen_->advance(slot_)) show(shown_);
}

} // namespace txrd2r
