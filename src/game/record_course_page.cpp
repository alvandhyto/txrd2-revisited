// RECORD CHALLENGE's course, its conditions and the ghost (front-end page 29, docs/specs/record_challenge.md §4).
#include "game/net_page.hpp"
#include "game/race_records.hpp"
#include "game/record_lists.hpp"

#include <array>
#include <bit>
#include <optional>

namespace txrd2r {

namespace {

enum ScreenIndex : std::size_t { kBack, kCourses, kMap, kConditions, kGhosts, kParkBack, kLevels, kParkConditions };
enum State { kCourse = 0, kRoad = 1, kGhost = 2, kLevel = 3, kPark = 4, kParkGhost = 5 }; // the game's numbers
enum Row { kFirst, kSky, kHour, kRowCount }; // of the conditions: the way (of the park the test), the weather, day or night

constexpr u32 kNumbers = 806, kWay = 819, kTest = 2621, kHourName = 831, kGhostName = 855, kGhostHelp = 967, kCourseHelp = 960, kLevelHelp = 965;
constexpr std::size_t kBadgeSlot = 13;
constexpr i32 kPictureProperty = 0;

// The two screens of the conditions differ in their items' numbers and in how many weathers there are.
struct Conditions {
    std::size_t screen;
    i32 band, cursors, chosen_first, chosen_sky, chosen_hour, icons; // a row's band, its cursor group, the marks of what is chosen, its icons
    std::array<i32, 2> names;                                        // shown once the page stands still
    int skies;
    u32 in, out, pulse;
    std::array<u32, kRowCount> labels, helps;
};
constexpr Conditions kRoadConditions{kConditions, 59, 28, 31, 33, 37, 17, {75, 77}, 4, 200, 201, 202, {1000, 999, 933}, {961, 963, 964}};
constexpr Conditions kParkRows{kParkConditions, 67, 32, 35, 37, 43, 19, {82, 84}, 6, 212, 213, 214, {2620, 999, 933}, {966, 963, 964}};

class RecordCoursePage final : public NetPage {
public:
    RecordCoursePage() : NetPage({19413, 19414, 19411, 19410, 19416, 19417, 19415}, 19412) {}

private:
    int home() const override { return kRecordPage; }
    bool with_header() const override { return false; }
    bool timed(int) const override { return true; }
    bool park() const { return choice_.attack == RecordChoice::Gymkhana; }
    const Conditions& rows() const { return park() ? kParkRows : kRoadConditions; }
    bool asks_conditions() const { return state_ == kRoad || state_ == kPark; }

    bool begin(GameContext&, std::string*) override
    {
        choice_ = fe_->record;
        book_.emplace(*save_);
        course_.attach(view(kCourses), 2, 3, anim(207), anim(208), choice_.course);
        level_.attach(view(kLevels), 2, 3, anim(220), anim(221), choice_.way);
        badge_.attach(view(kLevels), 15, 16, anim(222), anim(222), choice_.way, kBadgeSlot);
        for (int row = 0; row < kRowCount; ++row) cursors_[static_cast<std::size_t>(row)].attach(&view(rows().screen), rows().cursors + row);
        ghosts_.attach(&view(kGhosts), 15);
        set(kBack, 9, kPictureProperty, choice_.attack == RecordChoice::Points ? 8 : 12);
        state_ = park() ? kLevel : kCourse;
        if (park()) vanish(kBack);
        return true;
    }

    // --- States (0x3444A0 comes, 0x343F30 goes) ---
    void open(int from) override
    {
        const std::size_t back = park() ? kParkBack : kBack;
        if (from < 0) {
            bring(back, park() ? 215 : 203);
            view(back).play(2, anim(park() ? 216 : 204), true);
        }
        switch (state_) {
        case kCourse:
            bring(kMap, 209);
            view(kMap).play(2, anim(211), true);
            bring(kCourses, 205);
            blink(kCourses, 8);
            break;
        case kLevel:
            if (from == kPark) view(kLevels).finish(anim(217));
            bring(kLevels, from == kPark ? 218 : 217);
            blink(kLevels, 17);
            break;
        case kRoad:
        case kPark:
            bring(rows().screen, rows().in);
            choose_row();
            break;
        case kGhost:
        case kParkGhost:
            choice_.ghost = RecordChoice::NoGhost; // the only one there is
            bring(kGhosts, 198);
            ghosts_.restart(choice_.ghost, anim(FrameCursor::kPulseAnim));
            break;
        default: break;
        }
    }
    void close(int to) override
    {
        switch (state_) {
        case kCourse:
            take(kMap, 210);
            take(kCourses, 206);
            break;
        case kLevel:
            // Their list goes, the level's badge stays.
            if (to >= 0) take(kLevels, 219);
            break;
        case kRoad:
        case kPark: take(rows().screen, rows().out); break;
        case kGhost:
        case kParkGhost: take(kGhosts, 199); break;
        default: break;
        }
    }
    void left(int to) override
    {
        if (state_ == kLevel && to >= 0) appear(kLevels);
    }

