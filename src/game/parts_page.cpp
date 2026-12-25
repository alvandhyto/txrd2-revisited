#include "game/parts_page.hpp"

#include "base/log.hpp"

namespace txrd2r {

bool PartsPage::load_screens(const Vfs& vfs, const std::vector<u32>& more)
{
    std::vector<u32> entries = more;
    for (const ScreenAnims& o : table_) entries.push_back(o.entry);
    bool all = true;
    std::string error;
    for (const u32 e : entries) {
        auto v = ScreenView::load(vfs, e, &error);
        if (v) {
            views_.emplace(e, std::move(*v));
        } else {
            TXRD2R_LOG_ERROR("parts screen %u: %s", e, error.c_str());
            all = false;
        }
    }
    return all;
}

void PartsPage::open(u32 entry, bool wait)
{
    const ScreenAnims* o = anims_of(entry);
    if (!o) return;
    ScreenView& v = view(entry);
    v.stop(kOut);
    for (const auto& [slot, n] : {std::pair{kIn, o->in}, std::pair{kIn2, o->in2}}) {
        v.play(slot, anim(n), false);
        if (wait && n >= 0) opening_.push_back({&v, slot});
    }
    v.play(kLoop, anim(o->loop), true);
    blink_arrows(entry);
}

void PartsPage::blink_arrows(u32 entry)
{
    const ScreenAnims* o = anims_of(entry);
    if (o && o->arrows >= 0) view(entry).play(kLoop, anim(kArrowBlink), true, view(entry).item_by_id(o->arrows));
}

void PartsPage::close(u32 entry, std::function<void()> then)
{
    const ScreenAnims* o = anims_of(entry);
    if (!o || o->out < 0) return then();
    out_ = &view(entry);
    out_->play(kOut, anim(o->out), false);
    if (o->arrows >= 0) visible(entry, o->arrows, false);
    cursor_frames_.deactivate();
    window_frames_.deactivate();
    after_ = std::move(then);
}

void PartsPage::pulse(FrameCursor& frames, u32 entry, i32 group, int at)
{
    frames.attach(&view(entry), group);
    frames.deactivate();
    cursors_.push_back({&frames, at});
}

void PartsPage::advance_screens(bool list_moving)
{
    for (auto& [entry, v] : views_)
        for (std::size_t slot = 0; slot < kPageSlots; ++slot) v.advance(slot);
    std::erase_if(opening_, [](const auto& o) { return !o.first->playing(o.second); });
    if (opening_.empty()) {
        outside_ = false;
        for (const auto& [frames, at] : cursors_) frames->restart(at, anim(static_cast<int>(FrameCursor::kPulseAnim)));
        cursors_.clear();
    }
    if (after_ && !(out_ ? out_->playing(kOut) : list_moving)) {
        const std::function<void()> then = std::move(after_);
        after_ = {};
        then();
    }
    cursor_frames_.advance();
    header_frames_.advance();
    window_frames_.advance();
}

} // namespace txrd2r
