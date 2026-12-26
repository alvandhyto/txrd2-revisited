#include "game/versus_race.hpp"

#include <bit>

namespace txrd2r {

VersusRace::VersusRace(std::array<Entrant, 2> cars, CourseCars& field, const RaceLine& way, RaceReferee& referee, bool night, int weather)
    : cars_(cars), field_(field), way_(way), referee_(referee), night_(night), weather_(weather), kept_(net::Rollback::kSlots)
{
}

net::Rollback::Input VersusRace::guess(const net::Rollback::Input& last) const
{
    DrivingControls c = DrivingControls::unpack(last);
    constexpr u16 kPresses = DrivingControls::kShiftUp | DrivingControls::kShiftDown | DrivingControls::kLight | DrivingControls::kHazards
        | DrivingControls::kPause;
    c.buttons = static_cast<u16>(c.buttons & ~kPresses);
    return c.pack();
}

net::Rollback::Input VersusRace::giving_up()
{
    DrivingControls c;
    c.buttons = DrivingControls::kPause;
    return c.pack();
}

// The order of things is that of every race (car_run.cpp).
void VersusRace::step(const net::Rollback::Inputs& inputs)
{
    const bool racing = started() && !now_.result;
    std::array<DrivingControls, 2> controls;
    std::array<bool, 2> gives_up{};
    for (std::size_t i = 0; i < 2; ++i) {
        controls[i] = DrivingControls::unpack(inputs[i]);
        gives_up[i] = controls[i].has(DrivingControls::kPause);
        // Who has reached the goal before the other brakes there, as everybody does after the end.
        if (now_.result || referee_.tally(i).finished) controls[i] = cars_[i].after->after_goal(*cars_[i].racer);
    }
    for (std::size_t i = 0; i < 2; ++i) {
        drive(*cars_[i].car, controls[i]);
        cars_[i].on->step();
        way_.follow(*cars_[i].racer);
        cars_[i].racer->obey(controls[i], night_, weather_);
    }
    field_.contacts();
    for (const Entrant& e : cars_) {
        e.racer->feel_touches();
        e.car->held = now_.frame + 1 < RaceReferee::kCountdown;
    }
    if (racing) {
        if (gives_up[0] || gives_up[1]) now_.result = RaceResult{kRetired, gives_up[0] && gives_up[1] ? 3 : gives_up[0] ? 2 : 1};
        else now_.result = referee_.judge();
        if (now_.result) {
            now_.ended_at = now_.frame;
            referee_.settle(*now_.result);
        }
    }
    ++now_.frame;
}

void VersusRace::keep(std::size_t slot)
{
    Moment& m = kept_[slot];
    for (std::size_t i = 0; i < 2; ++i) {
        const Entrant& e = cars_[i];
        m.cars[i].car = *e.car;
        m.cars[i].tracker = e.on->footing.tracker;
        m.cars[i].hull = e.on->hull;
        m.cars[i].racer = *e.racer;
    }
    m.field = field_.state();
    m.referee = referee_.state();
    m.now = now_;
}

void VersusRace::back_to(std::size_t slot)
{
    const Moment& m = kept_[slot];
    for (std::size_t i = 0; i < 2; ++i) {
        const Entrant& e = cars_[i];
        *e.car = m.cars[i].car;
        e.on->footing.tracker = m.cars[i].tracker;
        e.on->hull = m.cars[i].hull;
        *e.racer = m.cars[i].racer;
    }
    field_.restore(m.field);
    referee_.restore(m.referee);
    now_ = m.now;
}

u32 VersusRace::checksum() const
{
    u32 sum = 2166136261U; // FNV-1a over whole words
    const auto word = [&](u32 v) { sum = (sum ^ v) * 16777619U; };
    const auto real = [&](physics::Real v) { word(std::bit_cast<u32>(v.v)); };
    const auto vector = [&](const physics::Vec3& v) { real(v.x), real(v.y), real(v.z); };
    word(static_cast<u32>(now_.frame));
    word(static_cast<u32>(now_.ended_at));
    word(now_.result ? static_cast<u32>(now_.result->winner) : 0);
    for (std::size_t i = 0; i < 2; ++i) {
        const physics::Car& c = *cars_[i].car;
        vector(c.body.position);
        vector(c.body.momentum);
        vector(c.body.angular_momentum);
        for (const physics::Wheel& w : c.wheel) real(w.spin), real(w.travel), real(w.wear);
        real(c.steer), real(c.rpm), real(c.gauge), real(c.brake_fade);
        word(static_cast<u32>(c.gear));
        const RaceTally& t = referee_.tally(i);
        for (const int v : {t.time, t.life, t.score, t.section_score, t.section}) word(static_cast<u32>(v));
    }
    return sum;
}

} // namespace txrd2r
