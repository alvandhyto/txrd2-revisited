#include "save/autosave.hpp"

#include "base/log.hpp"

#include <algorithm>

namespace txrd2r {

void Autosave::tick(const SystemConfig& config, bool settled)
{
    until_told_ = std::max(until_told_ - 1, 0);
    until_saved_told_ = std::max(until_saved_told_ - 1, 0);
    if (--until_look_ > 0) return;
    until_look_ = kEach;
    const bool unsaved = store_.unsaved(config);
    if (!unsaved) last_ = SystemDataStore::Auto::Nothing; // the player saved, or loaded
    if (!settled || !unsaved) {
        seen_.clear();
        return;
    }
    if (SaveState::same_but_time(seen_, store_.state().bytes())) save(config);
    else seen_ = store_.state().bytes();
}

void Autosave::flush(const SystemConfig& config, bool settled)
{
    if (settled && store_.unsaved(config)) save(config);
}

void Autosave::save(const SystemConfig& config)
{
    using Auto = SystemDataStore::Auto;
    seen_.clear();
    std::string error;
    const Auto result = store_.autosave(config, &error);
    const bool told = result == last_ && until_told_ > 0;
    last_ = result;
    switch (result) {
    case Auto::Nothing: break;
    case Auto::Saved:
        TXRD2R_LOG_INFO("autosave: done");
        if (until_saved_told_ == 0) notice_ = Notice::Saved;
        until_saved_told_ = kSavedAgain;
        break;
    case Auto::Waiting:
        until_look_ = kAfterTrouble;
        if (told) break;
        TXRD2R_LOG_INFO("autosave: the card holds another save; it waits for SAVE SYSTEM DATA");
        notice_ = Notice::Waiting;
        until_told_ = kWaitingAgain;
        break;
    case Auto::Failed:
        until_look_ = kAfterTrouble;
        if (told) break;
        TXRD2R_LOG_ERROR("autosave: %s", error.c_str());
        notice_ = Notice::Failed;
        until_told_ = kFailedAgain;
        break;
    }
}

} // namespace txrd2r
