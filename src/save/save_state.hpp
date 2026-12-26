// The save state: the block the original keeps everything worth saving in (0x314C00 returns it), and what a SYS
// save writes whole (docs/formats/memcard.md §4).
//
// What isn't modelled is kept as it is, so a save loaded from a real card goes back out unchanged apart from what was
// played. PLACEHOLDER: outside the Conquest and the settings a fresh state has zeros where the original has its own
// start values.
#pragma once

#include "base/bytes.hpp"
#include "game/system_config.hpp"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

inline constexpr u32 kSaveStateSize = 0x21E28;
inline constexpr u32 kSystemConfigOffset = 0x21D40;
inline constexpr u32 kSystemConfigSize = 0xE8;

// A car record without a car, as the game makes it (0x186A80; frontend.md §12.3a): SaveState::kCarRecordBytes long.
std::vector<u8> empty_car_record();

class SaveState {
public:
    SaveState() : bytes_(kSaveStateSize, 0) {}

    const std::vector<u8>& bytes() const { return bytes_; }
    // Replaces the whole state, for a load. False (and nothing changed) if the size isn't the save state's.
    bool assign(std::vector<u8> bytes);

    // Writes the settings' fields into the state; bytes between them are left alone.
    void store_config(const SystemConfig& c);
    // Reads them back. Out-of-range values (a damaged or foreign save) are clamped to what the menus can show.
    SystemConfig load_config() const;

    // Conquest (frontend.md §9, 0x23B390): word +0 is 1 once a game was started (the main menu's CONTINUE looks
    // at it, §4.3); +0x0C holds the player's name, 11 bytes with the terminating 0.
    bool conquest_started() const { return word(0) == 1; }
    // What is left to do is the event list and the dealers' cars (game/new_day.hpp).
    void start_conquest(const std::string& name);
    // 0x23C730: everything of the Conquest goes back to the start.
    void reset_conquest();
    // The part of that which isn't zero and which saves the port made before it had the day's events lack.
    void mend_old_save();
    std::string player_name() const;

    static constexpr u32 kPlayerNameOffset = 0x0C, kPlayerNameSize = 11;

    // frontend.md §10.2 [I]: word +4 or bit 2 of +0xCD4 opens the KAIDO THEATER (page 12's 8-icon bar).
    bool theater_open() const { return word(4) != 0 || (bytes_[0xCD4] & 4u) != 0; }

    // The list of things to tell (frontend.md §10.2): 32 records from +0xD0B8 + 0x8C, 28 bytes each: a type, then three
    // pairs of a mark and a number.
    struct Event {
        u8 type = 0;
        std::optional<int> first, second, third;
    };
    static constexpr u8 kEventMeeting = 2, kEventChallenge = 3, kEventUsedCar = 6, kEventRace = 7, kEventNoCar = 9, kEventMessage = 10, kEventNone = 11;
    static constexpr u32 kEventList = 0xD0B8, kEventRecords = kEventList + 0x8C, kEventBytes = 28;
    static constexpr int kEvents = 32;
    std::vector<Event> events() const;
    bool has_event(u8 type) const { return first_event(type).has_value(); }
    std::optional<Event> first_event(u8 type) const;
    void add_event(const Event& e); // 0x22DBA0
    void remove_first_event(u8 type);
    void clear_events();
    // A rival who waits for the player somewhere in the menus today (specs/team.md §4), and where.
    static constexpr int kMetAtDealer = 0, kMetAtGoPass = 1, kMetAtParts = 2;
    std::optional<int> meeting(int place) const; // who is first there
    void drop_meeting(int place);
    void drop_challenges(int driver); // the races agreed with a driver

