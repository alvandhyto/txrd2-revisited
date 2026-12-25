// The part of a race between two players that both machines work out: the cars, their contacts and the rules, a frame at a time
// from what the players press, and back again (docs/dev/ONLINE.md "The race"). What only one player sees and hears isn't here.
#pragma once

#include "game/course_cars.hpp"
#include "game/race_car.hpp"
#include "game/race_rules.hpp"
#include "game/rival_driver.hpp"
#include "net/rollback.hpp"

#include <array>
#include <optional>
#include <vector>

namespace txrd2r {

class VersusRace final : public net::Rollback::Game {
public:
    static constexpr int kRetired = 3; // RaceResult::reason: a player gave up

    struct Entrant { // all of it has to outlive this; the same order on every machine
        physics::Car* car = nullptr;
        CourseCar* on = nullptr;
        RaceCar* racer = nullptr;
        const RivalDriver* after = nullptr; // drives once the player is done
    };
    VersusRace(std::array<Entrant, 2> cars, CourseCars& field, const RaceLine& way, RaceReferee& referee, bool night, int weather);

    void step(const net::Rollback::Inputs& inputs) override;
    void keep(std::size_t slot) override;
    void back_to(std::size_t slot) override;
    u32 checksum() const override;
    net::Rollback::Input idle() const override { return DrivingControls{}.pack(); }
    // The other keeps the pedals and the wheel where they are, but doesn't press anything a second time.
    net::Rollback::Input guess(const net::Rollback::Input& last) const override;

    // What a player sends to give up the race. While driving nothing else uses the bit: there is no pause.
    static net::Rollback::Input giving_up();

    bool started() const { return now_.frame >= RaceReferee::kCountdown; }
    // Set by the frame that ended it, which is `ended_at`.
    const std::optional<RaceResult>& result() const { return now_.result; }
    int ended_at() const { return now_.ended_at; }

private:
    struct CarState {
        physics::Car car;
        std::array<RoadTracker, 5> tracker;
        physics::Hull hull;
        RaceCar racer;
    };
    struct Progress {
        int frame = 0, ended_at = -1;
        std::optional<RaceResult> result;
    };
    struct Moment {
        std::array<CarState, 2> cars;
        CourseCars::State field;
        RaceReferee::State referee;
        Progress now;
    };

    std::array<Entrant, 2> cars_;
    CourseCars& field_;
    const RaceLine& way_;
    RaceReferee& referee_;
    bool night_;
    int weather_;
    Progress now_;
    std::vector<Moment> kept_;
};

} // namespace txrd2r
