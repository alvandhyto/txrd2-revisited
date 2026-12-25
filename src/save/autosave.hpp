// When the game saves by itself (docs/dev/APP.md "Autosave"): soon after anything in the save state or the settings changed.
#pragma once

#include "save/system_data.hpp"

#include <optional>
#include <utility>
#include <vector>

namespace txrd2r {

class Autosave {
public:
    // The words on the screen after a save, or when there is none and the player should know.
    enum class Notice : u8 { Saved, Waiting, Failed };

    explicit Autosave(SystemDataStore& store) : store_(store) {}

    // Once a tick. `settled`: the state isn't between two steps of one thing. A change is saved once nothing else has changed for
    // kEach ticks.
    void tick(const SystemConfig& config, bool settled);
    // What is still to be saved is saved now: another mode begins, the app goes out of sight or ends.
    void flush(const SystemConfig& config, bool settled);

    // Whether leaving the game now loses nothing: what isn't saved yet will be in a moment.
    bool keeps_up() const { return store_.goes_on() && last_ != SystemDataStore::Auto::Waiting && last_ != SystemDataStore::Auto::Failed; }
    std::optional<Notice> take_notice() { return std::exchange(notice_, std::nullopt); }

    static constexpr int kEach = 15;                              // ticks from one look to the next
    static constexpr int kAfterTrouble = 5 * 60;                  // until the next attempt
    static constexpr int kSavedAgain = 10 * 60; // the next word of a save, where one follows the other (looking round a parking area)
    static constexpr int kWaitingAgain = 5 * 3600, kFailedAgain = 3600; // until the same trouble is told again

private:
    void save(const SystemConfig& config);

    SystemDataStore& store_;
    std::vector<u8> seen_; // the changed state at the last look
    std::optional<Notice> notice_;
    int until_look_ = 0, until_told_ = 0, until_saved_told_ = 0;
    SystemDataStore::Auto last_ = SystemDataStore::Auto::Nothing;
};

} // namespace txrd2r