    // Money, stock and garage (frontend.md §12.2-12.3).
    static constexpr u32 kMoneyOffset = 0xD70, kDayOffset = 0xD10, kStockOffset = 0x3BE0;
    static constexpr u32 kGarageNodes = 0xD74, kGarageHead = 0xE40, kGarageCount = 0xE44, kGarageRecords = 0xE48;
    static constexpr u32 kCurrentCar = 0x387C, kCarsBought = 0xC1C, kCarRecordBytes = 216;
    static constexpr int kGarageSlots = 50; // [I] records fit from +0xE48 up to +0x387C
    static constexpr u32 kStartMoney = 2000; // the Conquest reset 0x23C730
    static constexpr u32 kMoneyCap = 999999999;
    u32 money() const { return word(kMoneyOffset); }
    void add_money(u32 cp);   // 0x2900F0
    void spend_money(u32 cp); // 0x290140
    // The day counter (32-bit integer +0xD10; checked on a real save). [I] 1 when the save holds 0.
    int day() const;
    bool in_stock(int car) const;
    void set_in_stock(int car, bool on);
    // The garage's cars in list order (car ids), the current car's position (−1: none).
    std::vector<int> garage() const;
    // +0x3878 says how many cars it holds (50; an old save of the port has 0 and then holds as many).
    static constexpr u32 kGarageLimit = 0x3878;
    int garage_limit() const
    {
        const int limit = static_cast<i32>(word(kGarageLimit));
        return limit > 0 ? limit : kGarageSlots;
    }
    bool garage_full() const { return half(kGarageCount) >= garage_limit(); }
    int current_car() const { return static_cast<i32>(word(kCurrentCar)); }
    // 0x290F90 / 0x23A0D0: a bought car's record goes to the end of the list. Only a car in state 2 leaves the stock, an
    // ordinary one stays on sale. False if the garage is full. Pages use buy_record() (game/car_record.hpp).
    bool buy_car(const std::vector<u8>& record, bool make_current);
    bool add_car(const std::vector<u8>& record); // 0x23A0D0 alone: a car that is not bought
    bool buy_car(int car, int colour, u32 price, bool make_current); // a record with nothing else in it
    // A garage car with the record fields the price modes read (frontend.md §12.2).
    struct GarageCar {
        int car = -1;
        int colour = 0;
        float wear = 0;    // record +0xC8, 0-100 [I: wear / mileage]
        float mileage = 0; // record +0xCC, km (PLAYER'S CAR shows it / 1.609 as miles, frontend.md §15.4)
        int state = 0;     // record +0xC4: 0 NORMAL, 1 REALITY, 2 SPECIAL, 3 RIVAL (STATE CAR, frontend.md §15.7)
        int engine = 0;    // record +0x0A: 0 STRAIGHT-LINE, 1 V-LINE, 2 HORIZONTAL, 3 RE (§15.7)
        i32 deduction = 0; // record +0xD0: STATE CAR shows it as "Days Since Purchase" (frontend.md §15.7)
        u32 paid = 0;      // record +0xD4
    };
    // parts.md §3: the player's parts, a signed count per part id at +0x4650 and an owned bit per id at +0x4960
    // [C: a real save against the real game's PARTS sheet].
    static constexpr u32 kPartCounts = 0x4650, kPartOwnedBits = 0x4960;
    int part_count(int id) const
    {
        return id >= 0 && kPartCounts + static_cast<u32>(id) < bytes_.size()
                   ? static_cast<int>(static_cast<std::int8_t>(bytes_[kPartCounts + static_cast<u32>(id)]))
                   : 0;
    }
    bool part_owned(int id) const
    {
        const u32 at = kPartOwnedBits + 4u * static_cast<u32>(id >> 5);
        return id >= 0 && at + 4 <= bytes_.size() && ((word(at) >> (id & 31)) & 1u) != 0;
    }
    // parts.md §3: sets a part's count, 0-99, and its owned bit (set while the count is above 0) [C: 0x239C80, 0x239BF0].
    static constexpr int kMaxPartCount = 99;
    void set_part_count(int id, int n)
    {
        if (id < 0 || kPartCounts + static_cast<u32>(id) >= bytes_.size()) return;
        bytes_[kPartCounts + static_cast<u32>(id)] = static_cast<u8>(static_cast<std::int8_t>(std::clamp(n, 0, kMaxPartCount)));
        const u32 at = kPartOwnedBits + 4u * static_cast<u32>(id >> 5);
        if (at + 4 > bytes_.size()) return;
        const u32 bit = 1u << (id & 31);
        set_word(at, n > 0 ? (word(at) | bit) : (word(at) & ~bit));
    }
    // The courses TEST RUN may use, a bit each (frontend.md §21.3): 0-10 the long ones, 11-18 the short. The event list
    // opens courses 0 and 1 with no condition, so they are open in any save.
    static constexpr u32 kUnlockedCourses = 0x49C4, kFirstCourses = 0x3;
    u32 unlocked_courses() const { return word(kUnlockedCourses) | kFirstCourses; }
    // What tonight has marked on a long course, bits 1-7 for its seven corners (progress.md §4); nothing by day.
    static constexpr u32 kNightCourses = 0xCE4;
    static constexpr int kNightCourseCount = 11;
    u32 night_marks(int course) const { return night() && course >= 0 && course < kNightCourseCount ? word(kNightCourses + 4 * static_cast<u32>(course)) : 0; }
    // The course selection (frontend.md §23.3): the long courses whose movie has been shown, a bit each; night; and the
    // day's weather, 0 fine [I].
    static constexpr u32 kShownCourses = 0x49C8, kNight = 0xD14, kWeather = 0xCD8;
    // How a day's weather is come by: 0 to 3 always that one, 4 by the season's chance. (0x23A700)
    static constexpr u32 kWeatherSetting = 0xCE0;
    static constexpr u8 kWeatherAnew = 4;
    bool course_shown(int course) const { return (word(kShownCourses) >> course & 1u) != 0; }
    void set_course_shown(int course) { set_word(kShownCourses, word(kShownCourses) | 1u << course); }
    // What the menus tell about the player (specs/progress.md §5): the two titles of the week, the fans, the five stages'
    // marks (stage 1 to 5) and the reward for one, in thousands (0x23A650), and the rival of the last letter of challenge.
    std::array<int, 2> titles() const { return {bytes_[0x17], bytes_[0x18]}; }
    int fans() const { return static_cast<i32>(word(0xD6C)); }
    // The other figures of PLAYER STATS (frontend.md §28); speeds and ways in km.
    struct Totals {
        int won = 0, lost = 0;
        float top_speed = 0, distance = 0;
        u32 corner_points = 0, earned = 0, spent = 0, play_frames = 0, fans = 0;
    };
    Totals totals() const;
    // The time played: one more for every frame of the menus and the races.
    static constexpr u32 kPlayTime = 0x21E24;
    // Whether the two saves differ in nothing else, which never stands still.
    static bool same_but_time(const std::vector<u8>& a, const std::vector<u8>& b);
    void count_frame() { set_word(kPlayTime, word(kPlayTime) + 1); }
    // The forty prizes (medals, shields, trophies): how each that was won was won, and on which day (race_rewards.md §4).
    static constexpr u32 kPrizeRecords = 0xCE5C, kPrizesWon = 0xD03C;
    static constexpr int kPrizes = 40;
    struct Prize {
        bool from_race = false; // else from a rival
        int from = 0, day = 0;  // the race's number or the rival's
    };
    std::optional<Prize> prize(int number) const;
    int prizes_won() const;
    bool stage_marked(int stage) const { return (word(0xC88 + 4u * static_cast<u32>(stage)) & 3u) != 0; }
    int stage_bonus(int stage) const;
    int challenger() const { return half(0x567A); }
    // Battles against rivals, all of them and the day's, and whom the player met today.
    struct Tally {
        int won = 0, lost = 0;
    };
    // Who is seen in the paddock of a course's races of a rank: driver rows, -1 for nobody.
    static constexpr u32 kPaddock = 0x52D0;
    static constexpr int kPaddockCourses = 11, kPaddockRanks = 3;
    using Paddock = std::array<int, 7>;
    Paddock paddock(int course, int rank) const;
    void set_paddock(int course, int rank, const Paddock& drivers);

