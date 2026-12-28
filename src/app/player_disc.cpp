#include "app/player_disc.hpp"

#include "base/log.hpp"

#include <SDL3/SDL.h>

#include <fstream>
#include <iterator>

namespace txrd2r {

namespace {

constexpr const char* kKeptFile = "disc.txt"; // the path and nothing else

struct Picked {
    SDL_AtomicInt done{};
    std::string path;
};

// May come from another thread, and with no files when the dialog was cancelled.
void SDLCALL dialog_done(void* to, const char* const* files, int)
{
    Picked& picked = *static_cast<Picked*>(to);
    if (!files) TXRD2R_LOG_ERROR("file dialog: %s", SDL_GetError());
    else if (*files) picked.path = *files;
    SDL_SetAtomicInt(&picked.done, 1);
}

} // namespace

std::filesystem::path app_folder()
{
    char* const folder = SDL_GetPrefPath(nullptr, "txrd2r");
    if (!folder) {
        TXRD2R_LOG_ERROR("no folder for the app's files: %s", SDL_GetError());
        return {};
    }
    std::filesystem::path path = folder;
    SDL_free(folder);
    return path;
}

std::filesystem::path kept_disc(const std::filesystem::path& folder)
{
    std::ifstream f(folder / kKeptFile, std::ios::binary);
    std::string path(std::istreambuf_iterator<char>(f), {});
    while (!path.empty() && (path.back() == '\n' || path.back() == '\r')) path.pop_back();
    return path;
}

void keep_disc(const std::filesystem::path& folder, const std::filesystem::path& disc)
{
    if (kept_disc(folder) == disc) return;
    std::ofstream f(folder / kKeptFile, std::ios::binary | std::ios::trunc);
    f << disc.string() << '\n';
    if (!f.flush()) TXRD2R_LOG_ERROR("can't remember the disc image in %s", folder.string().c_str());
}

std::filesystem::path pick_disc(const std::string& reason)
{
    const SDL_MessageBoxButtonData buttons[] = {{SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Quit"},
                                                {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Choose Disc Image..."}};
    const SDL_MessageBoxData box{SDL_MESSAGEBOX_INFORMATION, nullptr, "Tokyo Xtreme Racer: Drift 2", reason.c_str(), 2, buttons, nullptr};
    int pressed = 0;
    if (!SDL_ShowMessageBox(&box, &pressed)) TXRD2R_LOG_ERROR("%s: %s", reason.c_str(), SDL_GetError());
    if (pressed != 1) return {};
    static const SDL_DialogFileFilter kIso{"Disc image", "iso"};
    Picked picked;
    SDL_ShowOpenFileDialog(dialog_done, &picked, nullptr, &kIso, 1, nullptr, false);
    while (!SDL_GetAtomicInt(&picked.done)) { // the dialog needs the events handled
        SDL_PumpEvents();
        SDL_Delay(10);
    }
    return picked.path;
}

} // namespace txrd2r
