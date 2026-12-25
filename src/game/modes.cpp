#include "game/modes.hpp"

#include "base/log.hpp"
#include "game/boot.hpp"
#include "game/home_menu.hpp"

namespace txrd2r {

namespace {
ModeManager* g_manager = nullptr;
} // namespace

const char* mode_name(ModeId id)
{
    switch (id) {
    case ModeId::CarRun: return "CAR_RUN";
    case ModeId::HomeMenu: return "HOMEMENU";
    case ModeId::Initialize: return "INITIALIZE";
    case ModeId::Title: return "TITLE";
    case ModeId::Movie: return "MOVIE";
    case ModeId::Quit: return "QUIT";
    }
    return "?";
}

ModeManager& modes() { return *g_manager; }
void set_mode_manager(ModeManager* manager) { g_manager = manager; }

std::unique_ptr<Mode> ModeManager::create(ModeId id)
{
    switch (id) {
    case ModeId::Initialize: return make_initialize_mode();
    case ModeId::Movie: return make_movie_mode();
    case ModeId::Title: return make_title_mode();
    case ModeId::HomeMenu: return make_home_menu_mode();
    case ModeId::CarRun: return make_car_run_mode();
    case ModeId::Quit: return nullptr;
    }
    return nullptr;
}

void ModeManager::tick(GameContext& ctx)
{
    if (next_ != current_ || !mode_) {
        TXRD2R_LOG_INFO("mode %s (frame %llu)", mode_name(next_), static_cast<unsigned long long>(ctx.frame));
        current_ = next_;
        mode_ = create(current_);
        if (mode_) mode_->enter(ctx);
    }
    if (mode_) mode_->tick(ctx);
}

void ModeManager::draw(GameContext& ctx)
{
    if (mode_) mode_->draw(ctx);
}

} // namespace txrd2r
