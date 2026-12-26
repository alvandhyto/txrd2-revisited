// CONNECTION NET's menu (front-end page 3): INFORMATION, BBS and MAIL (docs/specs/connection_net.md §6.1).
#include "game/connection_net.hpp"
#include "game/net_page.hpp"

#include <array>

namespace txrd2r {

namespace {

enum ScreenIndex : std::size_t { kBack, kIcons, kNameBar, kTitle };
constexpr i32 kName = 2, kFrames = 14;
constexpr int kItems = 3;
constexpr std::array<int, kItems> kPageOf{kNewsPage, kBoardsPage, kMailPage};
constexpr u32 kFirstName = 3743, kFirstHelp = 3746;

class ConnectionPage final : public NetPage {
public:
    ConnectionPage() : NetPage({19375, 19376, 19377}) {}

private:
    bool begin(GameContext&, std::string*) override
    {
        for (int i = 0; i < kItems; ++i)
            if (fe_->previous_page == kPageOf[static_cast<std::size_t>(i)]) cursor_ = i;
        new_[0] = false;
        for (int i = 0; i < NewsList::count(*save_); ++i) new_[0] = new_[0] || !NewsList::item(*save_, i).read;
        for (int b = 0; b < MessageBoards::kBoards; ++b) new_[1] = new_[1] || MessageBoards::unread(*save_, b) > 0;
        for (int b = 0; b < Mailbox::kBoxes; ++b) new_[2] = new_[2] || Mailbox::unread(*save_, b) > 0;
        frames_.attach(&view(kIcons), kFrames);
        frames_.deactivate();
        return true;
    }
    void open(int) override
    {
        bring(kIcons, 129);
        bring(kTitle, 53);
        if (fe_->previous_page == kBoardsPage) appear(kNameBar, 51); // the BBS leaves it where it is
        else bring(kNameBar, 51);
        frames_.restart(cursor_, anim(FrameCursor::kPulseAnim));
    }
    void close(int) override
    {
        frames_.deactivate();
        if (to_garage_) return;
        take(kIcons, 130);
        take(kTitle, 54);
        if (kPageOf[static_cast<std::size_t>(cursor_)] != kBoardsPage) take(kNameBar, 52);
    }
    void handle(MenuCode code) override
    {
        const int across = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        if (across != 0) {
            const int to = std::clamp(cursor_ + across, 0, kItems - 1);
            play_menu_sound(to != cursor_ ? kMenuSoundCursor : kMenuSoundRefused);
            cursor_ = to;
            frames_.set(cursor_, anim(FrameCursor::kPulseAnim));
        } else if (code == MenuCode::Confirm) {
            play_menu_sound(kMenuSoundConfirm);
            leave(kPageOf[static_cast<std::size_t>(cursor_)]);
        } else if (code == MenuCode::Back) {
            play_menu_sound(kMenuSoundBack);
            to_garage_ = true;
            leave(kGaragePage);
        }
    }
    void move() override { frames_.advance(); }
    void fill(const TextBank& bank) override
    {
        const bool still = steady() || to_garage_;
        put(kNameBar, kName, still ? bank.string(kFirstName + static_cast<u32>(cursor_)) : std::vector<u16>{});
        for (int i = 0; i < kItems; ++i) show(kIcons, i, still && new_[static_cast<std::size_t>(i)]);
    }
    std::vector<u16> help(const TextBank& bank) const override { return bank.string(kFirstHelp + static_cast<u32>(cursor_)); }

    FrameCursor frames_;
    int cursor_ = 0;
    std::array<bool, kItems> new_{};
    bool to_garage_ = false;
};

} // namespace

std::unique_ptr<FrontEndPage> make_connection_page() { return std::make_unique<ConnectionPage>(); }

} // namespace txrd2r