    Tally battles() const { return {half(0x24), half(0x26)}; }
    Tally battles_today() const { return {half(0x60), half(0x62)}; }
    Tally battles_today(int driver) const { return {half(0x5FE + 4u * static_cast<u32>(driver)), half(0x5FC + 4u * static_cast<u32>(driver))}; }
    std::vector<int> drivers_met_today() const;
    bool night() const { return bytes_[kNight] == 1; }
    int weather() const { return bytes_[kWeather]; }
    // The weather dolls (weather_dolls.md): the ones the player has, a bit each, and which is up, kWeatherAnew for none.
    static constexpr u32 kDolls = 0xCDC;
    static constexpr int kDollCount = 4;
    bool has_doll(int doll) const { return doll >= 0 && doll < kDollCount && (word(kDolls) >> doll & 1u) != 0; }
    bool has_any_doll() const { return (word(kDolls) & 0xFu) != 0; }
    void add_doll(int doll) { set_word(kDolls, word(kDolls) | 1u << doll); }
    int weather_setting() const { return bytes_[kWeatherSetting]; }
    void set_weather_setting(int doll) { bytes_[kWeatherSetting] = static_cast<u8>(doll); }
    bool weather_is_set() const { return bytes_[kWeatherSetting] != kWeatherAnew; }

