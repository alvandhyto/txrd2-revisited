// docs/specs/frontend.md §24.7
#include "game/parts_motion.hpp"

#include "audio/menu_sound.hpp"
#include "formats/anim.hpp"
#include "formats/text.hpp"

namespace txrd2r {

namespace {

constexpr std::size_t kIn = 0, kOut = 1, kLoop = 2, kPictureIn = 3, kTurn = 4, kPictureOut = 5;
constexpr i32 kNextPage = 13; // texts 0 + the page, 13 + the one that comes in
struct Topic {
    u32 entry, text;
    int pages, lines;
    u32 in, out, loop, turn, picture_in, picture_out;
    int picture_page; // the page with the drawing
};
constexpr Topic kTopics[2] = {
    {19508, 3317, 9, 9, 353, 357, 354, 190, 0, 356, 0},
    {19507, 3247, 7, 10, 347, 352, 348, 513, 350, 351, 1},
};
const Topic& of(PartsHelp::Topic t) { return kTopics[static_cast<std::size_t>(t)]; }

} // namespace

int PartsHelp::pages(Topic topic) { return of(topic).pages; }
u32 PartsHelp::first_line(Topic topic, int page) { return of(topic).text + static_cast<u32>(page * of(topic).lines); }

bool PartsHelp::load(const Vfs& vfs, std::string* error)
{
    for (std::size_t i = 0; i < views_.size(); ++i) {
        views_[i] = ScreenView::load(vfs, kTopics[i].entry, error);
        if (!views_[i]) return false;
    }
    return true;
}

void PartsHelp::open(Topic topic, const AnimBank& anims)
{
    topic_ = topic;
    anims_ = &anims;
    page_ = 0;
    state_ = State::Opening;
    const auto& t = of(topic);
    view().stop(kOut);
    view().play(kIn, anims.get(t.in), false);
    view().play(kLoop, anims.get(t.loop), true);
    view().finish(anims.get(t.turn)); // the page is on the second set of lines
}

void PartsHelp::handle(MenuCode code)
{
    if (state_ != State::Steady) return;
    if (code == MenuCode::Back) play_menu_sound(kMenuSoundRefused);
    if (code != MenuCode::Confirm) return;
    play_menu_sound(kMenuSoundConfirm);
    const auto& t = of(topic_);
    if (page_ + 1 == t.pages) {
        state_ = State::Closing;
        view().play(kOut, anims_->get(t.out), false);
        return;
    }
    state_ = State::Turning;
    view().play(kTurn, anims_->get(t.turn), false);
    if (page_ == t.picture_page) view().play(kPictureOut, anims_->get(t.picture_out), false);
    if (page_ + 1 == t.picture_page) view().play(kPictureIn, anims_->get(t.picture_in), false);
}

void PartsHelp::advance()
{
    if (!shown()) return;
    for (const std::size_t slot : {kIn, kOut, kLoop, kPictureIn, kTurn, kPictureOut}) view().advance(slot);
    const auto busy = [&](std::size_t slot) { return view().playing(slot); };
    switch (state_) {
    case State::Opening:
        if (!busy(kIn)) state_ = State::Steady;
        break;
    case State::Turning:
        if (busy(kTurn) || busy(kPictureIn) || busy(kPictureOut)) break;
        ++page_;
        state_ = State::Steady;
        break;
    case State::Closing:
        if (!busy(kOut)) state_ = State::Closed;
        break;
    default: break;
    }
}

void PartsHelp::fill(const TextBank& bank)
{
    if (!shown()) return;
    const int next = state_ == State::Turning ? page_ + 1 : page_;
    for (int i = 0; i < of(topic_).lines; ++i) {
        view().set_text(view().item_by_id(i), bank.string(first_line(topic_, page_) + static_cast<u32>(i)));
        view().set_text(view().item_by_id(kNextPage + i), bank.string(first_line(topic_, next) + static_cast<u32>(i)));
    }
}

void PartsHelp::draw(Renderer2D& r, TextRenderer* text) const
{
    if (shown()) view().draw(r, text);
}

} // namespace txrd2r
