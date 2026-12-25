#include "audio/menu_sound.hpp"

#include "base/log.hpp"

namespace txrd2r {

namespace {
u8 g_last = 0xFF;
std::function<void(u8, u8, u8)> g_handler;
} // namespace

void set_menu_sound_handler(std::function<void(u8 id, u8 note, u8 volume)> handler) { g_handler = std::move(handler); }

void play_menu_sound(u8 n)
{
    g_last = n;
    if (n >= kMenuSoundIds.size()) return;
    if (g_handler) g_handler(kMenuSoundIds[n], kMenuSoundNote, kMenuSoundVolume);
    else TXRD2R_LOG_INFO("menu sound %u (system sound %u)", n, kMenuSoundIds[n]);
}

void play_system_sound(u8 id, u8 note)
{
    if (g_handler) g_handler(id, note, kMenuSoundVolume);
    else TXRD2R_LOG_INFO("system sound %u", id);
}

u8 last_menu_sound() { return g_last; }

} // namespace txrd2r
