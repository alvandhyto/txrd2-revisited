// INFORMATION (front-end page 18): the news, the latest first (docs/specs/connection_net.md §6.2).
#include "game/connection_text.hpp"
#include "game/net_page.hpp"
#include "game/parts_motion.hpp"

#include <array>

namespace txrd2r {

namespace {

enum ScreenIndex : std::size_t { kBack, kList, kTitle, kArrows };
constexpr int kRows = 4; // and a fifth that shows while they move
constexpr i32 kFirstMark = 30, kMarks = 82, kArrowGroup = 4;
constexpr std::array<i32, 2> kDown{0, 2}, kUp{1, 3};

class NewsPage final : public NetPage {
public:
    NewsPage() : NetPage({19390, 19379, 19380}) {}

private:
    bool begin(GameContext&, std::string*) override
    {
        count_ = NewsList::count(*save_);
        return true;
    }
    void open(int) override
    {
        bring(kList, 154);
        bring(kTitle, 134);
        set(kTitle, 0, 0, 0); // the picture INFORMATION
        appear(kArrows);
        blink(kArrows, kArrowGroup);
    }
    void close(int) override
    {
        slide_.stop();
        take(kList, 155);
        take(kTitle, 135);
    }
    void left(int) override
    {
        for (int k = 0; k < std::min(furthest_ + kRows, count_); ++k) NewsList::mark_read(*save_, count_ - 1 - k);
    }
    void handle(MenuCode code) override
    {
        const int last = std::max(count_ - kRows, 0);
        switch (code) {
        case MenuCode::Confirm:
        case MenuCode::Back:
            play_menu_sound(code == MenuCode::Confirm ? kMenuSoundConfirm : kMenuSoundBack);
            leave(kConnectionPage);
            return;
        case MenuCode::Up: scroll(std::max(top_ - 1, 0), true); return;
        case MenuCode::Down: scroll(std::min(top_ + 1, last), true); return;
        case MenuCode::L2: scroll(std::max(top_ - kRows, 0), false); return;
        case MenuCode::R2: scroll(std::min(top_ + kRows, last), false); return;
        default: return;
        }
    }
    void scroll(int to, bool slowly)
    {
        play_menu_sound(to != top_ ? kMenuSoundCursor : kMenuSoundRefused);
        if (to == top_) return;
        slide_.stop();
        const int step = to > top_ ? 1 : -1;
        top_ = to;
        furthest_ = std::max(furthest_, top_);
        if (slowly) slide_.start(view(kList), anim(step > 0 ? 156 : 157), step);
        blink(kArrows, kArrowGroup);
    }
    void move() override { slide_.advance(); }
    bool sliding() const override { return slide_.active(); }
    void fill(const TextBank& bank) override
    {
        for (int r = 0; r <= kRows; ++r) {
            const int k = slide_.entry(top_, r, kRows);
            const bool there = k >= 0 && k < count_;
            const NewsList::Item n = there ? NewsList::item(*save_, count_ - 1 - k) : NewsList::Item{};
            put(kList, 3 * r, there ? ConnectionText::news_number(bank, n) : std::vector<u16>{});
            put(kList, 3 * r + 1, there ? ConnectionText::news_time(bank, n) : std::vector<u16>{});
            put(kList, 3 * r + 2, there ? ConnectionText::news_words(bank, n) : std::vector<u16>{});
            show(kList, kFirstMark + r, there && !n.read);
        }
        show(kList, kMarks, steady());
        place_thumb(kList, 67, 68, 70, static_cast<float>(top_) - (slide_.active() ? slide_.behind() : 0.0f), kRows, count_);
        show(kArrows, kArrowGroup, steady() && count_ > kRows);
        for (const i32 i : kDown) show(kArrows, i, steady() && top_ + kRows < count_);
        for (const i32 i : kUp) show(kArrows, i, steady() && top_ > 0);
    }
    std::vector<u16> help(const TextBank&) const override { return {}; }

    RowSlide slide_;
    int count_ = 0, top_ = 0, furthest_ = 0;
};

} // namespace

std::unique_ptr<FrontEndPage> make_news_page() { return std::make_unique<NewsPage>(); }

} // namespace txrd2r