    GarageCar garage_car(int position) const;
    static GarageCar record_car(const std::vector<u8>& record);
    // The whole 216-byte record of the garage car at list position `position` (empty if there is none).
    std::vector<u8> garage_record(int position) const;
    // Writes one byte of the garage car's record at list position `position` (a fitted part, frontend.md §17.5).
    void set_garage_record_byte(int position, u32 offset, u8 value);
    // The record slot of each list position, and a new order for them: position i gets slot slots[i] (the list's
    // nodes keep their links). The current car follows its record (0x239D70, frontend.md §15.5).
    std::vector<int> garage_slots() const;
    void reorder_garage(const std::vector<int>& slots);
    // 0x239D00: the current car becomes the one at list position `position` (frontend.md §15.3).
    void set_current_car(int position) { set_word(kCurrentCar, static_cast<u32>(position)); }
    // A companion's car, driven in place of one from the garage until another is chosen (docs/specs/rival_info.md §5).
    static constexpr u32 kBorrowedCar = 0x3880;
    void borrow_car(const std::vector<u8>& record); // 0x239D10
    bool borrows_car() const;
    void set_driven_record_byte(u32 offset, u8 value);
    int races_won_from(int driver) const { return half(0x49CEu + 6u * static_cast<u32>(driver)); } // specs/race_rewards.md §3
    // The car of the sponsors' team (specs/team.md §1), and the driver it has now.
    std::vector<u8> team_car() const;
    void set_team_car(const std::vector<u8>& record);
    std::vector<u8> driven_record() const; // the borrowed car or the garage's current one; empty for neither
    // Takes the car at list position `position` out of the garage (trade-in). The current car follows the list.
    bool remove_car(int position);

