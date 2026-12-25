#include "menu/dialog.hpp"

#include "base/log.hpp"
#include "formats/text.hpp"
#include "menu/text_draw.hpp"

namespace txrd2r {

namespace {
// frontend.md §7: the windows' animations (slot 0 opening, slot 1 closing) and items.
constexpr u32 kMessageIn = 869, kMessageOut = 870, kYesNoIn = 871, kYesNoOut = 872;
constexpr u32 kAltPulse = 585;
constexpr i32 kMessageBox = 17;       // on 19,588
constexpr i32 kYesBox = 0, kNoBox = 1, kQuestionBox = 35, kFrames = 37; // on 19,589
constexpr std::size_t kSlotIn = 0, kSlotOut = 1;
constexpr i32 kOpacityProperty = 15;
} // namespace

bool Dialog::load(const Vfs& vfs, Kind kind)
{
    kind_ = kind;
    const u32 entry = kind == Kind::Message ? kMessageEntry : kYesNoEntry;
    std::string error;
    auto s = ScreenView::load(vfs, entry, &error);
    if (!s) {
        TXRD2R_LOG_ERROR("dialog screen %u: %s", entry, error.c_str());
        return false;
    }
    screen_.emplace(std::move(*s));
    return true;
}

void Dialog::open(const AnimBank* anims, int yes, int no, bool alt_pulse)
{
    if (!screen_) return;
    yes_ = yes < 0 ? static_cast<int>(kYes) : yes;
    no_ = no < 0 ? static_cast<int>(kNo) : no;
    phase_ = Phase::Start;
    auto anim = [&](u32 n) { return anims ? anims->get(n) : nullptr; };
    const bool yes_no = kind_ == Kind::YesNo;
    if (yes_no) {
        // The answers are fully opaque and the frames start on the cursor (0x222350 on group 37).
        screen_->set_property(screen_->item_by_id(kYesBox), kOpacityProperty, 1.0f);
        screen_->set_property(screen_->item_by_id(kNoBox), kOpacityProperty, 1.0f);
        pulse_ = anim(alt_pulse ? kAltPulse : FrameCursor::kPulseAnim);
        frame_.attach(&*screen_, kFrames);
        frame_.restart(-1, pulse_); // 0x222350 with index −1: every frame hidden until the window is open
    }
    screen_->play(kSlotIn, anim(yes_no ? kYesNoIn : kMessageIn), false);
    screen_->play(kSlotOut, anim(yes_no ? kYesNoOut : kMessageOut), false); // held at its first frame
    frame_active_ = true;
}

void Dialog::dim_no()
{
    constexpr float kDimmed = 0.3f;
    if (screen_ && kind_ == Kind::YesNo) screen_->set_property(screen_->item_by_id(kNoBox), kOpacityProperty, kDimmed);
}

bool Dialog::close()
{
    if (phase_ == Phase::Closed) return false;
    phase_ = Phase::Closing;
    return true;
}

void Dialog::frame(TextRenderer* text, int cursor, int message)
{
    const TextBank* bank = text ? text->bank() : nullptr;
    frame(text, cursor, bank && message >= 0 ? bank->string(static_cast<u32>(message)) : std::vector<u16>{});
}

void Dialog::frame(TextRenderer* text, int cursor, const std::vector<u16>& message)
{
    if (!screen_) return;
    const TextBank* bank = text ? text->bank() : nullptr;
    auto str = [&](int id) { return bank && id >= 0 ? bank->string(static_cast<u32>(id)) : std::vector<u16>{}; };
    switch (phase_) {
    case Phase::Start: phase_ = Phase::Opening; [[fallthrough]];
    case Phase::Opening:
        if (!screen_->advance(kSlotIn)) phase_ = Phase::Shown;
        break;
    case Phase::Shown:
        if (kind_ == Kind::Message) {
            screen_->set_text(screen_->item_by_id(kMessageBox), message);
            if (TapTargets* const taps = tap_targets()) taps->offer_anywhere();
        } else {
            const std::size_t frames = screen_->item_by_id(kFrames);
            if (frame_active_) frame_.set(cursor, pulse_);
            screen_->set_visible(frames, frame_active_);
            frame_.advance();
            frame_.offer(true);
            screen_->set_text(screen_->item_by_id(kYesBox), str(yes_));
            screen_->set_text(screen_->item_by_id(kNoBox), str(no_));
            screen_->set_text(screen_->item_by_id(kQuestionBox), message);
        }
        break;
    case Phase::Closing:
        if (kind_ == Kind::YesNo) frame_.deactivate();
        if (!screen_->advance(kSlotOut)) phase_ = Phase::Closed;
        break;
    case Phase::Closed: break;
    }
    // Texts appear only while the window is fully open.
    if (phase_ != Phase::Shown) {
        if (kind_ == Kind::Message) {
            screen_->set_text(screen_->item_by_id(kMessageBox), {});
        } else {
            for (const i32 box : {kYesBox, kNoBox, kQuestionBox}) screen_->set_text(screen_->item_by_id(box), {});
        }
    }
}

void Dialog::draw(Renderer2D& r, TextRenderer* text) const
{
    if (screen_ && phase_ != Phase::Closed) screen_->draw(r, text);
}

} // namespace txrd2r
