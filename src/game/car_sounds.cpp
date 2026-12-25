#include "game/car_sounds.hpp"

#include "disc/exe_image.hpp"

#include <algorithm>
#include <cstdlib>

namespace txrd2r {

using physics::Real;
using Bank = CarNote::Bank;

namespace {

constexpr Real kLoud = 0.9f;            // of every sound here but the one off the road
constexpr std::uint8_t kOffRoad = 8, kJoint = 4; // kinds of ground
constexpr std::size_t kBodies = 71;     // entries from a bank's header to its body
constexpr u32 kGroundSets = 0x3BFF98;   // from behind, and for the driver of the player's car
constexpr u32 kSetInGround = 8;

int whole(Real x) { return static_cast<int>(x.v); }
int loud(int volume) { return whole(Real(static_cast<float>(volume)) * kLoud); }
Real times(int a) { return Real(static_cast<float>(a)); }
Real at_most(Real x, Real top) { return x <= top ? x : top; }
Real kmh(const physics::Car& car) { return car.speed * Real(3.6f); }

// 0x3D6C40: how loud the wind is by km/h.
int wind_volume(Real speed)
{
    struct Point {
        float at;
        int volume;
    };
    constexpr std::array<Point, 3> points{{{0, 0}, {10, 25}, {100, 100}}};
    if (speed <= Real(0.0f)) return 0;
    for (std::size_t i = 1; i < points.size(); ++i) {
        const auto &a = points[i - 1], &b = points[i];
        if (speed < Real(b.at)) return whole(times(a.volume) + (speed - Real(a.at)) / (Real(b.at) - Real(a.at)) * times(b.volume - a.volume));
    }
    return points.back().volume;
}

int dampness(int weather) { return std::clamp(weather, 0, 5) % 3; } // 0 dry

} // namespace

SoundBankFiles car_sound_bank(Bank bank, bool from_driver, int weather)
{
    std::size_t header = 0;
    switch (bank) {
    case Bank::Road: header = (from_driver ? 2876u : 2879u) + static_cast<std::size_t>(dampness(weather)); break;
    case Bank::Body: header = from_driver ? 2874 : 2875; break;
    case Bank::BlowOff: header = 2882; break;
    case Bank::Ground: header = 2873; break;
    }
    return {header, header + kBodies};
}

std::optional<CarSounds> CarSounds::load(const ExeImage& exe, int weather, std::string* error, bool player)
{
    const auto at = exe.word(kGroundSets + (player ? 4 : 0));
    auto set = at ? load_sound_set(exe, *at + kSetInGround) : std::nullopt;
    if (!set) {
        if (error) *error = "the sound of the ground isn't in the program";
        return std::nullopt;
    }
    return CarSounds(std::move(*set), weather, player);
}

CarSounds::CarSounds(EngineSound::Set on_ground, int weather, bool player)
    : on_ground_(std::move(on_ground)), slow_bend_(dampness(weather) == 0 ? -8192 : 1882), fast_bend_(dampness(weather) == 0 ? 8191 : 1882), player_(player)
{
}

void CarSounds::add(Bank bank, int program, int volume, int bend, int note, bool struck)
{
    CarNote n;
    n.program = static_cast<u8>(program);
    n.note = static_cast<u8>(note);
    n.volume = std::clamp(volume, 0, 127);
    n.bend = std::clamp(bend, 0, 16383);
    n.bank = bank;
    n.struck = struck;
    notes_.push_back(n);
}

std::vector<CarNote> CarSounds::frame(const RaceCar& racer, bool from_driver)
{
    const physics::Car& car = *racer.car;
    if (from_driver != from_driver_) stop();
    from_driver_ = from_driver;
    notes_.clear();
    breathe(car);
    roll(car);
    cross_joints(car);
    slide(car, from_driver);
    hit(racer);
    if (player_) blow_off(car, from_driver);
    backfire(car);
    return std::move(notes_);
}

void CarSounds::stop()
{
    turbo_ = ground_ = scrape_ = false;
    ground_wait_ = kGroundWait;
    for (Squeal& s : squeal_) s.sounds = false;
}

void CarSounds::breathe(const physics::Car& car)
{
    const Real boost = car.boost;
    if (turbo_wait_ > 0) {
        --turbo_wait_;
    } else if (!turbo_ && boost > Real(1.0f) && boost > last_boost_) {
        turbo_ = true;
        turbo_wait_ = 32;
    } else if (boost < Real(1.20000005f)) {
        turbo_ = false;
    }
    if (turbo_) {
        const Real rise = boost - last_boost_;
        if (turbo_bend_ < 8191 && rise >= Real(0.0f)) turbo_bend_ = std::min(8191, whole(times(turbo_bend_) + (Real(32.0f) + Real(16.0f) * rise)));
        sound(Bank::Body, 10, loud(15), kMiddle + turbo_bend_);
    } else {
        turbo_bend_ = std::max(0, turbo_bend_ - 127);
    }
    last_boost_ = boost;
}

void CarSounds::roll(const physics::Car& car)
{
    int wheels = 0;
    Real spin;
    for (const physics::Wheel& w : car.wheel)
        if (w.grounded && w.surface == kOffRoad) {
            spin += ee::abs(w.spin);
            ++wheels;
        }
    if (wheels == 0 && ground_ && ground_wait_ < kGroundWait) { // goes on for a moment
        ++ground_wait_;
        wheels = 1;
        for (const physics::Wheel& w : car.wheel) spin += ee::abs(w.spin);
        spin = spin / Real(4.0f);
    } else if (wheels != 0 || !ground_) {
        ground_wait_ = 0;
    }

    if (wheels > 0) { // instead of the wind
        const Real share = times(wheels) / Real(4.0f), least = 0.300000012f;
        ground_level_ += ((share < least ? least : share) - ground_level_) / Real(2.0f);
        std::vector<SoundNote> notes;
        play_set(on_ground_, player_ ? 1 : 0, (spin / times(wheels)).v, ground_level_.v, 1, notes);
        ground_ = !notes.empty();
        for (const SoundNote& n : notes) {
            sound(Bank::Ground, n.program, n.volume, n.bend, n.note);
            notes_.back().channel = n.channel;
            notes_.back().of_set = true;
        }
        return;
    }
    if (ground_) {
        ground_ = false;
        ground_level_ = 0.0f;
    }
    if (const int volume = wind_volume(kmh(car)); volume > 0)
        sound(Bank::Road, 1, loud(volume), kMiddle + slow_bend_ + volume * (fast_bend_ - slow_bend_) / 127);
}

void CarSounds::cross_joints(const physics::Car& car)
{
    const int volume = whole(Real(127.0f) * kmh(car) / Real(128.0f));
    for (std::size_t axle = 0; axle < 2; ++axle) {
        const bool on = car.wheel[2 * axle].surface == kJoint || car.wheel[2 * axle + 1].surface == kJoint;
        if (on && !on_joint_[axle]) strike(Bank::Body, 8 + static_cast<int>(axle), loud(volume));
        on_joint_[axle] = on;
    }
}

void CarSounds::slide(const physics::Car& car, bool from_driver)
{
    const Real per_kmh = Real(1000.0f), hour = 3600.0f;
    const Real skidding = per_kmh * Real(30.0f) / hour, sliding = per_kmh * (Real(22.0f) / hour);
    int on_road = 0, off_road = 0;
    Real most, slip;
    bool slides = false;
    for (std::size_t i = 0; i < 4; ++i) {
        const physics::Wheel& w = car.wheel[i];
        if (!w.grounded) continue;
        ++(w.surface == kOffRoad ? off_road : on_road);
        const Real v = car.slide_speed(i);
        if (v > skidding && v > most) {
            most = v;
            slip = w.slip;
        }
        slides = slides || v > sliding;
    }
    auto& [skid, spin, loose] = squeal_;
    slides = slides && on_road > 0;
    const bool spins = on_road > 0 && slip > Real(0.5f), rubs = off_road > 0 && ee::abs(slip) > Real(0.100000001f);
    if (on_road == 0) skid.sounds = spin.sounds = false;
    if (off_road == 0) loose.sounds = false;
    if (slides || spins || rubs) {
        bend_squeal(slip);
        ++squeal_frames_;
    } else if (!skid.sounds && !spin.sounds && !loose.sounds) {
        squeal_frames_ = squeal_bend_ = squeal_volume_ = 0;
    }
    const auto by_wheels = [on_road](Real part) { return on_road > 0 ? part + times(on_road) / Real(4.0f) * part : Real(0.0f); };
    CarNote note;
    note.bank = Bank::Road;
    squeal(skid, slides, by_wheels(0.425000012f), note);
    note.note = 61;
    squeal(spin, spins, by_wheels(0.275000006f), note);
    note.bank = Bank::Ground;
    note.program = from_driver ? 3 : 2;
    note.note = 60;
    squeal(loose, rubs, times(off_road) / Real(4.0f), note);
}

// How high the three tyre sounds are now, a third of the way to where the slip wants them.
void CarSounds::bend_squeal(Real slip)
{
    squeal_volume_ = slip == Real(0.0f) ? 95 : 127;
    int to = 8191 - 30 * squeal_frames_;
    if (squeal_frames_ >= 15) {
        to = whole(Real(8191.0f) * slip);
        if (slip <= Real(0.5f)) to = -to;
    }
    squeal_bend_ += (std::clamp(to, -8192, 8191) - squeal_bend_) / 3;
}

void CarSounds::squeal(Squeal& s, bool made, Real strength, CarNote note)
{
    const int volume = loud(whole(times(squeal_volume_) * strength));
    if (made) {
        s.sounds = true;
        sound(note.bank, note.program, volume, kMiddle + squeal_bend_, note.note);
        ++s.count;
        s.fading = 0;
    } else if (s.sounds) {
        if (s.was_made) s.fade_length = static_cast<u8>(std::clamp(s.count * 10 / 60, 10, 25));
        if (s.fading < s.fade_length) {
            const int up = std::min(128 * s.fading, 16383);
            sound(note.bank, note.program, volume, kMiddle + squeal_bend_ + (up - squeal_bend_) / 2, note.note);
        } else {
            s.sounds = false;
            s.count = s.fading = 0;
        }
        ++s.fading;
    }
    s.was_made = made;
}

void CarSounds::hit(const RaceCar& racer)
{
    const auto keep = [this] {
        if (scrape_) sound(Bank::Body, 7, loud(scrape_volume_));
    };
    if (hit_wait_ > 0) {
        --hit_wait_;
        keep();
        return;
    }
    // How loud, and which of three bangs, for how long nothing else is heard. 0x1CF6A0, 0x1CEFC0
    const auto volume_of = [](Real force) { return whole(Real(32.0f) + Real(95.0f) * at_most(force / Real(4500.0f), 1.0f)); };
    const auto bang = [&](Real force) {
        const int size = whole(at_most(force / Real(3000.0f), 2.0f));
        strike(Bank::Body, 3 + size, loud(volume_of(force)));
        hit_wait_ = 8 * (size + 1);
    };
    const auto blow = [&racer](bool of_car) {
        for (const physics::Touch& t : racer.car->touches)
            if ((t.of == physics::Touch::Of::Car) == of_car) return t.blow;
        return Real(0.0f);
    };
    if (racer.touched_car) {
        if (!*banged_) bang(blow(true) * Real(5.0f));
        *banged_ = !*banged_;
    }
    if (racer.touched_wall && !racer.touched_car) {
        const Real force = blow(false) * (kmh(*racer.car) / Real(120.0f));
        if (force > Real(10.0f)) {
            scrape_ = true;
            scrape_volume_ = volume_of(force);
            scrape_end_ = 0;
            hit_wait_ = 4;
        }
        if (force > Real(500.0f)) bang(force);
    } else if (scrape_ && ++scrape_end_ >= 3) {
        scrape_ = false;
    }
    keep();
    if (racer.landed) strike(Bank::Body, 6, loud(whole(Real(127.0f) * at_most(times(racer.air_frames) / Real(60.0f), 1.0f)))); // 0x1CEDC0
}

void CarSounds::blow_off(const physics::Car& car, bool from_driver)
{
    if (car.gear == 0) return;
    if (car.blown_off) {
        if (blow_off_wait_ == 0) strike(Bank::BlowOff, 0, loud(127), from_driver ? 61 : 60);
        blow_off_wait_ = 32;
    } else if (blow_off_wait_ > 0) {
        --blow_off_wait_;
    }
}

void CarSounds::backfire(const physics::Car& car)
{
    if (car.gauge_paid) strike(Bank::Body, 2, loud(std::min(127, whole(Real(95.25f) + Real(31.75f) * car.gauge_gain))));
}

} // namespace txrd2r