    void choose_row()
    {
        const Conditions& c = rows();
        for (int row = 0; row < kRowCount; ++row) {
            show(c.screen, c.band + row, row == row_);
            FrameCursor& cursor = cursors_[static_cast<std::size_t>(row)];
            if (row == row_) cursor.restart(value(row), anim(FrameCursor::kPulseAnim));
            else cursor.deactivate();
        }
        view(c.screen).play(kPulseSlot, anim(c.pulse), true, view(c.screen).item_by_id(c.band + row_));
    }
    int value(int row) const
    {
        if (row == kFirst) return park() ? choice_.for_points : choice_.way;
        return row == kSky ? choice_.weather : choice_.night;
    }
    void put_value(int row, int to)
    {
        if (row == kFirst && park()) choice_.for_points = to != 0;
        else if (row == kFirst) choice_.way = to;
        else if (row == kSky) choice_.weather = to;
        else choice_.night = to != 0;
    }
    // What a row offers, as bits: the short courses have one weather and no night, the park no night. (0x3452E8)
    u32 offered(int row) const
    {
        if (row == kFirst) return 3;
        const bool open_road = !park() && choice_.course < RecordChoice::kLongCourses;
        if (row == kHour) return open_road ? 3 : 1;
        return park() || open_road ? (1u << rows().skies) - 1 : 1;
    }

    // --- Keys ---
    void handle(MenuCode code) override
    {
        const int across = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        const int down = code == MenuCode::Up ? -1 : code == MenuCode::Down ? 1 : 0;
        if (code == MenuCode::Confirm) return confirm();
        if (code == MenuCode::Back) return back();
        if (state_ == kCourse && across != 0) {
            int to = choice_.course;
            do to = (to + across + RecordChoice::kCourses) % RecordChoice::kCourses;
            while (to != choice_.course && !book_->owns_course(to));
            play_menu_sound(to == choice_.course ? kMenuSoundRefused : kMenuSoundCursor);
            choice_.course = to;
            course_.set(to, across > 0);
        } else if (state_ == kLevel && across != 0) {
            choice_.way = (choice_.way + across + RecordChoice::kLevels) % RecordChoice::kLevels;
            play_menu_sound(kMenuSoundCursor);
            level_.set(choice_.way, across > 0);
            badge_.set(choice_.way, across > 0);
        } else if (asks_conditions() && down != 0) {
            row_ = (row_ + down + kRowCount) % kRowCount;
            play_menu_sound(kMenuSoundCursor);
            choose_row();
        } else if (asks_conditions() && across != 0) {
            const u32 there = offered(row_);
            const int n = std::bit_width(there);
            if (n < 2) return play_menu_sound(kMenuSoundRefused);
            put_value(row_, (value(row_) + across + n) % n);
            play_menu_sound(kMenuSoundCursor);
            cursors_[static_cast<std::size_t>(row_)].set(value(row_), anim(FrameCursor::kPulseAnim));
        } else if ((state_ == kGhost || state_ == kParkGhost) && across != 0) {
            play_menu_sound(kMenuSoundRefused);
        }
    }
    void confirm()
    {
        play_menu_sound(kMenuSoundConfirm);
        if (state_ == kCourse || state_ == kLevel) {
            for (int row = kSky; row < kRowCount; ++row)
                if ((offered(row) >> value(row) & 1u) == 0) put_value(row, 0);
        }
        if (state_ != kGhost && state_ != kParkGhost) return go(state_ + 1);
        fe_->record = choice_;
        leave(kRecordPage);
    }
    void back()
    {
        play_menu_sound(kMenuSoundBack);
        if (state_ == kCourse || state_ == kLevel) return leave(kRecordPage);
        go(state_ - 1);
    }
    bool sliding() const override { return course_.moving() || level_.moving() || badge_.moving(); }
    void move() override
    {
        course_.frame();
        level_.frame();
        badge_.frame();
        for (FrameCursor& c : cursors_) c.advance();
        ghosts_.advance();
    }