    // The used-car dealer's stock (frontend.md §13.2-13.3): up to 7 car records at +0x3C50, 220 bytes each [C: a real
    // save from the player's card; the garage's are 216] (car +8, colour +0, wear +0xC8, mileage +0xCC; past the garage's fields a kind +0xD8 and a place 0-6 +0xD9)
    // in a list of (short next, short slot) nodes at +0x3C28, free head +0x3C44, head +0x3C48, count +0x3C4C.
    static constexpr u32 kUsedNodes = 0x3C28, kUsedFree = 0x3C44, kUsedHead = 0x3C48, kUsedCount = 0x3C4C,
                         kUsedRecords = 0x3C50, kSpecialStockOffset = 0x3C04, kUsedRecordBytes = 220;
    static constexpr int kUsedSlots = 7;
    struct UsedCar {
        int car = -1;
        int colour = 0;
        int kind = 0;       // record +0xD8 (frontend.md §13.3): 0 ordinary, 1 / 3 / 5 / 7 its parts free of charge
        float wear = 0;     // record +0xC8, 1-100: what the price tables read
        float mileage = 0;  // record +0xCC [I]
    };
    std::vector<UsedCar> used_cars() const;
    // The whole 220-byte record at list position `position` (empty if there is none).
    static constexpr u32 kUsedKind = 0xD8, kUsedPlace = 0xD9;
    std::vector<u8> used_record(int position) const;
    void clear_used_cars();
    // The record takes over the car standing at its place (+0xD9), or joins the list; the list stays in the places' order.
    void put_used_car(const std::vector<u8>& record);
    // How many days the car at a place still stays, a word each at +0x4254 (0x238A30).
    static constexpr u32 kUsedDays = 0x4254;
    int used_days(int place) const { return static_cast<i32>(word(kUsedDays + 4u * static_cast<u32>(place))); }
    void set_used_days(int place, int days) { set_word(kUsedDays + 4u * static_cast<u32>(place), static_cast<u32>(days)); }
    // The parts on sale so far, a bit per part id at +0x45EC: event rewards add them.
    static constexpr u32 kPartsOnSale = 0x45EC;
    bool part_on_sale(int id) const { return id >= 0 && (word(kPartsOnSale + 4u * static_cast<u32>(id >> 5)) >> (id & 31) & 1u) != 0; }
    void set_part_on_sale(int id)
    {
        if (id < 0) return;
        const u32 at = kPartsOnSale + 4u * static_cast<u32>(id >> 5);
        set_word(at, word(at) | 1u << (id & 31));
    }
    // 0x30A160: takes the used car at list position `position` out of the stock.
    bool take_used_car(int position);
    bool in_special_stock(int car) const;
    void set_in_special_stock(int car, bool on);
    // A third set of cars, at +0x3BBC: a state-2 car goes back on sale when it is sold if it is in here (0x239EB0).
    static constexpr u32 kReturnableOffset = 0x3BBC;
    bool returns_to_stock(int car) const;
    // 0x23A460: a car goes on sale, `special` ones (database +0x2E4) in their own set.
    void unlock_car(int car, bool special);

    // The messages told so far, a bit each at +0xCE40 (ids 0-30, frontend.md §10.2). What is due next: Progress.
    static constexpr u32 kShownMessagesOffset = 0xCE40;
    bool message_shown(int id) const;
    void set_message_shown(int id);

private:
    static constexpr u32 kTeamCar = 0x5684;
    void remove_events(const std::function<bool(const Event&)>& which, bool all); // or the first
    friend class Career; // the counters of the Conquest, which only a race's end writes
    friend class RaceCalendar;
    friend class Progress;
    friend class NewsList;
    friend class MessageBoards;
    friend class Mailbox;
    friend class NewDay;
    friend class ParkingBoard;
    friend class RecordBook; // the lists of best runs
    friend class RecordList;
    friend class SponsorBook;
    friend class SponsorTeam;
    friend class SaveEdit;

    u32 word(u32 at) const
    {
        return static_cast<u32>(bytes_[at]) | static_cast<u32>(bytes_[at + 1]) << 8 |
               static_cast<u32>(bytes_[at + 2]) << 16 | static_cast<u32>(bytes_[at + 3]) << 24;
    }
    void set_word(u32 at, u32 v)
    {
        for (u32 i = 0; i < 4; ++i) bytes_[at + i] = static_cast<u8>(v >> (8 * i));
    }
    i16 half(u32 at) const { return static_cast<i16>(bytes_[at] | bytes_[at + 1] << 8); }
    void set_half(u32 at, i16 v)
    {
        bytes_[at] = static_cast<u8>(v);
        bytes_[at + 1] = static_cast<u8>(static_cast<u16>(v) >> 8);
    }

    // The game's lists: nodes of (short next, short slot), then five shorts: the first free one, −1, the first of the
    // others, −1, and how many there are.
    void clear_list(u32 at, int nodes);

    std::vector<u8> bytes_;
};

} // namespace txrd2r
