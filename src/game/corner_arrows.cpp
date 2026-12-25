#include "game/corner_arrows.hpp"

#include "disc/exe_image.hpp"
#include "formats/course.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace txrd2r {

namespace {

constexpr u32 kArrowsEntry = 19080;
constexpr u32 kLists = 0x3D7E30; // a row of the course table: the list for direction 0, then for direction 1
constexpr u32 kCallSize = 12;
constexpr u8 kLastCall = 11;     // the kind that ends a list
constexpr std::size_t kLongestList = 256, kMostNear = 2;

constexpr i32 kPicture = 0, kX = 2, kY = 3, kScaleX = 12, kScaleY = 13, kOpacity = 15; // docs/formats/anim.md §3
constexpr std::array<int, kLastCall> kPictures{2, 4, 6, 8, 1, 3, 5, 7, 0, 10, 9};     // by kind
constexpr float kIn = 0.1f, kRest = 0.9f, kStep = 0.01f;
constexpr float kApart = 48; // at least, from an arrow to the next one above it

} // namespace

std::optional<std::vector<CornerCall>> load_corner_calls(const ExeImage& exe, int course, int direction, std::string* error)
{
    const auto fail = [&](const char* what) {
        if (error) *error = what;
        return std::nullopt;
    };
    if (course < 0 || course >= kCourseCount || direction < 0 || direction > 1) return fail("corner arrows: no such course");
    const auto list = exe.word(kLists + static_cast<u32>(course * 8 + direction * 4));
    if (!list) return fail("corner arrows: not in the executable");
    std::vector<CornerCall> calls;
    for (u32 at = *list;; at += kCallSize) {
        u8 r[kCallSize];
        if (calls.size() > kLongestList || !exe.read(at, r, sizeof r)) return fail("corner arrows: a list without an end");
        if (r[8] == kLastCall) return calls;
        if (r[8] > kLastCall) return fail("corner arrows: unknown kind");
        calls.push_back({static_cast<int>(read_le32(r)), static_cast<int>(read_le32(r + 4)), r[8]});
    }
}

int corner_place(int segment, physics::Real share)
{
    return static_cast<int>((physics::Real(32.0f) * (share + physics::Real(static_cast<float>(segment)))).v);
}

const std::vector<CornersAhead::Corner>& CornersAhead::look(int place, physics::Real kmh, bool up)
{
    // As far as the car would brake from its speed, or from 100 km/h.
    const physics::Real v = std::max(kmh.v, 100.0f);
    const int far = static_cast<int>((physics::Real(0.004f) * (v * v) / physics::Real(0.078125f)).v);
    const int ahead = up ? place + far : place - far;
    const auto within = [&](const CornerCall& c, int at) { return up ? at >= c.from && at < c.to : at <= c.from && at > c.to; };

    std::vector<Corner> now;
    for (std::size_t i = 0; i < calls_.size() && now.size() < kMostNear; ++i) {
        const CornerCall& c = calls_[i];
        const bool in = within(c, place), passed = up ? place >= c.to : place <= c.to;
        const bool known = !passed && std::any_of(near_.begin(), near_.end(), [&](const Corner& n) { return n.index == static_cast<int>(i); });
        if (!in && !known && !within(c, ahead)) continue;
        const auto metres = [](int n) { return physics::Real(std::fabs(static_cast<float>(n))); };
        const float share = in ? (metres(place - c.from) / metres(c.to - c.from)).v : 0.01f;
        now.push_back({c.kind, share, static_cast<int>(i)});
    }
    near_ = std::move(now);
    return near_;
}

CornerArrows::CornerArrows(ScreenView screen) : screen_(std::move(screen))
{
    // 0x1FB154: item 0 lies where an arrow rests, item 1 where the one behind it would, and as small.
    const std::size_t front = screen_.item_by_id(0), behind = screen_.item_by_id(1);
    x_ = screen_.property(front, kX);
    y_ = screen_.property(front, kY);
    aside_ = x_ - screen_.property(behind, kX);
    above_ = y_ - screen_.property(behind, kY);
    wide_ = screen_.property(behind, kScaleX);
    high_ = screen_.property(behind, kScaleY);
    place();
}

std::optional<CornerArrows> CornerArrows::load(const Vfs& vfs, std::string* error)
{
    auto screen = ScreenView::load(vfs, kArrowsEntry, error);
    if (!screen) return std::nullopt;
    return CornerArrows(std::move(*screen));
}

void CornerArrows::frame(const std::vector<CornersAhead::Corner>& ahead, bool still)
{
    if (!still) follow(ahead);
    place();
}

void CornerArrows::follow(const std::vector<CornersAhead::Corner>& ahead)
{
    for (Slot& s : slots_) {
        if (s.index < 0) continue;
        const bool near = std::any_of(ahead.begin(), ahead.end(), [&](const auto& c) { return c.index == s.index; });
        s.way += kStep;
        if (near) {
            if (s.way >= kIn) s.way = kRest;
        } else if (s.way >= 1) {
            s = {};
        }
    }
    std::stable_partition(slots_.begin(), slots_.end(), [](const Slot& s) { return s.index >= 0; });
    for (const auto& c : ahead) {
        if (c.share == 0) continue;
        for (Slot& s : slots_) {
            if (s.index == c.index) break;
            if (s.index >= 0) continue;
            s = {c.kind, c.share <= 0.05f ? 0.0f : 0.8f, c.index}; // one that the car is well inside doesn't come in
            break;
        }
    }
}

void CornerArrows::place()
{
    for (const i32 id : {0, 1, 2}) screen_.set_property(screen_.item_by_id(id), kOpacity, 0);
    float below = 448;
    for (std::size_t i = 0; i < 2; ++i) {
        const Slot& s = slots_[i];
        if (s.index < 0) continue;
        float y = y_; // it comes from above and goes down
        if (s.way < kIn) y = y_ - above_ + above_ * (s.way / kIn);
        else if (s.way > kRest) y = y_ + above_ * ((s.way - kRest) / kIn);
        y = std::min(y, below - kApart);
        const float near = 1 - static_cast<float>(std::abs(static_cast<int>(y_ - y))) / above_;
        float x = x_;
        if (y < y_ && s.kind < 4) x += (1 - near) * aside_;
        else if (y < y_ && s.kind < 8) x -= (1 - near) * aside_;
        const float opacity = y > y_ ? near / 3 : i > 0 ? near + 1 / static_cast<float>(i + 2) : near;

        const std::size_t item = screen_.item_by_id(static_cast<i32>(i));
        screen_.set_property(item, kPicture, static_cast<float>(kPictures[static_cast<std::size_t>(s.kind)]));
        screen_.set_property(item, kOpacity, std::clamp(opacity, 0.0f, 1.0f));
        screen_.set_property(item, kX, x);
        screen_.set_property(item, kY, y);
        screen_.set_property(item, kScaleX, wide_ + near * (1 - wide_));
        screen_.set_property(item, kScaleY, high_ + near * (1 - high_));
        below = y;
    }
}

} // namespace txrd2r
