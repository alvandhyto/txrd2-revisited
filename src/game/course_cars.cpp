#include "game/course_cars.hpp"

#include "physics/car_contact.hpp"

#include <ranges>
#include <tuple>

namespace txrd2r {

namespace {

using physics::Real;

constexpr int kMostTouches = 100; // of all cars in a frame (0x32A9BC)
constexpr float kFrame = 0.0166666675f, kHour = 3600.0f;

} // namespace

void CourseCars::add(CourseCar& car)
{
    for (CourseCar* other : cars_ | std::views::reverse) // 0x158C20: the last one added comes first
        pairs_.push_back({&car, other, {}});
    cars_.push_back(&car);
    car.hull.touch_room = &touch_room_;
}

void CourseCars::step()
{
    for (CourseCar* c : cars_) c->step();
}

void CourseCars::contacts()
{
    touch_room_ = kMostTouches;
    if (!through_) against_cars();
    for (CourseCar* c : cars_) c->against_walls();
    for (CourseCar* c : cars_) c->finish();
}

CourseCars::State CourseCars::state() const
{
    State s{clock_, {}};
    for (const Pair& p : pairs_) s.pairs.emplace_back(p.next, p.side);
    return s;
}

void CourseCars::restore(const State& s)
{
    clock_ = s.clock;
    for (std::size_t i = 0; i < pairs_.size() && i < s.pairs.size(); ++i) std::tie(pairs_[i].next, pairs_[i].side) = s.pairs[i];
}

// Whether the two could meet within this frame, at the highest speed a car can have. (0x15CDA0)
bool CourseCars::due(Pair& pair) const
{
    const physics::Hull &a = pair.a->hull, &b = pair.b->hull;
    if (!a.placed && !b.placed && !(pair.next <= clock_)) return false;
    const Real gap = physics::length(a.now.centre - b.now.centre) - (a.radius() + b.radius());
    pair.next = clock_ + gap / (pair.a->body().top_speed + pair.b->body().top_speed);
    return pair.next < clock_ + Real(kFrame);
}

void CourseCars::against_cars()
{
    clock_ += Real(kFrame);
    if (!(clock_ <= Real(kHour))) {
        clock_ -= Real(kHour);
        for (Pair& p : pairs_) p.next -= Real(kHour);
    }
    for (int round = 0; round < 2; ++round) {
        for (CourseCar* c : cars_) c->hull.shifted = {};
        bool met = false;
        for (Pair& p : pairs_) {
            if (!due(p)) continue;
            physics::RigidBody &a = p.a->body(), &b = p.b->body();
            const physics::Vec3 a_was = a.position, b_was = b.position;
            if (!physics::meet(p.a->hull, a, p.b->hull, b, p.side)) continue;
            p.a->against_walls();
            p.b->against_walls();
            a.set_position(a_was); // the shifts are added up and made below; the boxes have moved already
            b.set_position(b_was);
            met = true;
        }
        if (!met) continue;
        for (CourseCar* c : cars_) {
            physics::Vec3& by = c->hull.shifted;
            by = physics::scaled(by, physics::Hull::kShiftShare);
            c->body().set_position(c->body().position + by);
        }
    }
}

} // namespace txrd2r
