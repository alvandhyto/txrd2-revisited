#include "audio/car_sound_player.hpp"

namespace txrd2r {

std::unique_ptr<CarSoundPlayer> CarSoundPlayer::load(const Vfs& vfs, CarSounds sounds, int weather, AudioOutput& out, std::string* error)
{
    std::unique_ptr<CarSoundPlayer> p(new CarSoundPlayer(std::move(sounds), out));
    std::map<std::size_t, std::shared_ptr<const LoadedBank>> loaded; // both views share some
    for (std::size_t view = 0; view < 2; ++view)
        for (std::size_t i = 0; i < kBanks; ++i) {
            const SoundBankFiles files = car_sound_bank(static_cast<CarNote::Bank>(i), view == 1, weather);
            auto& bank = loaded[files.header];
            if (!bank) {
                auto b = LoadedBank::load(vfs, files.header, files.body, error);
                if (!b) return nullptr;
                bank = std::make_shared<const LoadedBank>(std::move(*b));
            }
            p->banks_[view][i] = bank;
        }
    return p;
}

void CarSoundPlayer::stop()
{
    notes_.stop();
    sounds_.stop();
}

void CarSoundPlayer::frame(const RaceCar& racer, bool from_driver, int port)
{
    if (from_driver != from_driver_) stop();
    from_driver_ = from_driver;
    for (const CarNote& n : sounds_.frame(racer, from_driver)) {
        const LoadedBank& bank = *banks_[from_driver ? 1 : 0][static_cast<std::size_t>(n.bank)];
        if (n.struck)
            notes_.strike(bank, n, port);
        else
            notes_.hold(bank, n, port);
    }
    notes_.end_frame();
}

} // namespace txrd2r
