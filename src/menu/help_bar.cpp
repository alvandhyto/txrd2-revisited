#include "menu/help_bar.hpp"

#include "base/log.hpp"

#include <utility>

namespace txrd2r {

namespace {
constexpr i32 kSpritePaletteProperty = 23; // anim.md §2

// frontend.md §5: the hint items are 0, 1, 2 on the plain bar and 1, 2, 3 on the message bar.
void light(ScreenView& bar, i32 first, u32 hints)
{
    for (i32 n = 0; n < 3; ++n)
        bar.set_property(bar.item_by_id(first + n), kSpritePaletteProperty, ((hints >> n) & 1u) ? 0.0f : 1.0f);
}
}

void HelpBar::load(const Vfs& vfs)
{
    std::string error;
    if (auto s = ScreenView::load(vfs, kPlainScreen, &error)) plain_.emplace(std::move(*s));
    else TXRD2R_LOG_ERROR("help bar screen %u: %s", kPlainScreen, error.c_str());
    if (auto s = ScreenView::load(vfs, kMessageScreen, &error)) message_.emplace(std::move(*s));
    else TXRD2R_LOG_ERROR("help bar screen %u: %s", kMessageScreen, error.c_str());
}

void HelpBar::draw(Renderer2D& r, TextRenderer* text, int message, u32 hints)
{
    if (message >= 0) {
        const TextBank* bank = text ? text->bank() : nullptr;
        draw(r, text, bank ? bank->string(static_cast<u32>(message)) : std::vector<u16>{}, hints);
        return;
    }
    if (!plain_) return;
    light(*plain_, 0, hints);
    plain_->draw(r, text);
}

void HelpBar::draw(Renderer2D& r, TextRenderer* text, std::vector<u16> message, u32 hints)
{
    if (!message_) return;
    light(*message_, 1, hints);
    message_->set_text(message_->item_by_id(0), std::move(message));
    message_->draw(r, text);
}

} // namespace txrd2r