    // --- What it shows ---
    void fill(const TextBank& bank) override
    {
        const auto points = format_text(bank.string(kNumbers), {TextArg::num(book_->points())});
        put(kBack, 10, points);
        put(kParkBack, 19, points);
        if (state_ == kCourse) fill_courses();
        if (park()) fill_levels();
        if (asks_conditions()) fill_conditions(bank);
        put(kGhosts, 11, bank.string(kGhostName + static_cast<u32>(choice_.ghost)));
        dim(kGhosts, 14, 1u << RecordChoice::NoGhost);
    }
    // Every picture of the list has a second one that comes: the outline, the name and the place. (0x343A54)
    void fill_courses()
    {
        constexpr int kOutlines = 19, kPlaces = 40;
        for (const auto& [item, course] : {std::pair{2, course_.before()}, std::pair{3, course_.shown()}}) {
            set(kCourses, item, kPictureProperty, kOutlines + course);
            set(kCourses, item + 2, kPictureProperty, course);
            set(kCourses, item + 4, kPictureProperty, kPlaces + course);
        }
        const bool still = steady() && !course_.moving();
        show(kCourses, 8, still);
        show(kMap, 21, still);
        for (int n = 0; n < RecordChoice::kCourses; ++n) show(kMap, n, n == course_.shown());
    }
    void fill_levels() // 0x342FE0
    {
        constexpr int kNames = 24, kBadges = 2;
        set(kLevels, 2, kPictureProperty, kNames + level_.before());
        set(kLevels, 3, kPictureProperty, kNames + level_.shown());
        set(kLevels, 15, kPictureProperty, kBadges + badge_.before());
        set(kLevels, 16, kPictureProperty, kBadges + badge_.shown());
        show(kLevels, 17, state_ == kLevel && steady() && !level_.moving());
    }
    void fill_conditions(const TextBank& bank) // 0x3433A0, 0x342AE0
    {
        const Conditions& c = rows();
        for (int row = 0; row < kRowCount; ++row) put(c.screen, 2 * row, bank.string(c.labels[static_cast<std::size_t>(row)]), 4);
        put(c.screen, 1, bank.string((park() ? kTest : kWay) + static_cast<u32>(value(kFirst))));
        put(c.screen, 3, bank.string(weather_name(choice_.race_weather())));
        put(c.screen, 5, bank.string(kHourName + static_cast<u32>(value(kHour))));
        for (int n = 0; n < 2; ++n) {
            show(c.screen, c.chosen_first + n, n == value(kFirst));
            show(c.screen, c.chosen_hour + n, n == value(kHour));
        }
        for (int n = 0; n < c.skies; ++n) show(c.screen, c.chosen_sky + n, n == value(kSky));
        for (int row = kSky; row < kRowCount; ++row) dim(c.screen, c.icons + row, offered(row));
        for (const i32 name : c.names) show(c.screen, name, steady());
        if (park()) return;
        // In the mountains it snows. (0x344930, 0x3449DC)
        RecordChoice rain = choice_, storm = choice_;
        rain.weather = 2;
        storm.weather = 3;
        set(kConditions, 13, kPictureProperty, rain.race_weather() == 2 ? 26 : 25);
        set(kConditions, 14, kPictureProperty, storm.race_weather() == 5 ? 27 : 28);
        set(kConditions, 71, kPictureProperty, choice_.course);
    }
    void dim(std::size_t s, i32 group, u32 there) // 0x222580
    {
        const auto icons = view(s).children(view(s).item_by_id(group));
        for (std::size_t i = 0; i < icons.size(); ++i) view(s).set_property(icons[i], kOpacity, (there >> i & 1u) != 0 ? 1.0f : 0.3f);
    }
    std::vector<u16> help(const TextBank& bank) const override
    {
        switch (state_) {
        case kCourse: return bank.string(kCourseHelp);
        case kLevel: return bank.string(kLevelHelp);
        case kRoad:
        case kPark: return bank.string(rows().helps[static_cast<std::size_t>(row_)]);
        default: return bank.string(kGhostHelp + static_cast<u32>(choice_.ghost));
        }
    }

    RecordChoice choice_; // the menu gets it at the end
    std::optional<RecordBook> book_;
    SlidingPicture course_, level_, badge_;
    std::array<FrameCursor, kRowCount> cursors_;
    FrameCursor ghosts_;
    int row_ = kFirst;
};

} // namespace

std::unique_ptr<FrontEndPage> make_record_course_page() { return std::make_unique<RecordCoursePage>(); }

} // namespace txrd2r
