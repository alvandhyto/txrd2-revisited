// Time attack: the points a run is worth, and the ten best runs of each course (docs/specs/race_rewards.md §8).
#pragma once

#include "save/save_state.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class CarDatabase;
class Vfs;

// The ten best runs of a course, in place in the save: by time for the races against the clock, by points for drifting.
class RecordList {
public:
    static constexpr int kLength = 10;

    struct Entry {
        int car = 0;                // a car id
        int weather = 0, night = 0; // the race's settings, course.md §1.1
        int wall_hits = 0;
        int value = 0;              // thousandths of a second without the penalties', or points
        int time = 0;               // the penalties' thousandths; for points the whole time
        bool operator==(const Entry&) const = default;
    };
    // The best run's parts, each gate's time or points
    struct Parts {
        std::array<int, kLength> values{};
        int count = 0;
        int penalty_time = 0, wall_hits = 0; // only by time
        bool operator==(const Parts&) const = default;
    };

    std::vector<Entry> entries() const;
    Parts best_parts() const;
    // Where a run would come, 0 the best: behind the equal ones. kLength: not in the list. (0x317810, 0x317490)
    int place(int value) const; // with the penalties' time
    // Puts a run in its place; the tenth drops out. (0x317550, 0x317150)
    int insert(const Entry& run, const Parts& parts);

private:
    friend class RecordBook;
    RecordList(SaveState& save, u32 at, bool by_time) : s_(save), at_(at), by_time_(by_time) {}

    u32 node(int n) const { return at_ + 4u * static_cast<u32>(n); }
    Entry entry(int node) const;

    SaveState& s_;
    u32 at_;
    bool by_time_;
};

// What a finished run of a time attack is worth and leaves. Times in thousandths of a second.
struct TimeAttackRun {
    int course = 0;    // a course number (course.md §1.1): 0 to 18, or RecordBook::kPark
    int direction = 0; // 0 or 1; the test's number in the park
    int condition = 0; // 0 to 2 [I]; the race's +0xF8C
    int kind = 0;      // of race, race_rules.md §1
    int car = 0;
    int weather = 0, night = 0;
    int time = 0;      // the whole time (0x1B37D0 has no other use for it than the list's)
    RecordList::Parts times, scores;
    int wall_hits = 0;
    int goal_frames = 0, goal_score = 0; // of this course and direction
    int goal_points = 0;                 // for reaching them
    int best_bend = 0, times_bettered = 0; // the bend game
};

// What the disc says of the challenge: archive entries 3138 and 3137.
struct RecordTables {
    struct Course {
        int price = 0;       // to exchange for it; 0 is free
        int goal_points = 0; // for reaching the goals
        std::array<int, 2> goal_frames{}, goal_scores{}; // by direction
    };
    std::vector<Course> courses;  // by course number; from RecordBook::kPark on the park's ways, whose goals are the same in both places
    std::vector<int> car_prices;  // by car id; -1 can't be had

    static std::optional<RecordTables> load(const Vfs& vfs, std::string* error);
    static std::optional<RecordTables> decode(ByteSpan courses, ByteSpan cars, std::string* error);
    const Course& course(int number, int way) const; // `way` counts in the park only
};

class RecordBook {
public:
    static constexpr u32 kAt = 0xD4C4; // in the save state, behind the Conquest's
    static constexpr int kCourses = 19, kPark = 20, kParkTests = 10;

    explicit RecordBook(SaveState& save) : s_(save) {}

    // Every list empty and no points, as a save has it that never saw a time attack.
    void clear();
    // Once in a save's life: the lists are cleared, and what costs nothing is the player's. (0x316950)
    void prepare(const RecordTables& tables);

    // What the challenge may use: cars of the game and courses, free ones and those exchanged for points.
    static constexpr int kCars = 264;
    bool owns_car(int car) const;
    bool owns_course(int course) const;
    void add_points(int points);
    // The rest costs points. (0x328180, 0x3284B0)
    bool offers_car(const RecordTables& tables, int car) const;
    void exchange_car(int car, int price);       // 0x3168D0
    void exchange_course(int course, int price); // 0x316910

    // The cars of CUSTOM FACTORY, by the slot each is kept in: the first bytes of a garage record. (0x316480-0x316A60)
    static constexpr int kCustomCars = 30;
    std::vector<int> custom_cars() const; // their slots, in the order they were made
    std::vector<u8> custom_car(const CarDatabase& db, int slot) const;
    int add_custom_car(const std::vector<u8>& record); // its slot, -1 when all are taken
    void write_custom_car(int slot, const std::vector<u8>& record);
    void remove_custom_car(int slot);

    // Nothing for a course without lists.
    std::optional<RecordList> times(int course, int direction, int condition);
    std::optional<RecordList> scores(int course, int direction, int condition);
    int points() const; // all points so far, up to 999
    int best_bend() const;

    // 0x1B37D0, before the run is in the list
    int points_for(const TimeAttackRun& run);
    // The run's points and its place in the lists; returns the points. (0x1B3140, 0x315E70)
    int finish(const TimeAttackRun& run);

private:
    std::optional<RecordList> list(int course, int direction, int condition, bool by_time);
    void take(u32 bits, int n);
    void clear_custom_cars();
    SaveState& s_;
};

} // namespace txrd2r
