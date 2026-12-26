// The hidden save editor (docs/dev/APP.md "Save editor").
#include "game/career.hpp"
#include "game/save_edit.hpp"
#include "test.hpp"

#include <set>
#include <vector>

using namespace txrd2r;

namespace {

SaveState new_game(bool with_car)
{
    SaveState save;
    save.start_conquest("TEST");
    if (with_car) save.buy_car(12, 0, 0, true);
    return save;
}

std::set<u32> differences(const SaveState& a, const SaveState& b)
{
    std::set<u32> at;
    for (u32 i = 0; i < kSaveStateSize; ++i)
        if (a.bytes()[i] != b.bytes()[i]) at.insert(i);
    return at;
}

} // namespace

TXRD2R_TEST(save_edit_writes_what_was_changed_and_nothing_else)
{
    const SaveState before = new_game(true);
    SaveState save = before;
    SaveEdit nothing(save);
    nothing.apply(save);
    CHECK(save.bytes() == before.bytes());

    SaveEdit edit(save);
    CHECK(edit.value(SaveEdit::kMoney) == static_cast<int>(SaveState::kStartMoney));
    CHECK(edit.step(SaveEdit::kMoney, 1, true));
    CHECK(edit.step(SaveEdit::kFans, 1, true));
    CHECK(edit.step(SaveEdit::kLevel, 1, false));
    CHECK(edit.step(SaveEdit::kWear, 1, true));
    CHECK(edit.step(SaveEdit::kDolls, 1, false));
    CHECK(save.bytes() == before.bytes()); // not before it is applied
    edit.apply(save);
    CHECK(save.money() == SaveState::kStartMoney + 10000);
    CHECK(save.fans() == 1000);
    CHECK(save.garage_car(0).wear == 10.0f);
    for (int doll = 0; doll < SaveState::kDollCount; ++doll) CHECK(save.has_doll(doll));
    CHECK(!save.weather_is_set());
    CHECK(SaveEdit(save).value(SaveEdit::kLevel) == 2);
    const u32 wear = SaveState::kGarageRecords + SaveState::kCarRecordBytes * static_cast<u32>(save.garage_slots()[0]) + 0xC8;
    for (const u32 at : differences(before, save)) {
        const auto in = [&](u32 word) { return at >= word && at < word + 4; };
        CHECK(in(SaveState::kMoneyOffset) || in(0xD6C) || in(0xD0B4) || in(wear) || in(SaveState::kDolls));
    }
}

TXRD2R_TEST(save_edit_stops_at_the_ends)
{
    SaveState save = new_game(false);
    SaveEdit edit(save);
    CHECK(!edit.step(SaveEdit::kFans, -1, false));
    CHECK(!edit.can_change(SaveEdit::kWear) && !edit.step(SaveEdit::kWear, 1, false));
    for (int i = 0; i < 2000; ++i) edit.step(SaveEdit::kMoney, 1, true);
    CHECK(edit.value(SaveEdit::kMoney) == SaveEdit::kMostMoney);
    for (int i = 0; i < 30; ++i) edit.step(SaveEdit::kLevel, 1, false);
    edit.apply(save);
    CHECK(save.money() == static_cast<u32>(SaveEdit::kMostMoney));
    CHECK(SaveEdit(save).value(SaveEdit::kLevel) == 20);

    save.add_money(SaveState::kMoneyCap); // richer than the editor makes anyone: that isn't taken away
    SaveEdit rich(save);
    CHECK(!rich.step(SaveEdit::kMoney, 1, true));
    CHECK(rich.value(SaveEdit::kMoney) == static_cast<int>(save.money()));
}

TXRD2R_TEST(save_edit_opens_with_its_buttons_only)
{
    using enum MenuCode;
    const auto opens = [](const std::vector<MenuCode>& codes) {
        SaveEditCode code;
        bool open = false;
        for (const MenuCode c : codes) {
            open = code.next(c);
            code.next(None); // the button is let go
        }
        return open;
    };
    CHECK(opens({Up, Up, Down, Down, Left, Right, Left, Right, Start}));
    CHECK(opens({Left, Up, Up, Up, Down, Down, Left, Right, Left, Right, Start}));
    CHECK(opens({Up, Up, Down, Up, Up, Down, Down, Left, Right, Left, Right, Start}));
    CHECK(!opens({Up, Up, Down, Down, Left, Right, Left, Start}));
    CHECK(!opens({Up, Up, Down, Down, Left, Right, Left, Right, Confirm}));
    CHECK(!opens({Start}));
}
