// txrd2r: boots Tokyo Xtreme Racer: Drift 2 from the player's own disc image.
//
//   txrd2r <game.iso> [options]
//     --mods <dir>          add a mod override directory (repeatable; first added wins)
//     --size <W>x<H>        window size (default 1280x960)
//     --headless            no window: render offscreen with the software renderer (for scripts and tests)
//     --frames <N>          stop after N game frames
//     --shot <file.png>     save the last frame as PNG (use with --frames)
//     --press <F>[-<G>]:<button>  press a button on frame F, or hold it from F to G (start, cross, circle, up, down, left, right); repeatable
//     --controllers <1|2>   pretend one or two controllers are connected
//     --cards <dir>         where the emulated memory cards live (default: memcards beside the disc image; card 1 is <dir>/card1)
//     --keys <file>         where BUTTON CONFIG's KEYBOARD keeps the keys (default: keyboard.txt)
//     --extras <file>       where the port's own settings are kept, such as VIEW CONFIG's UNITS (default: extras.txt)
//     --no-extras           leave out what the original doesn't have (KEYBOARD in BUTTON CONFIG, UNITS and GRAPHICS in VIEW CONFIG)
//     --graphics <name=value>  one of GRAPHICS' settings for this run, by its name in the extras file; repeatable
//     --run <c:d:w:n>       with --mode car_run: the course (0-20), the way round, the weather (0-5), night (0 or 1)
//     --host [port]         open a room of VS BATTLE at once (docs/dev/ONLINE.md); headless runs then keep the clock's time
//     --join <where>        go to a friend's room: its code, or an address with or without a port
//     --mute                no sound (headless runs are muted unless --sound is given)

#include "audio/audio_out.hpp"
#include "audio/menu_sound.hpp"
#include "audio/music_player.hpp"
#include "audio/system_sounds.hpp"
#include "base/log.hpp"
#include "disc/build_archive.hpp"
#include "disc/disc_id.hpp"
#include "disc/iso9660.hpp"
#include "game/modes.hpp"
#include "game/race_session.hpp"
#include "game/system_config.hpp"
#include "game/versus_lobby.hpp"
#include "save/system_data.hpp"
#include "disc/exe_image.hpp"
#include "input/pad.hpp"
#include "net/room_code.hpp"
#include "render/renderer2d.hpp"
#include "vfs/vfs.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

using namespace txrd2r;

