#include "menu/tap_targets.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace txrd2r {

namespace {
TapTargets* g_targets = nullptr;

constexpr float kSlack = 6;      // units around a choice
constexpr int kPatience = 24;    // frames for the cursor to follow a press; lists slide
constexpr int kMostSteps = 40;
constexpr float kScreenAcross = 640;
const char kAnywhere = 0;        // its address stands for a message

// One under the other, all from the same left edge.
bool is_list(const std::vector<TapPlace>& places)
{
    return places.size() > 1 && std::ranges::all_of(places, [&](const TapPlace& p) { return std::fabs(p.x0 - places[0].x0) < 2 && (&p == &places[0] || std::fabs(p.y0 - places[0].y0) > 2); });
}
} // namespace

TapTargets* tap_targets() { return g_targets; }
void set_tap_targets(TapTargets* targets) { g_targets = targets; }

void TapTargets::offer(const void* who, int current, std::vector<TapPlace> places, bool over, bool at_once, u16 confirm)
{
    if (current < 0 || static_cast<std::size_t>(current) >= places.size()) return;
    offers_.push_back({who, current, std::move(places), over, at_once, confirm});
}

void TapTargets::offer_anywhere() { offers_.push_back({&kAnywhere, 0, {{-1e6f, -1e6f, 1e6f, 1e6f}}, true, true, kPadCross}); }

const TapTargets::Offer* TapTargets::find(const void* who) const
{
    const auto at = std::ranges::find(offers_, who, &Offer::who);
    return at == offers_.end() ? nullptr : &*at;
}

void TapTargets::tap(float x, float y)
{
    forget();
    const bool over = std::ranges::any_of(offers_, &Offer::over);
    const Offer* on = nullptr;
    int index = -1;
    float nearest = 1e9f;
    // First what is under the finger, then the line of a list: its frame may mark only the start of it.
    for (const bool lines : {false, true}) {
        if (on) break;
        for (const Offer& o : offers_) {
            if (o.over != over || (lines && !is_list(o.places))) continue;
            for (std::size_t i = 0; i < o.places.size(); ++i) {
                TapPlace p = o.places[i];
                const float far = std::hypot((p.x0 + p.x1) / 2 - x, (p.y0 + p.y1) / 2 - y);
                if (lines) p.x0 = 0, p.x1 = kScreenAcross;
                if (o.places[i].empty() || !p.holds(x, y, lines ? 0 : kSlack) || far >= nearest) continue;
                nearest = far;
                on = &o;
                index = static_cast<int>(i);
            }
        }
    }
    if (!on) return;
    confirm_with_ = on->confirm;
    if (index == on->current) {
        confirm_ = true;
        return;
    }
    who_ = on->who;
    wanted_ = index;
    from_ = -1;
    wait_ = steps_ = 0;
    then_confirm_ = on->at_once;
    other_way_ = gap_ = false;
}

u16 TapTargets::next_buttons()
{
    if (std::exchange(confirm_, false)) return confirm_with_;
    if (!who_ || std::exchange(gap_, false)) return 0;
    const Offer* o = find(who_);
    if (!o || static_cast<std::size_t>(wanted_) >= o->places.size()) {
        forget();
        return 0;
    }
    if (o->current == wanted_) {
        confirm_ = then_confirm_;
        who_ = nullptr;
        return 0;
    }
    if (o->current == from_ && wait_ > 0) {
        --wait_;
        return 0;
    }
    // The cursor didn't follow: this page goes the other way, or the choice can't be had.
    if (o->current == from_) {
        if (other_way_) {
            forget();
            return 0;
        }
        other_way_ = true;
    }
    if (++steps_ > kMostSteps) {
        forget();
        return 0;
    }
    from_ = o->current;
    wait_ = kPatience;
    gap_ = true;
    const TapPlace &a = o->places[static_cast<std::size_t>(o->current)], &b = o->places[static_cast<std::size_t>(wanted_)];
    const float across = (b.x0 + b.x1 - a.x0 - a.x1) / 2, down = (b.y0 + b.y1 - a.y0 - a.y1) / 2;
    const bool same_row = std::fabs(down) < std::max(4.0f, std::min(a.y1 - a.y0, b.y1 - b.y0) / 2);
    const bool on = wanted_ > o->current;
    if (same_row != other_way_) return (same_row ? across > 0 : on) ? kPadRight : kPadLeft;
    return (same_row ? on : down > 0) ? kPadDown : kPadUp;
}

} // namespace txrd2r
