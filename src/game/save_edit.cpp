#include "game/save_edit.hpp"

#include "game/career.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <utility>

namespace txrd2r {

namespace {

constexpr u32 kFansOffset = 0xD6C, kLevelPoints = 0xD0B4, kWearOffset = 0xC8;

struct Range {
    int least, most, small, large;
};
constexpr std::array<Range, SaveEdit::kRows> kRanges{{
    {0, SaveEdit::kMostMoney, 100, 10000},
    {0, SaveEdit::kMostFans, 10, 1000},
    {1, 20, 1, 5},
    {0, 100, 1, 10},
    {0, SaveState::kDollCount, SaveState::kDollCount, SaveState::kDollCount},
}};

constexpr std::array<MenuCode, 9> kCode{MenuCode::Up,   MenuCode::Up,    MenuCode::Down, MenuCode::Down, MenuCode::Left,
                                        MenuCode::Right, MenuCode::Left, MenuCode::Right, MenuCode::Start};

} // namespace

SaveEdit::SaveEdit(const SaveState& save)
{
    const std::vector<u8> car = save.driven_record();
    has_car_ = !car.empty();
    before_[kMoney] = static_cast<int>(save.money());
    before_[kFans] = save.fans();
    before_[kLevel] = Career::level(static_cast<int>(save.word(kLevelPoints)));
    before_[kWear] = has_car_ ? static_cast<int>(std::lround(std::clamp(SaveState::record_car(car).wear, 0.0f, 100.0f))) : 0;
    for (int doll = 0; doll < SaveState::kDollCount; ++doll) before_[kDolls] += save.has_doll(doll);
    now_ = before_;
}

bool SaveEdit::step(Row row, int by, bool large)
{
    if (!can_change(row) || by == 0) return false;
    const Range& r = kRanges[row];
    // The player's own value may lie beyond the end, and the dolls that are there stay.
    const int least = row == kDolls ? before_[row] : std::min(r.least, before_[row]), most = std::max(r.most, before_[row]);
    const int to = std::clamp(now_[row] + by * (large ? r.large : r.small), least, most);
    return std::exchange(now_[row], to) != to;
}

void SaveEdit::apply(SaveState& save) const
{
    if (changed(kMoney)) save.set_word(SaveState::kMoneyOffset, static_cast<u32>(now_[kMoney]));
    if (changed(kFans)) save.set_word(kFansOffset, static_cast<u32>(now_[kFans]));
    if (changed(kLevel)) save.set_word(kLevelPoints, static_cast<u32>(Career::points_for(now_[kLevel])));
    if (changed(kWear)) {
        const u32 wear = std::bit_cast<u32>(static_cast<float>(now_[kWear]));
        for (u32 i = 0; i < 4; ++i) save.set_driven_record_byte(kWearOffset + i, static_cast<u8>(wear >> (8 * i)));
    }
    if (changed(kDolls))
        for (int doll = 0; doll < SaveState::kDollCount; ++doll) save.add_doll(doll);
}

bool SaveEditCode::next(MenuCode code)
{
    if (code == MenuCode::None) return false;
    // A third UP still leaves two to go on from.
    if (code != kCode[at_]) at_ = code != MenuCode::Up ? 0 : at_ == 2 ? 2 : 1;
    else ++at_;
    if (at_ < kCode.size()) return false;
    at_ = 0;
    return true;
}

} // namespace txrd2r