namespace {

struct Options {
    std::string iso;
    std::vector<std::string> mods;
    int width = 1280, height = 960;
    bool headless = false;
    long frames = -1;
    std::string shot;
    std::multimap<long, u16> presses;
    int controllers = 0;
    std::string cards; // --cards; empty: memcard::default_cards_dir()
    std::string keys = "keyboard.txt"; // --keys
    std::string extras_file = "extras.txt"; // --extras
    bool extras = true; // --no-extras
    bool sized = false;     // --size was given
    std::vector<std::pair<std::string, std::string>> graphics; // --graphics, instead of the file's
    bool mute = false;  // --mute; headless runs are muted unless --sound
    bool sound = false; // --controllers: pretend this many are connected (0 = what is plugged in)
    ModeId start = ModeId::Initialize; // --mode: start somewhere else, for scripted checks of one screen
    TestRun run; // --run: the course and its settings, with --mode car_run
    int race_rank = -1, race_number = 0; // --race: instead, a race of the Conquest: rank 0 to 2, its number, night, weather
    bool race_night = false;
    int race_weather = 0;
    int host = 0;     // --host: the port, 0 for no room
    std::string join; // --join
    int page = -1; // --page: with --mode homemenu, open this front-end page first (dev checks)
};

bool mode_by_name(const std::string& name, ModeId* out)
{
    for (const ModeId id : {ModeId::CarRun, ModeId::HomeMenu, ModeId::Initialize, ModeId::Title, ModeId::Movie}) {
        std::string n = mode_name(id);
        for (char& ch : n) ch = static_cast<char>(ch >= 'A' && ch <= 'Z' ? ch - 'A' + 'a' : ch);
        if (n == name) {
            *out = id;
            return true;
        }
    }
    return false;
}

u16 button_by_name(const std::string& name)
{
    static const std::map<std::string, u16> names = {
        {"start", kPadStart}, {"select", kPadSelect}, {"cross", kPadCross}, {"circle", kPadCircle},
        {"triangle", kPadTriangle}, {"square", kPadSquare}, {"up", kPadUp}, {"down", kPadDown},
        {"left", kPadLeft}, {"right", kPadRight}, {"l1", kPadL1}, {"r1", kPadR1}, {"l2", kPadL2}, {"r2", kPadR2},
    };
    const auto it = names.find(name);
    return it == names.end() ? 0 : it->second;
}

bool parse_args(int argc, char** argv, Options* o)
{
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto value = [&]() -> std::string { return i + 1 < argc ? argv[++i] : ""; };
        if (a == "--mods") o->mods.push_back(value());
        else if (a == "--cards") o->cards = value();
        else if (a == "--keys") o->keys = value();
        else if (a == "--extras") o->extras_file = value();
        else if (a == "--no-extras") o->extras = false;
        else if (a == "--size") {
            if (std::sscanf(value().c_str(), "%dx%d", &o->width, &o->height) != 2) return false;
            o->sized = true;
        } else if (a == "--graphics") {
            const std::string v = value();
            const auto equals = v.find('=');
            if (equals == std::string::npos) return false;
            o->graphics.emplace_back(v.substr(0, equals), v.substr(equals + 1));
        } else if (a == "--headless") o->headless = true;
        else if (a == "--frames") o->frames = std::strtol(value().c_str(), nullptr, 10);
        else if (a == "--shot") o->shot = value();
        else if (a == "--press") {
            const std::string v = value();
            const auto colon = v.find(':');
            const u16 b = colon == std::string::npos ? 0 : button_by_name(v.substr(colon + 1));
            if (!b) return false;
            char* end = nullptr;
            const long from = std::strtol(v.c_str(), &end, 10), to = *end == '-' ? std::strtol(end + 1, nullptr, 10) : from;
            for (long f = from; f <= to; ++f) o->presses.emplace(f, b);
        } else if (a == "--mute") {
            o->mute = true;
        } else if (a == "--sound") {
            o->sound = true;
        } else if (a == "--controllers") {
            o->controllers = static_cast<int>(std::strtol(value().c_str(), nullptr, 10));
            if (o->controllers < 1 || o->controllers > 2) return false;
        } else if (a == "--host" || a == "--join") {
            o->start = ModeId::HomeMenu;
            o->page = 47;
            if (a == "--join") {
                o->join = value();
                if (o->join.empty()) return false;
                continue;
            }
            o->host = net::kDefaultPort;
            if (i + 1 < argc && argv[i + 1][0] >= '0' && argv[i + 1][0] <= '9') o->host = static_cast<int>(std::strtol(argv[++i], nullptr, 10));
            if (o->host < 1 || o->host > 65535) return false;
        } else if (a == "--page") {
            o->page = static_cast<int>(std::strtol(value().c_str(), nullptr, 10));
        } else if (a == "--run") {
            int night = 0;
            if (std::sscanf(value().c_str(), "%d:%d:%d:%d", &o->run.course, &o->run.direction, &o->run.weather, &night) < 1) return false;
            o->run.night = night != 0;
        } else if (a == "--race") {
            int night = 0;
            if (std::sscanf(value().c_str(), "%d:%d:%d:%d", &o->race_rank, &o->race_number, &night, &o->race_weather) < 2) return false;
            o->race_night = night != 0;
        } else if (a == "--mode") {
            if (!mode_by_name(value(), &o->start)) return false;
        } else if (a.rfind("--", 0) == 0) return false;
        else if (o->iso.empty()) o->iso = a;
        else return false;
    }
    return !o->iso.empty() && o->width > 0 && o->height > 0;
}

