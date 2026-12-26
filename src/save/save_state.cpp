#include "save/save_state.hpp"

#include <cstring>

#include <algorithm>
#include <array>
#include <bit>

namespace txrd2r {

namespace {

// frontend.md §6.2: GAME CONFIG rows in screen order and where each switch lives.
constexpr u32 kSwitchOffsets[9] = {0x24, 0x18, 0x14, 0x10, 0x20, 0x0C, 0x04, 0x1C, 0x00};
constexpr u32 kPlayerOffset = 0x34;
constexpr u32 kPlayerSize = 0x58;
constexpr u32 kMapOffsets[3] = {0x00, 0x1A, 0x34};
constexpr u32 kAnalogOffset = 0x50;
constexpr u32 kStickOffset = 0x54;
constexpr u32 kStateOfRecord = 0xC4;
constexpr u8 kRivalState = 3;

} // namespace

bool SaveState::assign(std::vector<u8> bytes)
{
    if (bytes.size() != kSaveStateSize) return false;
    bytes_ = std::move(bytes);
    return true;
}

void SaveState::store_config(const SystemConfig& c)
{
    u8* base = bytes_.data() + kSystemConfigOffset;
    auto put32 = [&](u32 at, u32 v) {
        for (int i = 0; i < 4; ++i) base[at + i] = static_cast<u8>(v >> (8 * i));
    };
    for (int i = 0; i < 9; ++i) put32(kSwitchOffsets[i], c.game_switches[i]);
    base[0x08] = c.ca_sign;
    base[0x28] = c.view;
    base[0x29] = c.view_point;
    base[0x2C] = c.bgm_volume;
    base[0x2D] = c.se_volume;
    put32(0x30, c.window);
    for (int p = 0; p < 2; ++p) {
        const u32 at = kPlayerOffset + kPlayerSize * p;
        for (int m = 0; m < 3; ++m) std::copy(c.players[p].maps[m].begin(), c.players[p].maps[m].end(), base + at + kMapOffsets[m]);
        put32(at + kAnalogOffset, c.players[p].analog_buttons);
        put32(at + kStickOffset, c.players[p].stick_accel);
    }
}

SystemConfig SaveState::load_config() const
{
    const u8* base = bytes_.data() + kSystemConfigOffset;
    auto get32 = [&](u32 at) {
        return u32(base[at]) | u32(base[at + 1]) << 8 | u32(base[at + 2]) << 16 | u32(base[at + 3]) << 24;
    };
    SystemConfig c;
    for (int i = 0; i < 9; ++i) c.game_switches[i] = get32(kSwitchOffsets[i]) ? 1 : 0;
    c.ca_sign = std::min<u8>(base[0x08], 2);
    c.view = std::min<u8>(base[0x28], 1);
    c.view_point = std::min<u8>(base[0x29], 4);
    c.bgm_volume = std::min<u8>(base[0x2C], 15);
    c.se_volume = std::min<u8>(base[0x2D], 15);
    c.window = get32(0x30) ? 1 : 0;
    for (int p = 0; p < 2; ++p) {
        const u32 at = kPlayerOffset + kPlayerSize * p;
        for (int m = 0; m < 3; ++m) {
            for (std::size_t b = 0; b < kButtonMapSize; ++b) {
                c.players[p].maps[m][b] = std::min<u8>(base[at + kMapOffsets[m] + b], kNoButton);
            }
        }
        c.players[p].analog_buttons = get32(at + kAnalogOffset) ? 1 : 0;
        c.players[p].stick_accel = get32(at + kStickOffset) ? 1 : 0;
    }
    return c;
}

void SaveState::clear_list(u32 at, int nodes)
{
    const u32 n = static_cast<u32>(nodes);
    for (u32 k = 0; k < n; ++k) {
        set_half(at + 4 * k, static_cast<i16>(k + 1 < n ? k + 1 : 0xFFFF));
        set_half(at + 4 * k + 2, static_cast<i16>(k));
    }
    const u32 ends = at + 4 * n;
    set_half(ends, 0);
    for (u32 k = 2; k < 8; k += 2) set_half(ends + k, -1);
    set_half(ends + 8, 0);
}

void SaveState::mend_old_save()
{
    const auto none = [&](u32 at, u32 bytes) { std::fill_n(bytes_.begin() + at, bytes, u8{0xFF}); };
    const auto no_car = [&](u32 at) {
        const std::vector<u8> r = empty_car_record();
        std::copy(r.begin(), r.end(), bytes_.begin() + at);
    };
    constexpr u8 kNoTitle = 20;
    for (u32 i = 0x17; i < 0x1B; ++i) bytes_[i] = kNoTitle;
    bytes_[0xCD0] = bytes_[0xCD1] = kNoTitle;
    bytes_[kWeatherSetting] = kWeatherAnew;
    set_word(kGarageLimit, kGarageSlots);
    clear_list(0x3958, 3);
    clear_list(0x4270, 4);
    none(0x5258, 5 * 24); // the parking areas
    none(0x52D0, 33 * 28);
    // the team at +0x566C and its car
    std::fill_n(bytes_.begin() + 0x566C, 0x18, u8{0});
    bytes_[0x566F] = 21;
    none(0x5674, 3);
    set_half(0x5678, 1);
    set_half(0x567A, 447);
    set_word(0x567C, 0xFFFFF);
    no_car(kTeamCar);
    no_car(0x575C); // the unknown driver
    std::fill_n(bytes_.begin() + 0x5834, 3, u8{0});
    bytes_[0x5837] = 4;
    for (const u32 box : {0x8EA8u, 0x8EA8u + 8140u}) clear_list(box, 127); // the letters
    set_half(0x8EA8 + 518, 1);                                                       // Mailbox::mended
}

void SaveState::reset_conquest()
{
    const auto zero = [&](u32 at, u32 bytes) { std::fill_n(bytes_.begin() + at, bytes, u8{0}); };
    const auto no_car = [&](u32 at) {
        const std::vector<u8> r = empty_car_record();
        std::copy(r.begin(), r.end(), bytes_.begin() + at);
    };
    zero(0x00, 0x17); // started, theater, a word, the name
    zero(0x1C, 0xCD0 - 0x1C); // what was driven and won: all told, today, this week, this stage
    zero(0xCD4, 4);
    bytes_[kWeather] = 0;
    zero(0xCDC, 4);
    zero(0xCE4, 11 * 4);
    set_word(kDayOffset, 1);
    bytes_[kNight] = 0;
    zero(0xD18, 21 * 4);
    zero(0xD6C, 4);
    set_word(kMoneyOffset, kStartMoney);
    clear_list(kGarageNodes, kGarageSlots);
    set_word(kCurrentCar, 0xFFFFFFFFu); // ours: the game writes 0 and never looks while there is no car
    no_car(kCurrentCar + 4);
    for (const u32 set : {kReturnableOffset, kStockOffset, kSpecialStockOffset}) zero(set, 36);
    clear_list(kUsedNodes, kUsedSlots);
    for (int place = 0; place < kUsedSlots; ++place) set_used_days(place, 0);
    zero(kPartsOnSale, 100);
    zero(kPartCounts, 782);
    zero(kPartOwnedBits, 100);
    zero(kUnlockedCourses, 8);
    for (u32 i = 0; i < 357; ++i) zero(0x49CC + 6 * i, 5);
    zero(0x5254, 4);
    zero(0x5838, 12);
    zero(0x6AB4, 4 + 40); // the news, and which there were
    zero(0x6AE0, 9144);   // the posts
    zero(0x8E98, 16);     // which mail there was
    zero(0xCE40, 7 * 4);
    zero(0xCE5C, 488);
    zero(0xD044, 6 * 4);
    zero(0xD05C, 22 * 4 + 4);
    clear_list(kEventList, kEvents);
    mend_old_save();
}

bool SaveState::same_but_time(const std::vector<u8>& a, const std::vector<u8>& b)
{
    constexpr std::ptrdiff_t kTime = kPlayTime;
    return a.size() == b.size() && a.size() >= kPlayTime + 4 && std::equal(a.begin(), a.begin() + kTime, b.begin()) &&
           std::equal(a.begin() + kTime + 4, a.end(), b.begin() + kTime + 4);
}

SaveState::Totals SaveState::totals() const
{
    const Tally all = battles();
    return {all.won, all.lost, std::bit_cast<float>(word(0xC80)), std::bit_cast<float>(word(0xC84)),
            word(0xC74), word(0xC78), word(0xC7C), word(kPlayTime), word(0xD6C)};
}

std::optional<SaveState::Prize> SaveState::prize(int number) const
{
    const u32 n = static_cast<u32>(number);
    if (number < 0 || number >= kPrizes || (word(kPrizesWon + n / 32 * 4) >> (n % 32) & 1u) == 0) return std::nullopt;
    const u32 at = kPrizeRecords + 12 * n;
    return Prize{bytes_[at] == 1, static_cast<i32>(word(at + 4)), static_cast<i32>(word(at + 8))};
}

int SaveState::prizes_won() const
{
    int n = 0;
    for (int i = 0; i < kPrizes; ++i) n += prize(i).has_value();
    return n;
}

void SaveState::start_conquest(const std::string& name)
{
    // 0x23B390
    const std::string before = player_name();
    reset_conquest();
    set_word(0, 1);
    const std::string& now = name.empty() ? before : name;
    for (u32 i = 0; i + 1 < kPlayerNameSize && i < now.size(); ++i) bytes_[kPlayerNameOffset + i] = static_cast<u8>(now[i]);
    add_event({kEventNoCar, {}, {}, {}});
}

std::string SaveState::player_name() const
{
    std::string s;
    for (u32 i = 0; i < kPlayerNameSize && bytes_[kPlayerNameOffset + i]; ++i)
        s += static_cast<char>(bytes_[kPlayerNameOffset + i]);
    return s;
}

std::vector<SaveState::Event> SaveState::events() const
{
    std::vector<Event> v;
    constexpr u32 kEnds = kEventList + 4 * kEvents;
    int node = half(kEnds + 4);
    for (int i = 0; i < half(kEnds + 8) && i < kEvents && node >= 0 && node < kEvents; ++i) {
        const int slot = half(kEventList + 4 * static_cast<u32>(node) + 2);
        if (slot < 0 || slot >= kEvents) break;
        const u32 at = kEventRecords + kEventBytes * static_cast<u32>(slot);
        const auto number = [&](u32 pair) {
            return word(at + 4 + 8 * pair) != 0 ? std::optional<int>(static_cast<i32>(word(at + 8 + 8 * pair))) : std::nullopt;
        };
        v.push_back({bytes_[at], number(0), number(1), number(2)});
        node = half(kEventList + 4 * static_cast<u32>(node));
    }
    return v;
}

std::optional<SaveState::Event> SaveState::first_event(u8 type) const
{
    for (const Event& e : events())
        if (e.type == type) return e;
    return std::nullopt;
}

SaveState::Paddock SaveState::paddock(int course, int rank) const
{
    Paddock out{};
    const u32 at = kPaddock + 28u * static_cast<u32>(course * kPaddockRanks + rank);
    for (u32 i = 0; i < out.size(); ++i) out[i] = static_cast<i32>(word(at + 4 * i));
    return out;
}
void SaveState::set_paddock(int course, int rank, const Paddock& drivers)
{
    const u32 at = kPaddock + 28u * static_cast<u32>(course * kPaddockRanks + rank);
    for (u32 i = 0; i < drivers.size(); ++i) set_word(at + 4 * i, static_cast<u32>(drivers[i]));
}

void SaveState::clear_events() { clear_list(kEventList, kEvents); }

void SaveState::add_event(const Event& e)
{
    constexpr u32 kEnds = kEventList + 4 * kEvents;
    const auto node_at = [](int node) { return kEventList + 4 * static_cast<u32>(node); };
    const auto sound = [](int node) { return node >= 0 && node < kEvents; };
    // a save without a list, such as the port's own before it wrote one
    if (half(kEnds + 8) == 0 && !(sound(half(kEnds)) && half(kEnds + 4) == -1)) clear_events();
    const int node = half(kEnds);
    u32 link = kEnds + 4;
    for (int i = 0; i < half(kEnds + 8) && sound(half(link)); ++i) link = node_at(half(link));
    if (!sound(node)) return; // 32 are waiting
    const int slot = half(node_at(node) + 2);
    if (!sound(slot)) return;
    set_half(kEnds, half(node_at(node)));
    set_half(node_at(node), -1);
    set_half(link, static_cast<i16>(node));
    set_half(kEnds + 8, static_cast<i16>(half(kEnds + 8) + 1));
    const u32 at = kEventRecords + kEventBytes * static_cast<u32>(slot);
    bytes_[at] = e.type;
    const std::array<std::optional<int>, 3> numbers{e.first, e.second, e.third};
    for (u32 i = 0; i < 3; ++i) {
        set_word(at + 4 + 8 * i, numbers[i] ? 1 : 0);
        set_word(at + 8 + 8 * i, static_cast<u32>(numbers[i].value_or(0)));
    }
}

void SaveState::remove_events(const std::function<bool(const Event&)>& which, bool all)
{
    std::vector<Event> left = events();
    if (all) {
        if (std::erase_if(left, which) == 0) return;
    } else {
        const auto it = std::find_if(left.begin(), left.end(), which);
        if (it == left.end()) return;
        left.erase(it);
    }
    clear_events();
    for (const Event& e : left) add_event(e);
}

void SaveState::remove_first_event(u8 type)
{
    remove_events([&](const Event& e) { return e.type == type; }, false);
}

std::optional<int> SaveState::meeting(int place) const
{
    for (const Event& e : events())
        if (e.type == kEventMeeting && e.first == place && e.second) return e.second;
    return std::nullopt;
}

void SaveState::drop_meeting(int place)
{
    remove_events([&](const Event& e) { return e.type == kEventMeeting && e.first == place; }, false);
}

void SaveState::drop_challenges(int driver)
{
    remove_events([&](const Event& e) { return e.type == kEventChallenge && e.third == driver; }, true);
}

bool SaveState::message_shown(int id) const
{
    if (id < 0 || id > 30) return true;
    return (bytes_[kShownMessagesOffset + static_cast<u32>(id) / 8] >> (id % 8)) & 1u;
}

int SaveState::stage_bonus(int stage) const
{
    if (stage < 1 || stage > 3) return 0;
    constexpr std::array<std::array<int, 3>, 2> kBonus{{{1500, 2500, 3500}, {3900, 6500, 9100}}};
    return kBonus[stage_marked(stage) ? 1 : 0][static_cast<std::size_t>(stage - 1)];
}

std::vector<int> SaveState::drivers_met_today() const
{
    constexpr int kRivals = 357;
    std::vector<int> met;
    for (int i = 0; i < std::clamp(static_cast<int>(word(0x5F8)), 0, kRivals); ++i) {
        const int driver = static_cast<i32>(word(0x64 + 4u * static_cast<u32>(i)));
        if (driver >= 0 && driver < kRivals) met.push_back(driver);
    }
    return met;
}

void SaveState::set_message_shown(int id)
{
    if (id >= 0 && id <= 30) bytes_[kShownMessagesOffset + static_cast<u32>(id) / 8] |= static_cast<u8>(1u << (id % 8));
}

void SaveState::add_money(u32 cp)
{
    const u64 m = static_cast<u64>(money()) + cp;
    set_word(kMoneyOffset, m > kMoneyCap ? kMoneyCap : static_cast<u32>(m));
}

void SaveState::spend_money(u32 cp) { set_word(kMoneyOffset, cp >= money() ? 0 : money() - cp); }

int SaveState::day() const
{
    // [C: a real save from the user's PCSX2 card, HUD "195 DAYS", holds 195 here as a 32-bit integer] (it was read as a
    // float before). [I] 1 when the save holds 0 (a new game's value isn't traced).
    const u32 d = word(kDayOffset);
    return d < 1 ? 1 : static_cast<int>(d);
}

bool SaveState::in_stock(int car) const
{
    if (car < 0 || car >= 288) return false;
    return (bytes_[kStockOffset + static_cast<u32>(car) / 8] >> (car % 8)) & 1u;
}

void SaveState::set_in_stock(int car, bool on)
{
    if (car < 0 || car >= 288) return;
    u8& b = bytes_[kStockOffset + static_cast<u32>(car) / 8];
    const u8 bit = static_cast<u8>(1u << (car % 8));
    b = on ? static_cast<u8>(b | bit) : static_cast<u8>(b & ~bit);
}

std::vector<int> SaveState::garage() const
{
    // frontend.md §12.3: nodes of (short next, short slot) from +0xD74, head +0xE40, count +0xE44.
    std::vector<int> cars;
    const int n = half(kGarageCount);
    int node = half(kGarageHead);
    for (int i = 0; i < n && i < kGarageSlots && node >= 0 && node < kGarageSlots; ++i) {
        const int slot = half(kGarageNodes + 4u * static_cast<u32>(node) + 2);
        if (slot < 0 || slot >= kGarageSlots) break;
        cars.push_back(half(kGarageRecords + kCarRecordBytes * static_cast<u32>(slot) + 8));
        node = half(kGarageNodes + 4u * static_cast<u32>(node));
    }
    return cars;
}

std::vector<u8> SaveState::garage_record(int position) const
{
    const std::vector<int> slots = garage_slots();
    if (position < 0 || position >= static_cast<int>(slots.size())) return {};
    const u32 rec = kGarageRecords + kCarRecordBytes * static_cast<u32>(slots[static_cast<std::size_t>(position)]);
    return std::vector<u8>(bytes_.begin() + rec, bytes_.begin() + rec + kCarRecordBytes);
}

void SaveState::borrow_car(const std::vector<u8>& record)
{
    if (record.size() < kCarRecordBytes || bytes_.size() < kBorrowedCar + kCarRecordBytes) return;
    std::copy_n(record.begin(), kCarRecordBytes, bytes_.begin() + kBorrowedCar);
    bytes_[kBorrowedCar + kStateOfRecord] = kRivalState;
    set_current_car(-1);
}

bool SaveState::borrows_car() const
{
    return current_car() == -1 && bytes_.size() >= kBorrowedCar + kCarRecordBytes && bytes_[kBorrowedCar + kStateOfRecord] == kRivalState;
}

void SaveState::set_driven_record_byte(u32 offset, u8 value)
{
    if (!borrows_car()) set_garage_record_byte(current_car(), offset, value);
    else if (offset < kCarRecordBytes) bytes_[kBorrowedCar + offset] = value;
}

std::vector<u8> SaveState::driven_record() const
{
    if (!borrows_car()) return garage_record(current_car());
    return {bytes_.begin() + kBorrowedCar, bytes_.begin() + kBorrowedCar + kCarRecordBytes};
}

void SaveState::set_garage_record_byte(int position, u32 offset, u8 value)
{
    const std::vector<int> slots = garage_slots();
    if (position < 0 || position >= static_cast<int>(slots.size()) || offset >= kCarRecordBytes) return;
    const u32 rec = kGarageRecords + kCarRecordBytes * static_cast<u32>(slots[static_cast<std::size_t>(position)]);
    if (rec + offset < bytes_.size()) bytes_[rec + offset] = value;
}

std::vector<int> SaveState::garage_slots() const
{
    std::vector<int> slots;
    const int n = half(kGarageCount);
    int node = half(kGarageHead);
    for (int i = 0; i < n && i < kGarageSlots && node >= 0 && node < kGarageSlots; ++i) {
        const int slot = half(kGarageNodes + 4u * static_cast<u32>(node) + 2);
        if (slot < 0 || slot >= kGarageSlots) break;
        slots.push_back(slot);
        node = half(kGarageNodes + 4u * static_cast<u32>(node));
    }
    return slots;
}

void SaveState::reorder_garage(const std::vector<int>& slots)
{
    const std::vector<int> old = garage_slots();
    if (old.size() != slots.size()) return;
    const int current = current_car();
    const int current_slot = current >= 0 && current < static_cast<int>(old.size()) ? old[static_cast<std::size_t>(current)] : -1;
    int node = half(kGarageHead);
    for (std::size_t i = 0; i < slots.size() && node >= 0 && node < kGarageSlots; ++i) {
        set_half(kGarageNodes + 4u * static_cast<u32>(node) + 2, static_cast<i16>(slots[i]));
        if (slots[i] == current_slot) set_current_car(static_cast<int>(i));
        node = half(kGarageNodes + 4u * static_cast<u32>(node));
    }
}

std::vector<u8> empty_car_record()
{
    std::vector<u8> r(SaveState::kCarRecordBytes, 0);
    // the set-up, SETTINGS' DEFAULT values: +0x52 initial torque and LSD, +0x56 TCS and ABS, +0x64 the brakes, +0x69 the
    // torque balance's ratio
    r[0x3E] = 2; // the lights' colour
    for (std::size_t i = 0x52; i < 0x56; ++i) r[i] = 2;
    r[0x56] = 3;
    r[0x57] = 7;
    r[0x64] = r[0x65] = 5;
    r[0x69] = 10;
    for (std::size_t i = 0x6C; i < 0x7C; ++i) r[i] = 0xFF;
    for (std::size_t block = 0x7C; block < 0xBC; block += 32)
        for (std::size_t k = 0; k < 5; ++k) {
            r[block + 6 * k] = 360 & 0xFF;
            r[block + 6 * k + 1] = 360 >> 8;
            r[block + 6 * k + 4] = r[block + 6 * k + 5] = 0xFF;
        }
    for (std::size_t i = 0xBD; i < 0xC3; ++i) r[i] = 10; // the plate's six characters: blank
    return r;
}

bool SaveState::buy_car(int car, int colour, u32 price, bool make_current)
{
    std::vector<u8> r = empty_car_record();
    r[0] = static_cast<u8>(colour);
    r[1] = static_cast<u8>(colour >> 8);
    r[8] = static_cast<u8>(car);
    r[9] = static_cast<u8>(car >> 8);
    for (std::size_t i = 0; i < 4; ++i) r[0xD4 + i] = static_cast<u8>(price >> (8 * i));
    return buy_car(r, make_current);
}

bool SaveState::add_car(const std::vector<u8>& record)
{
    if (record.size() < kCarRecordBytes) return false;
    const int car = record[8] | record[9] << 8;
    const int n = half(kGarageCount);
    if (n < 0 || n >= kGarageSlots) return false;
    // PLACEHOLDER [I]: the original's free-slot search (0x23A450) and insert (0x23A240) aren't traced; ours takes the
    // lowest node / record slot no list node uses (node k uses slot k) and links it after the last node.
    std::vector<bool> used(kGarageSlots, false);
    {
        int node = half(kGarageHead);
        for (int i = 0; i < n && node >= 0 && node < kGarageSlots; ++i) {
            used[static_cast<std::size_t>(node)] = true;
            node = half(kGarageNodes + 4u * static_cast<u32>(node));
        }
    }
    int free_slot = 0;
    while (free_slot < kGarageSlots && used[static_cast<std::size_t>(free_slot)]) ++free_slot;
    if (free_slot >= kGarageSlots) return false;
    const u32 rec = kGarageRecords + kCarRecordBytes * static_cast<u32>(free_slot);
    std::copy_n(record.begin(), kCarRecordBytes, bytes_.begin() + rec);
    set_half(kGarageNodes + 4u * static_cast<u32>(free_slot), -1);
    set_half(kGarageNodes + 4u * static_cast<u32>(free_slot) + 2, static_cast<i16>(free_slot));
    if (n == 0) {
        set_half(kGarageHead, static_cast<i16>(free_slot));
    } else {
        int node = half(kGarageHead);
        for (int i = 0; i < n - 1; ++i) node = half(kGarageNodes + 4u * static_cast<u32>(node));
        set_half(kGarageNodes + 4u * static_cast<u32>(node), static_cast<i16>(free_slot));
    }
    set_half(kGarageCount, static_cast<i16>(n + 1));
    if (record[0xC4] == 2) {
        set_in_special_stock(car, false);
        set_in_stock(car, false);
    }
    return true;
}

bool SaveState::buy_car(const std::vector<u8>& record, bool make_current)
{
    const int n = half(kGarageCount);
    if (!add_car(record)) return false;
    set_word(kCarsBought, word(kCarsBought) + 1);
    bytes_[0x5680] |= 0x8;
    if (make_current) set_word(kCurrentCar, static_cast<u32>(n));
    // frontend.md §12.3 [I]: the purchase removes the "no car yet" event.
    remove_first_event(kEventNoCar);
    return true;
}

std::vector<u8> SaveState::team_car() const
{
    return {bytes_.begin() + kTeamCar, bytes_.begin() + kTeamCar + kCarRecordBytes};
}

void SaveState::set_team_car(const std::vector<u8>& record)
{
    if (record.size() == kCarRecordBytes) std::copy(record.begin(), record.end(), bytes_.begin() + kTeamCar);
}

SaveState::GarageCar SaveState::garage_car(int position) const { return record_car(garage_record(position)); }

SaveState::GarageCar SaveState::record_car(const std::vector<u8>& r)
{
    GarageCar g;
    if (r.size() < kCarRecordBytes) return g;
    const auto word_at = [&](std::size_t at) {
        return static_cast<u32>(r[at]) | static_cast<u32>(r[at + 1]) << 8 | static_cast<u32>(r[at + 2]) << 16 |
               static_cast<u32>(r[at + 3]) << 24;
    };
    g.colour = static_cast<i16>(r[0] | r[1] << 8);
    g.car = static_cast<i16>(r[8] | r[9] << 8);
    const u32 wear = word_at(0xC8), mileage = word_at(0xCC);
    std::memcpy(&g.wear, &wear, 4);
    std::memcpy(&g.mileage, &mileage, 4);
    g.state = r[0xC4];
    g.engine = r[0x0A];
    g.deduction = static_cast<i32>(word_at(0xD0));
    g.paid = word_at(0xD4);
    return g;
}

bool SaveState::remove_car(int position)
{
    // PLACEHOLDER [I]: the original's removal isn't traced; ours unlinks the node and keeps the order.
    const int n = half(kGarageCount);
    if (position < 0 || position >= n) return false;
    int prev = -1, node = half(kGarageHead);
    for (int i = 0; i < position; ++i) {
        prev = node;
        node = half(kGarageNodes + 4u * static_cast<u32>(node));
    }
    const i16 next = half(kGarageNodes + 4u * static_cast<u32>(node));
    if (prev < 0) set_half(kGarageHead, next);
    else set_half(kGarageNodes + 4u * static_cast<u32>(prev), next);
    set_half(kGarageCount, static_cast<i16>(n - 1));
    const int cur = current_car();
    if (cur == position) set_word(kCurrentCar, static_cast<u32>(-1));
    else if (cur > position) set_word(kCurrentCar, static_cast<u32>(cur - 1));
    return true;
}

// ---- used-car stock (frontend.md §13) ----

bool SaveState::in_special_stock(int car) const
{
    if (car < 0 || car >= 264) return false;
    return (bytes_[kSpecialStockOffset + static_cast<u32>(car) / 8] >> (car % 8)) & 1u;
}

void SaveState::set_in_special_stock(int car, bool on)
{
    if (car < 0 || car >= 264) return;
    u8& b = bytes_[kSpecialStockOffset + static_cast<u32>(car) / 8];
    const u8 bit = static_cast<u8>(1u << (car % 8));
    b = on ? static_cast<u8>(b | bit) : static_cast<u8>(b & ~bit);
}

void SaveState::unlock_car(int car, bool special)
{
    if (car < 0 || car >= 288) return;
    bytes_[kReturnableOffset + static_cast<u32>(car) / 8] |= static_cast<u8>(1u << (car % 8));
    if (special) set_in_special_stock(car, true);
    else set_in_stock(car, true);
}

bool SaveState::returns_to_stock(int car) const
{
    if (car < 0 || car >= 264) return false;
    return (bytes_[kReturnableOffset + static_cast<u32>(car) / 8] >> (car % 8)) & 1u;
}

std::vector<SaveState::UsedCar> SaveState::used_cars() const
{
    std::vector<UsedCar> v;
    const int n = half(kUsedCount);
    int node = half(kUsedHead);
    for (int i = 0; i < n && i < kUsedSlots && node >= 0 && node < kUsedSlots; ++i) {
        const int slot = half(kUsedNodes + 4u * static_cast<u32>(node) + 2);
        if (slot < 0 || slot >= kUsedSlots) break;
        const u32 rec = kUsedRecords + kUsedRecordBytes * static_cast<u32>(slot);
        UsedCar c;
        c.colour = half(rec + 0);
        c.car = half(rec + 8);
        c.kind = bytes_[rec + kUsedKind];
        u32 w = word(rec + 0xC8);
        std::memcpy(&c.wear, &w, 4);
        w = word(rec + 0xCC);
        std::memcpy(&c.mileage, &w, 4);
        v.push_back(c);
        node = half(kUsedNodes + 4u * static_cast<u32>(node));
    }
    return v;
}

std::vector<u8> SaveState::used_record(int position) const
{
    const int n = half(kUsedCount);
    int node = half(kUsedHead);
    if (position < 0 || position >= n) return {};
    for (int i = 0; i < position && node >= 0 && node < kUsedSlots; ++i) node = half(kUsedNodes + 4u * static_cast<u32>(node));
    if (node < 0 || node >= kUsedSlots) return {};
    const int slot = half(kUsedNodes + 4u * static_cast<u32>(node) + 2);
    if (slot < 0 || slot >= kUsedSlots) return {};
    const auto first = bytes_.begin() + kUsedRecords + kUsedRecordBytes * static_cast<u32>(slot);
    return {first, first + kUsedRecordBytes};
}

void SaveState::clear_used_cars()
{
    for (int k = 0; k < kUsedSlots; ++k) { // node k has record slot k, all free
        set_half(kUsedNodes + 4u * static_cast<u32>(k), static_cast<i16>(k + 1 < kUsedSlots ? k + 1 : -1));
        set_half(kUsedNodes + 4u * static_cast<u32>(k) + 2, static_cast<i16>(k));
        set_used_days(k, 0);
    }
    set_half(kUsedFree, 0);
    set_half(kUsedHead, -1);
    set_half(kUsedCount, 0);
}

void SaveState::put_used_car(const std::vector<u8>& record)
{
    if (record.size() < kUsedRecordBytes) return;
    // Take the list apart, change it, and link it up again in the places' order (0x325F80 sorts it so)
    std::vector<int> nodes;
    int node = half(kUsedHead);
    for (int i = 0; i < half(kUsedCount) && node >= 0 && node < kUsedSlots; ++i) {
        nodes.push_back(node);
        node = half(kUsedNodes + 4u * static_cast<u32>(node));
    }
    const auto at = [&](int n) {
        const int slot = std::clamp<int>(half(kUsedNodes + 4u * static_cast<u32>(n) + 2), 0, kUsedSlots - 1);
        return kUsedRecords + kUsedRecordBytes * static_cast<u32>(slot);
    };
    const auto place = [&](int n) { return static_cast<std::int8_t>(bytes_[at(n) + kUsedPlace]); };
    auto here = std::find_if(nodes.begin(), nodes.end(), [&](int n) { return place(n) == static_cast<std::int8_t>(record[kUsedPlace]); });
    if (here == nodes.end()) {
        const int unused = half(kUsedFree);
        if (unused < 0 || unused >= kUsedSlots || nodes.size() >= static_cast<std::size_t>(kUsedSlots)) return;
        set_half(kUsedFree, half(kUsedNodes + 4u * static_cast<u32>(unused)));
        here = nodes.insert(nodes.end(), unused);
    }
    std::copy_n(record.begin(), kUsedRecordBytes, bytes_.begin() + at(*here));
    std::stable_sort(nodes.begin(), nodes.end(), [&](int a, int b) { return place(a) < place(b); });
    set_half(kUsedHead, static_cast<i16>(nodes.front()));
    for (std::size_t i = 0; i < nodes.size(); ++i)
        set_half(kUsedNodes + 4u * static_cast<u32>(nodes[i]), static_cast<i16>(i + 1 < nodes.size() ? nodes[i + 1] : -1));
    set_half(kUsedCount, static_cast<i16>(nodes.size()));
}

bool SaveState::take_used_car(int position)
{
    const int n = half(kUsedCount);
    if (position < 0 || position >= n) return false;
    int prev = -1, node = half(kUsedHead);
    for (int i = 0; i < position; ++i) {
        prev = node;
        node = half(kUsedNodes + 4u * static_cast<u32>(node));
    }
    const i16 next = half(kUsedNodes + 4u * static_cast<u32>(node));
    if (prev < 0) set_half(kUsedHead, next);
    else set_half(kUsedNodes + 4u * static_cast<u32>(prev), next);
    // the node goes to the front of the free list
    set_half(kUsedNodes + 4u * static_cast<u32>(node), half(kUsedFree));
    set_half(kUsedFree, static_cast<i16>(node));
    set_half(kUsedCount, static_cast<i16>(n - 1));
    return true;
}

} // namespace txrd2r
