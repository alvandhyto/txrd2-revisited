#include "audio/engine_player.hpp"

namespace txrd2r {

std::unique_ptr<EnginePlayer> EnginePlayer::load(const Vfs& vfs, EngineSound sound, AudioOutput& out, std::string* error)
{
    auto behind = LoadedBank::load(vfs, sound.behind.header, sound.behind.body, error);
    auto driver = LoadedBank::load(vfs, sound.driver.header, sound.driver.body, error);
    if (!behind || !driver) return nullptr;
    std::unique_ptr<EnginePlayer> p(new EnginePlayer(std::move(sound), out));
    p->behind_ = std::move(*behind);
    p->driver_ = std::move(*driver);
    return p;
}

void EnginePlayer::frame(float rpm, float limit_rpm, float pedal, bool from_driver, int port)
{
    if (from_driver != from_driver_) stop(); // 0x1DE350: the other view starts anew
    from_driver_ = from_driver;
    for (const SoundNote& n : voice_.frame(rpm, limit_rpm, pedal)) notes_.hold(from_driver ? driver_ : behind_, n, port);
    notes_.end_frame();
}

} // namespace txrd2r