// The window's shape: 16:9 for a wide picture, 4:3 else, as high as it is or as the display lets it be.
void shape_window(SDL_Window* window, bool wide)
{
    int w = 0, h = 0;
    SDL_GetWindowSize(window, &w, &h);
    const float shape = wide ? 16.0f / 9 : 4.0f / 3;
    SDL_Rect room{};
    if (SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(window), &room)) {
        int top = 0, left = 0, bottom = 0, right = 0;
        SDL_GetWindowBordersSize(window, &top, &left, &bottom, &right);
        h = std::min({h, room.h - top - bottom, static_cast<int>(static_cast<float>(room.w - left - right) / shape)});
    }
    if (h < 1) return;
    SDL_SetWindowSize(window, static_cast<int>(std::lround(static_cast<float>(h) * shape)), h);
    SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
}

} // namespace

int main(int argc, char** argv)
{
    Options opt;
    if (!parse_args(argc, argv, &opt)) {
        std::fprintf(stderr,
                     "usage: txrd2r <game.iso> [--mods dir] [--size WxH] [--headless] [--frames N] [--shot out.png]"
                     " [--press F[-G]:button] [--controllers 1|2] [--cards dir] [--keys file] [--extras file] [--no-extras] [--graphics name=value] [--host [port]] [--join where] [--mute] [--sound] [--mode homemenu|title|movie|initialize|car_run] [--page N] [--run course:way:weather:night] [--race rank:number:night:weather]\n");
        return 2;
    }
    if (opt.headless && !opt.sound) opt.mute = true;

    // Disc first: nothing else is worth starting without a supported disc.
    std::string error;
    auto iso = IsoImage::open(opt.iso, &error);
    if (!iso) {
        TXRD2R_LOG_ERROR("%s", error.c_str());
        return 1;
    }
    const auto disc = identify_disc(*iso, &error);
    if (!disc) {
        TXRD2R_LOG_ERROR("%s", error.c_str());
        return 1;
    }
    if (!disc->release) {
        TXRD2R_LOG_ERROR("unsupported disc: %s (sha1 %s). Supported: Tokyo Xtreme Racer: Drift 2, NTSC-U.",
                         disc->cnf.exe_name.c_str(), disc->exe_sha1.c_str());
        return 1;
    }
    TXRD2R_LOG_INFO("disc: %s, %s", disc->release->title, disc->release->region);
    auto archive = BuildArchive::open(*iso, &error);
    if (!archive) {
        TXRD2R_LOG_ERROR("%s", error.c_str());
        return 1;
    }
    Vfs vfs(*archive);
    for (const auto& m : opt.mods) vfs.add_override_dir(m);

    if (opt.headless) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    }
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        TXRD2R_LOG_ERROR("SDL_Init: %s", SDL_GetError());
        return 1;
    }
    SDL_Window* window = SDL_CreateWindow("Tokyo Xtreme Racer: Drift 2 (txrd2r)", opt.width, opt.height,
                                          SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!window) {
        TXRD2R_LOG_ERROR("SDL_CreateWindow: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    // SDL_GPU (Vulkan / Metal) where it runs: the 2D renderer and the 3D car share one device (docs/dev/APP.md,
    // RENDER3D.md "GPU renderer"). Headless runs, TXRD2R_NO_GPU and machines without a usable GPU take SDL's
    // ordinary renderer, with the 3D drawn in software.
    SDL_GPUDevice* gpu = nullptr;
    SDL_Renderer* sdl_renderer = nullptr;
    if (!opt.headless && !std::getenv("TXRD2R_NO_GPU")) {
        gpu = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_MSL, false, nullptr);
        if (gpu) {
            sdl_renderer = SDL_CreateGPURenderer(gpu, window);
            if (!sdl_renderer) {
                TXRD2R_LOG_INFO("GPU renderer unavailable (%s): software 3D", SDL_GetError());
                SDL_DestroyGPUDevice(gpu);
                gpu = nullptr;
            } else {
                TXRD2R_LOG_INFO("GPU device: %s", SDL_GetGPUDeviceDriver(gpu));
            }
        } else {
            TXRD2R_LOG_INFO("no GPU device (%s): software 3D", SDL_GetError());
        }
    }
    if (!sdl_renderer) sdl_renderer = SDL_CreateRenderer(window, nullptr);
    if (!sdl_renderer) {
        TXRD2R_LOG_ERROR("SDL_CreateRenderer: %s", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    if (!opt.headless) SDL_SetRenderVSync(sdl_renderer, 1);
    TXRD2R_LOG_INFO("renderer: %s", SDL_GetRendererName(sdl_renderer));

    int rc = 0;
    {
        Renderer2D renderer(sdl_renderer, vfs);
        // Sound: the system bank behind the menu sounds (sound_bank.md §4). Headless runs stay silent unless asked.
        AudioOutput audio;
        SystemSounds system_sounds;
        // The option settings (frontend.md §6.2). They start at their defaults; the autoload at boot (frontend.md §8.5)
        // and LOAD SYSTEM DATA read them from the emulated card 1 (memcard.md).
        SystemConfig config;
        std::optional<ExeImage> exe;
        if (std::string(disc->release->id) == "us") exe = ExeImage::load(*iso, *disc, &error);
        std::optional<ExeImage> sound_library;
        if (const auto file = iso->find("IRX/LIBSD.IRX"))
            if (auto bytes = iso->read_all(*file)) sound_library = ExeImage::from_bytes(std::move(*bytes), &error);
        auto icon = vfs.load(memcard::kIconEntry, &error);
        const std::filesystem::path cards = opt.cards.empty() ? memcard::default_cards_dir(opt.iso, std::filesystem::current_path())
                                                              : std::filesystem::absolute(opt.cards);
        SystemDataStore system_data(memcard::CardFolder(cards / "card1"),
                                    icon ? std::move(*icon) : std::vector<u8>{}, exe ? &*exe : nullptr);
        TXRD2R_LOG_INFO("saves: %s (%s)", system_data.card().root().string().c_str(),
                        system_data.has_save() ? "system data found" : "no system data yet");
        const bool sound = !opt.mute && audio.open();
        if (sound && system_sounds.load(vfs)) {
            set_menu_sound_handler([&](u8 id, u8 note, u8 volume) {
                // sound_bank.md §4 (0x1D80E0): the SE volume option scales the request, volume × setting / 15.
                system_sounds.play(audio, id, note, scale_se_request(volume, config.se_volume), sound_port(config.se_volume));
            });
        }
        PadInput input;
        KeyBindings keys = opt.extras ? KeyBindings::load(opt.keys) : KeyBindings::defaults();
        Extras extras = opt.extras ? Extras::load(opt.extras_file) : Extras{};
        for (const auto& [name, setting] : opt.graphics)
            if (!extras.graphics.read(name, setting)) TXRD2R_LOG_ERROR("no such graphics setting: %s", name.c_str());
        Graphics shown = extras.graphics; // what the window and the renderer were told last
        renderer.set_graphics(shown);
        if (!opt.sized && shown.wide) shape_window(window, true);
        if (shown.full_screen) SDL_SetWindowFullscreen(window, true);
        if (opt.controllers) input.force_controllers(opt.controllers);
        ModeManager manager(opt.start);
        set_mode_manager(&manager);
        MusicPlayer music(vfs, sound ? &audio : nullptr);
        MusicPlayer place_sounds(vfs, sound ? &audio : nullptr, AudioOutput::Stream::Place);
        const bool streams = sound && music.ok() && place_sounds.ok();
        GameContext ctx{vfs, renderer, {}, 0, sound ? &audio : nullptr, streams ? &music : nullptr, streams ? &place_sounds : nullptr, &config,
                        &system_data};
        if (opt.extras) {
            ctx.keys = &keys;
            ctx.keys_file = opt.keys;
            ctx.extras = &extras;
            ctx.extras_file = opt.extras_file;
        }
        // --mode homemenu goes straight to the main menu: it counts as a later visit, so the save is read here.
        ctx.exe = exe ? &*exe : nullptr;
        ctx.sound_library = sound_library ? &*sound_library : nullptr;
        ctx.test_run = opt.run;
        ctx.home_menu_visited = opt.start == ModeId::HomeMenu;
        if (opt.start == ModeId::HomeMenu || opt.start == ModeId::CarRun) {
            ctx.home_menu_return_page = opt.page;
            // no page 1 on the way in: load card 1's system data, as the autoload at boot would have
            if (system_data.load(config) != memcard::LoadStatus::Ok) TXRD2R_LOG_INFO("no system data on card 1");
        }

        bool running = true;
        const bool versus = opt.host != 0 || !opt.join.empty();
        if (versus && opt.extras && exe) {
            const u32 disc = VersusLobby::disc_mark(*exe, vfs);
            ctx.versus = opt.host != 0 ? VersusLobby::host(static_cast<u16>(opt.host), disc, &error) : VersusLobby::join(opt.join, disc, &error);
            if (!ctx.versus) TXRD2R_LOG_ERROR("versus: %s", error.c_str());
        }
        if (opt.race_rank >= 0) {
            const auto tables = RaceTables::load(vfs, &error);
            const RaceEntry* race = tables ? tables->race(opt.race_rank, opt.race_number) : nullptr;
            if (!race) {
                TXRD2R_LOG_ERROR("no such race");
                running = false;
                rc = 1;
            } else {
                ctx.race = std::make_shared<RaceSession>(organised_race(*race, opt.race_number, true, {opt.race_weather, 0, opt.race_night, true}));
                ctx.test_run = ctx.race->run;
            }
        }

        // Fixed 60 Hz game ticks; frames are drawn as often as the display allows (CLAUDE.md, physics at 60 Hz).
        const Uint64 tick_ns = 1000000000ull / 60;
        Uint64 last = SDL_GetTicksNS();
        Uint64 accumulator = tick_ns; // run the first tick immediately
        while (running && !manager.quitting()) {
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_EVENT_QUIT) running = false;
                // The system has its own ways in and out of the full screen: the setting follows.
                if (e.type == SDL_EVENT_WINDOW_ENTER_FULLSCREEN || e.type == SDL_EVENT_WINDOW_LEAVE_FULLSCREEN)
                    shown.full_screen = extras.graphics.full_screen = e.type == SDL_EVENT_WINDOW_ENTER_FULLSCREEN;
                input.handle_event(e);
            }
            const Uint64 now = SDL_GetTicksNS();
            accumulator += opt.headless && !versus ? tick_ns : now - last; // headless runs as fast as it can
            last = now;
            int ticks = 0;
            while (accumulator >= tick_ns && ticks < 4) { // never spiral after a stall
                for (auto [it, end] = opt.presses.equal_range(static_cast<long>(ctx.frame)); it != end; ++it)
                    input.inject(it->second);
                input.set_bindings(keys);
                ctx.pad = input.next_frame();
                if (ctx.versus) ctx.versus->tick(SDL_GetTicks());
                manager.tick(ctx);
                // frontend.md §6.6: the BGM volume option sets the music channels' volume.
                if (ctx.music) {
                    ctx.music->set_gain(bgm_gain(config.bgm_volume));
                    ctx.music->tick();
                    ctx.place_sounds->tick();
                }
                ++ctx.frame;
                accumulator -= tick_ns;
                ++ticks;
            }
            if (accumulator > tick_ns) accumulator = tick_ns;

            renderer.show_keys(opt.extras && ctx.pad.keyboard ? &keys : nullptr);
            renderer.show_metric(ctx.metric());
            if (const Graphics& wanted = extras.graphics; !(wanted == shown)) {
                if (wanted.full_screen != shown.full_screen) SDL_SetWindowFullscreen(window, wanted.full_screen);
                else if (wanted.wide != shown.wide && !wanted.full_screen) shape_window(window, wanted.wide);
                shown = wanted;
                renderer.set_graphics(shown);
            }
            renderer.begin_frame({0, 0, 0, 255});
            manager.draw(ctx);
            const bool last_frame = opt.frames >= 0 && static_cast<long>(ctx.frame) >= opt.frames;
            if (last_frame && !opt.shot.empty()) {
                if (renderer.screenshot(opt.shot)) {
                    TXRD2R_LOG_INFO("saved %s (frame %llu, mode %s)", opt.shot.c_str(),
                                    static_cast<unsigned long long>(ctx.frame), mode_name(manager.current()));
                } else {
                    rc = 1;
                }
            }
            renderer.end_frame();
            if (last_frame) running = false;
        }
        set_mode_manager(nullptr);
    }
    SDL_DestroyRenderer(sdl_renderer);
    if (gpu) SDL_DestroyGPUDevice(gpu);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return rc;
}
