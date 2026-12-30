// txrd2r: boots Tokyo Xtreme Racer: Drift 2 from the player's own disc image.
//
//   txrd2r [game.iso] [options]     without a disc image it asks for one and remembers it, as an app (docs/dev/MAC.md)
//     --mods <dir>          add a mod override directory (repeatable; first added wins)
//     --size <W>x<H>        window size (default 1280x960)
//     --headless            no window: render offscreen with the software renderer (for scripts and tests)
//     --frames <N>          stop after N game frames
//     --shot <file.png>     save the last frame as PNG (use with --frames)
//     --press <F>[-<G>]:<button>  press a button on frame F, or hold it from F to G (start, cross, circle, up, down, left, right); repeatable
//     --controllers <1|2>   pretend one or two controllers are connected
//     --cards <dir>         where the emulated memory cards live (default: memcards beside the disc image; card 1 is <dir>/card1)
//     --keys <file>         where BUTTON CONFIG's KEYBOARD keeps the keys (default: keyboard.txt; in the app's own folder without <game.iso>)
//     --extras <file>       where the port's own settings are kept, such as GAME CONFIG's UNITS (default: extras.txt, as above)
//     --no-extras           leave out what the original doesn't have (KEYBOARD in BUTTON CONFIG, UNITS in GAME CONFIG, GRAPHICS)
//     --graphics <name=value>  one of GRAPHICS' settings for this run, by its name in the extras file; repeatable
//     --between <share>     draw every picture this far between the last two ticks, 0 to 1, as FRAME RATE 120 does by the clock
//     --run <c:d:w:n>       with --mode car_run: the course (0-20), the way round, the weather (0-5), night (0 or 1)
//     --host [port]         open a room of VS BATTLE at once (docs/dev/ONLINE.md); headless runs then keep the clock's time
//     --join <where>        go to a friend's room: its code, or an address with or without a port
//     --touch               the touch controls (docs/dev/TOUCH.md), worked with the mouse where there is no touch screen
//     --tap <F>[-<G>]:<x>,<y>[><x2>,<y2>]  with --touch, a finger on the window from frame F to G, moving to the second place; both in
//                           shares of the window, 0 to 1; repeatable
//     --tilt <degrees>      with --touch, for GYRO: the phone turned this far to the right
//     --mute                no sound (headless runs are muted unless --sound is given)

#include "app/player_disc.hpp"
#include "audio/audio_out.hpp"
#include "audio/menu_sound.hpp"
#include "audio/music_player.hpp"
#include "audio/system_sounds.hpp"
#include "base/log.hpp"
#include "disc/build_archive.hpp"
#include "disc/disc_id.hpp"
#include "disc/iso9660.hpp"
#include "game/course_echo.hpp"
#include "game/modes.hpp"
#include "game/race_session.hpp"
#include "game/system_config.hpp"
#include "game/versus_lobby.hpp"
#include "save/autosave.hpp"
#include "save/system_data.hpp"
#include "disc/exe_image.hpp"
#include "input/pad.hpp"
#include "input/touch.hpp"
#include "menu/tap_targets.hpp"
#include "menu/fps_counter.hpp"
#include "menu/rimmed_text.hpp"
#include "menu/touch_view.hpp"
#include "net/room_code.hpp"
#include "platform/phone.hpp"
#include "render/picture_clock.hpp"
#include "render/renderer2d.hpp"
#include "vfs/vfs.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace txrd2r;

namespace {

struct ScriptedFinger { // --tap
    long from = 0, to = 0;
    float x = 0, y = 0, x2 = 0, y2 = 0; // shares of the window
};

struct Options {
    std::string iso;
    std::vector<std::string> mods;
    int width = 1280, height = 960;
    bool headless = false;
    long frames = -1;
    std::string shot;
    std::optional<bool> autosave; // else on, but not for a script
    std::multimap<long, u16> presses;
    int controllers = 0;
    std::string cards; // --cards; empty: memcard::default_cards_dir()
    std::string keys; // --keys; empty: keyboard.txt
    std::string extras_file; // --extras; empty: extras.txt
    bool extras = true; // --no-extras
    std::string photos; // --photos; empty: photos_folder()
    int photo_size = 0; // --photo-size
    bool sized = false;     // --size was given
    std::vector<std::pair<std::string, std::string>> graphics; // --graphics, instead of the file's
    bool touch = kPhone; // --touch
    std::vector<ScriptedFinger> taps; // --tap
    std::optional<float> tilt; // --tilt
    std::optional<float> between; // --between
    bool timing = false; // --timing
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

// --timing: how long pictures take the processor, then the graphics chip, which is waited for. What the 2D renderer still holds
// back, the meters and the way to the window, isn't in it.
class PictureTiming {
public:
    void frame(u64 began, SDL_GPUDevice* gpu)
    {
        const u64 made = SDL_GetTicksNS();
        SDL_WaitForGPUIdle(gpu);
        const u64 done = SDL_GetTicksNS();
        making_ += made - began;
        drawing_ += done - made;
        longest_ = std::max(longest_, done - began);
        if (++pictures_ < 60) return;
        const auto ms = [](u64 ns) { return static_cast<double>(ns) / 1e6; };
        TXRD2R_LOG_INFO("timing: processor %.2f ms, graphics %.2f ms, longest together %.2f ms", ms(making_) / pictures_, ms(drawing_) / pictures_, ms(longest_));
        *this = {};
    }

private:
    u64 making_ = 0, drawing_ = 0, longest_ = 0;
    int pictures_ = 0;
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
        else if (a == "--photos") o->photos = value();
        else if (a == "--photo-size") o->photo_size = std::clamp(static_cast<int>(std::strtol(value().c_str(), nullptr, 10)), 64, 8192);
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
        else if (a == "--autosave" || a == "--no-autosave") o->autosave = a == "--autosave";
        else if (a == "--press") {
            const std::string v = value();
            const auto colon = v.find(':');
            const u16 b = colon == std::string::npos ? 0 : button_by_name(v.substr(colon + 1));
            if (!b) return false;
            char* end = nullptr;
            const long from = std::strtol(v.c_str(), &end, 10), to = *end == '-' ? std::strtol(end + 1, nullptr, 10) : from;
            for (long f = from; f <= to; ++f) o->presses.emplace(f, b);
        } else if (a == "--touch") {
            o->touch = true;
        } else if (a == "--tap") {
            const std::string v = value();
            ScriptedFinger t;
            char* end = nullptr;
            t.from = t.to = std::strtol(v.c_str(), &end, 10);
            if (*end == '-') t.to = std::strtol(end + 1, &end, 10);
            const int read = std::sscanf(end, ":%f,%f>%f,%f", &t.x, &t.y, &t.x2, &t.y2);
            if (read != 2 && read != 4) return false;
            if (read == 2) t.x2 = t.x, t.y2 = t.y;
            o->touch = true;
            o->taps.push_back(t);
        } else if (a == "--tilt") {
            o->touch = true;
            o->tilt = std::strtof(value().c_str(), nullptr);
        } else if (a == "--between") {
            o->between = std::clamp(std::strtof(value().c_str(), nullptr), 0.0f, 1.0f);
        } else if (a == "--timing") {
            o->timing = true;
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
    return (kPhone || !o->iso.empty() || !o->headless) && o->width > 0 && o->height > 0;
}

// Where the photo mode's pictures go: among the player's own.
std::filesystem::path photos_folder()
{
#if defined(SDL_PLATFORM_IOS)
    return phone_folder() / "Photos";
#else
    if (const char* pictures = SDL_GetUserFolder(SDL_FOLDER_PICTURES)) return std::filesystem::path(pictures) / "TXR Drift 2";
    return std::filesystem::current_path() / "photos";
#endif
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

// How long the window's screen shows a picture, ns; 0 when the system doesn't say.
Uint64 screen_refresh(SDL_Window* window)
{
    const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
    return mode && mode->refresh_rate > 0 ? static_cast<Uint64>(std::llround(1e9 / static_cast<double>(mode->refresh_rate))) : 0;
}

struct Disc {
    std::unique_ptr<IsoImage> iso;
    std::optional<DiscInfo> id;
    std::unique_ptr<BuildArchive> archive;
};

std::optional<Disc> open_disc(const std::filesystem::path& path, std::string* error)
{
    Disc d;
    d.iso = IsoImage::open(path, error);
    if (!d.iso) return std::nullopt;
    d.id = identify_disc(*d.iso, error);
    if (!d.id) return std::nullopt;
    if (!d.id->release) {
        *error = "unsupported disc: " + d.id->cnf.exe_name + " (sha1 " + d.id->exe_sha1 + "). Supported: Tokyo Xtreme Racer: Drift 2, NTSC-U.";
        return std::nullopt;
    }
    TXRD2R_LOG_INFO("disc: %s, %s", d.id->release->title, d.id->release->region);
    d.archive = BuildArchive::open(*d.iso, error);
    if (!d.archive) return std::nullopt;
    return d;
}

#if defined(SDL_PLATFORM_IOS)
// On a phone the player chooses the disc image once, and it is asked for again when it is gone or isn't the game.
std::optional<Disc> phone_disc_of_player(SDL_Window* window, std::string* iso)
{
    std::string error;
    std::filesystem::path path = phone_disc();
    std::string reason = "This app has none of the game in it. It plays from your own disc image, an .iso file. Choose it in Files; it stays where it is.";
    for (;;) {
        if (!path.empty()) {
            if (auto disc = open_disc(path, &error)) {
                keep_phone_disc();
                *iso = path.string();
                return disc;
            }
            TXRD2R_LOG_ERROR("%s", error.c_str());
            forget_phone_disc();
            reason = "That file can't be played: " + error + "\n\nIf it is in iCloud, download it to the phone first.";
        }
        path = pick_phone_disc(window, reason);
    }
}
#endif

// Started without a disc image: the one of the last time, else the player is asked until one can be played. Nothing: they would rather quit.
std::optional<Disc> chosen_disc_of_player(const std::filesystem::path& folder, std::string* iso)
{
    std::string error;
    std::filesystem::path path = kept_disc(folder);
    std::string reason = "This app has none of the game in it. It plays from your own disc image, an .iso file. Choose it once; it stays where it is, "
                         "and your saves are kept beside it.";
    for (;;) {
        if (!path.empty()) {
            if (auto disc = open_disc(path, &error)) {
                keep_disc(folder, path);
                *iso = path.string();
                return disc;
            }
            TXRD2R_LOG_ERROR("%s", error.c_str());
            reason = path.string() + " can't be played: " + error;
        }
        path = pick_disc(reason);
        if (path.empty()) return std::nullopt;
    }
}

// The phone's sensors, which run only while they steer.
class PhoneTilt {
public:
    PhoneTilt() = default;
    PhoneTilt(const PhoneTilt&) = delete;
    PhoneTilt& operator=(const PhoneTilt&) = delete;
    ~PhoneTilt() { close(); }

    // Once a tick; nothing without sensors.
    std::optional<float> tick(bool wanted, SDL_Window* window, float full_lock_degrees)
    {
        if (!wanted) {
            close();
            return std::nullopt;
        }
        if (!open_) open();
        TiltSteering::Axes pull{}, turning{};
        if (!pull_ || !SDL_GetSensorData(pull_, pull.data(), static_cast<int>(pull.size()))) return std::nullopt;
        const bool turns = turning_ && SDL_GetSensorData(turning_, turning.data(), static_cast<int>(turning.size()));
        tilt_.step(pull, turns ? std::optional(turning) : std::nullopt, 1.0f / 60);
        const bool flipped = SDL_GetCurrentDisplayOrientation(SDL_GetDisplayForWindow(window)) == SDL_ORIENTATION_LANDSCAPE_FLIPPED;
        return tilt_.steer(flipped, full_lock_degrees).value_or(0.0f);
    }

private:
    void open()
    {
        open_ = true;
        if (!SDL_InitSubSystem(SDL_INIT_SENSOR)) return;
        ready_ = true;
        int count = 0;
        SDL_SensorID* const all = SDL_GetSensors(&count);
        for (int i = 0; all && i < count; ++i) {
            const SDL_SensorType type = SDL_GetSensorTypeForID(all[i]);
            if (type == SDL_SENSOR_ACCEL && !pull_) pull_ = SDL_OpenSensor(all[i]);
            if (type == SDL_SENSOR_GYRO && !turning_) turning_ = SDL_OpenSensor(all[i]);
        }
        SDL_free(all);
        if (!pull_) TXRD2R_LOG_INFO("no motion sensor: GYRO steers with the buttons");
    }
    void close()
    {
        if (!open_) return;
        if (pull_) SDL_CloseSensor(pull_);
        if (turning_) SDL_CloseSensor(turning_);
        if (ready_) SDL_QuitSubSystem(SDL_INIT_SENSOR);
        pull_ = turning_ = nullptr;
        open_ = ready_ = false;
        tilt_.reset();
    }

    SDL_Sensor *pull_ = nullptr, *turning_ = nullptr;
    bool open_ = false, ready_ = false;
    TiltSteering tilt_;
};

// What Autosave tells, for a moment at the top of the menus, between the date and the money.
class AutosaveNotice {
public:
    void show(Autosave::Notice what)
    {
        what_ = what;
        left_ = what == Autosave::Notice::Saved ? kShort : kLong;
    }
    void tick() { left_ = std::max(left_ - 1, 0); }
    void draw(Renderer2D& r) const
    {
        if (left_ == 0) return;
        const std::string text = what_ == Autosave::Notice::Saved    ? "AUTOSAVED"
                                 : what_ == Autosave::Notice::Failed ? "AUTOSAVE FAILED"
                                                                     : "AUTOSAVE STARTS ONCE YOU SAVE THIS GAME";
        const int width = rimmed_text_width(text);
        const std::string name = "notice/" + text;
        const Texture* t = r.find_texture(name);
        if (!t) t = r.texture_from_rgba(name, static_cast<u32>(width), kRimmedTextHeight, draw_rimmed_text(text, width, kRimmedTextHeight));
        if (!t) return;
        // from the 640x448 space to that of draw_over()
        const auto zero = r.to_screen(0, 0), one = r.to_screen(1, 1);
        const float across = 1 / (one[0] - zero[0]), down = 1 / (one[1] - zero[1]);
        const float w = static_cast<float>(width), h = kRimmedTextHeight;
        r.draw_over(*t, (kMiddle - w / 2 - zero[0]) * across, (kTop - zero[1]) * down, w * across, h * down,
                    std::min(1.0f, static_cast<float>(left_) / kFade));
    }

private:
    static constexpr int kShort = 90, kLong = 360, kFade = 20; // ticks
    static constexpr float kMiddle = 340, kTop = 8;

    Autosave::Notice what_ = Autosave::Notice::Saved;
    int left_ = 0;
};

// While the app is out of sight a phone lets nothing be drawn, and stops it soon after. The system tells of it in the middle of
// SDL's event handling, so this only takes a note.
std::atomic<bool> g_away{false};

bool SDLCALL watch_app(void*, SDL_Event* e)
{
    if (e->type == SDL_EVENT_WILL_ENTER_BACKGROUND || e->type == SDL_EVENT_DID_ENTER_BACKGROUND) g_away = true;
    if (e->type == SDL_EVENT_DID_ENTER_FOREGROUND) g_away = false;
    return true;
}

} // namespace

int main(int argc, char** argv)
{
    Options opt;
    if (!parse_args(argc, argv, &opt)) {
        std::fprintf(stderr,
                     "usage: txrd2r [game.iso] [--mods dir] [--size WxH] [--headless] [--frames N] [--shot out.png]"
                     " [--press F[-G]:button] [--controllers 1|2] [--cards dir] [--keys file] [--extras file] [--no-extras] [--photos dir] [--photo-size pixels] [--autosave] [--no-autosave] [--graphics name=value] [--between share] [--host [port]] [--join where] [--timing] [--mute] [--sound] [--mode homemenu|title|movie|initialize|car_run] [--page N] [--run course:way:weather:night] [--race rank:number:night:weather]\n");
        return 2;
    }
    if (opt.headless && !opt.sound) opt.mute = true;

    // Disc first: nothing else is worth starting without a supported disc. A phone needs its window to ask for one, an app SDL.
    std::string error;
    std::optional<Disc> player_disc;
    const bool as_app = !kPhone && opt.iso.empty();
    if (!kPhone && !as_app) {
        player_disc = open_disc(opt.iso, &error);
        if (!player_disc) {
            TXRD2R_LOG_ERROR("%s", error.c_str());
            return 1;
        }
    }

    if (opt.headless) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    }
    if (opt.touch) {
        SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
        if (!kPhone) SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "1");
    }
    if (kPhone) {
        SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
        SDL_SetHint(SDL_HINT_IOS_HIDE_HOME_INDICATOR, "2"); // a thumb near the edge takes two swipes to leave the game
    }
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        TXRD2R_LOG_ERROR("SDL_Init: %s", SDL_GetError());
        return 1;
    }
    const std::filesystem::path folder = as_app ? app_folder() : std::filesystem::path{}; // else the current one
    if (as_app) {
        player_disc = chosen_disc_of_player(folder, &opt.iso);
        if (!player_disc) {
            SDL_Quit();
            return 0;
        }
    }
    if (opt.keys.empty()) opt.keys = (folder / "keyboard.txt").string();
    if (opt.extras_file.empty()) opt.extras_file = (folder / "extras.txt").string();
    SDL_Window* window = SDL_CreateWindow("Tokyo Xtreme Racer: Drift 2 (txrd2r)", opt.width, opt.height,
                                          SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | (kPhone ? SDL_WINDOW_FULLSCREEN | SDL_WINDOW_BORDERLESS : 0));
    if (!window) {
        TXRD2R_LOG_ERROR("SDL_CreateWindow: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    SDL_AddEventWatch(watch_app, nullptr);
#if defined(SDL_PLATFORM_IOS)
    player_disc = phone_disc_of_player(window, &opt.iso);
    opt.cards = (phone_folder() / "memcards").string();
    opt.keys = (phone_folder() / "keyboard.txt").string();
    opt.extras_file = (phone_folder() / "extras.txt").string();
#endif
    const IsoImage* const iso = player_disc->iso.get();
    const auto& disc = player_disc->id;
    Vfs vfs(*player_disc->archive);
    for (const auto& m : opt.mods) vfs.add_override_dir(m);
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
        const std::filesystem::path cards = opt.cards.empty() ? memcard::default_cards_dir(opt.iso, as_app ? folder : std::filesystem::current_path())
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
        if (!opt.extras) extras.graphics.shadow = 0;
        if (std::error_code ec; kPhone && !std::filesystem::exists(opt.extras_file, ec)) { // the first start
            extras.graphics.wide = true;
            extras.graphics.resolution = 75; // of a phone's many pixels
        }
        if (kPhone) extras.graphics.full_screen = true;
        for (const auto& [name, setting] : opt.graphics)
            if (!extras.graphics.read(name, setting)) TXRD2R_LOG_ERROR("no such graphics setting: %s", name.c_str());
        Graphics shown = extras.graphics; // what the window and the renderer were told last
        renderer.set_graphics(shown);
        if (!kPhone && !opt.sized && shown.wide) shape_window(window, true);
        if (!kPhone && shown.full_screen) SDL_SetWindowFullscreen(window, true);
        if (opt.controllers) input.force_controllers(opt.controllers);
        ModeManager manager(opt.start);
        set_mode_manager(&manager);
        MusicPlayer music(vfs, sound ? &audio : nullptr);
        MusicPlayer place_sounds(vfs, sound ? &audio : nullptr, AudioOutput::Stream::Place);
        if (sound_library) music.set_room(Echo::Room::load(*sound_library, CarEcho::kRoom, &error));
        const bool streams = sound && music.ok() && place_sounds.ok();
        GameContext ctx{vfs, renderer, {}, 0, 0, 1, sound ? &audio : nullptr, streams ? &music : nullptr, streams ? &place_sounds : nullptr, &config,
                        &system_data};
        if (opt.extras) {
            ctx.keys = &keys;
            ctx.keys_file = opt.keys;
            ctx.extras = &extras;
            ctx.extras_file = opt.extras_file;
            ctx.photos_folder = opt.photos.empty() ? photos_folder() : std::filesystem::absolute(opt.photos);
            ctx.photo_size = opt.photo_size;
        }
        // --mode homemenu goes straight to the main menu: it counts as a later visit, so the save is read here.
        ctx.exe = exe ? &*exe : nullptr;
        ctx.sound_library = sound_library ? &*sound_library : nullptr;
        // A run by a script leaves the card alone unless it is told to.
        const bool scripted = opt.headless || opt.frames >= 0 || !opt.presses.empty() || !opt.taps.empty() || opt.race_rank >= 0;
        std::optional<Autosave> autosave;
        if (opt.autosave.value_or(!scripted)) ctx.autosave = &autosave.emplace(system_data);
        AutosaveNotice notice;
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

        // The touch controls. They go when a pad or a keyboard is used without a touch for a while, and come back with the next touch,
        // which does nothing else but in a movie, where nobody could tell.
        TouchControls touch;
        TapTargets taps;
        PhoneTilt tilt;
        TouchPresence presence(opt.touch);
        bool layout_changed = false;
        if (opt.touch) set_tap_targets(&taps);
        const auto window_width = [&] { // in heights
            int w = 0, h = 0;
            SDL_GetWindowSize(window, &w, &h);
            return static_cast<float>(w) / static_cast<float>(std::max(h, 1));
        };
        const auto finger = [&](Uint32 type, u64 id, float x, float y) {
            const TouchPoint p{x * window_width(), y};
            if (type == SDL_EVENT_FINGER_DOWN && !presence.touched() && touch.use() != TouchUse::Skip) return;
            if (type == SDL_EVENT_FINGER_DOWN) touch.finger_down(id, p);
            else if (type == SDL_EVENT_FINGER_MOTION) touch.finger_moved(id, p);
            else touch.finger_up(id);
        };
        bool was_away = false;
        FpsCounter fps;
        PictureTiming timing;

        // Fixed 60 Hz game ticks, whatever is drawn (CLAUDE.md, physics at 60 Hz). With FRAME RATE at 60 there is a picture after each
        // of them, else one whenever the display takes it, between the last two ticks (docs/dev/APP.md "More pictures than ticks").
        const Uint64 tick_ns = 1000000000ull / 60;
        Uint64 refresh_ns = screen_refresh(window);
        PictureClock clock;
        Uint64 last = SDL_GetTicksNS();
        Uint64 accumulator = tick_ns; // run the first tick immediately
        while (running && !manager.quitting()) {
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_EVENT_QUIT) running = false;
                if (e.type == SDL_EVENT_WINDOW_DISPLAY_CHANGED || e.type == SDL_EVENT_DISPLAY_CURRENT_MODE_CHANGED) refresh_ns = screen_refresh(window);
                // The system has its own ways in and out of the full screen: the setting follows.
                if (!kPhone && (e.type == SDL_EVENT_WINDOW_ENTER_FULLSCREEN || e.type == SDL_EVENT_WINDOW_LEAVE_FULLSCREEN))
                    shown.full_screen = extras.graphics.full_screen = e.type == SDL_EVENT_WINDOW_ENTER_FULLSCREEN;
                if (opt.touch) {
                    if (e.type == SDL_EVENT_FINGER_CANCELED) touch.lift_all();
                    if (e.type == SDL_EVENT_FINGER_DOWN || e.type == SDL_EVENT_FINGER_MOTION || e.type == SDL_EVENT_FINGER_UP)
                        finger(e.type, e.tfinger.fingerID, e.tfinger.x, e.tfinger.y);
                    const bool far = e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && std::abs(static_cast<int>(e.gaxis.value)) > 16384;
                    if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || e.type == SDL_EVENT_KEY_DOWN || far) {
                        if (touch.touched()) presence.touched(); // a thumb that rests on a pedal
                        if (presence.others_used(SDL_GetTicksNS())) touch.lift_all();
                    }
                }
                input.handle_event(e);
            }
            if (g_away) { // nothing moves and nothing is drawn until the player is back, and then a race is paused
                if (!std::exchange(was_away, true)) {
                    audio.hold(true);
                    touch.lift_all();
                    if (autosave) autosave->flush(config, manager.settled()); // the system may end the app there
                }
                SDL_Delay(20);
                continue;
            }
            if (std::exchange(was_away, false)) {
                audio.hold(false);
                touch.pause();
                last = SDL_GetTicksNS();
            }
            const Uint64 now = SDL_GetTicksNS();
            accumulator += opt.headless && !versus ? tick_ns : now - last; // headless runs as fast as it can
            last = now;
            int ticks = 0;
            while (accumulator >= tick_ns && ticks < 4) { // never spiral after a stall
                for (auto [it, end] = opt.presses.equal_range(static_cast<long>(ctx.frame)); it != end; ++it)
                    input.inject(it->second);
                input.set_bindings(keys);
                if (opt.touch) {
                    for (std::size_t i = 0; i < opt.taps.size(); ++i) {
                        const ScriptedFinger& t = opt.taps[i];
                        const long f = static_cast<long>(ctx.frame);
                        if (f < t.from || f > t.to + 1) continue;
                        const float way = t.to > t.from ? static_cast<float>(std::min(f, t.to) - t.from) / static_cast<float>(t.to - t.from) : 1.0f;
                        finger(f == t.from ? SDL_EVENT_FINGER_DOWN : f > t.to ? SDL_EVENT_FINGER_UP : SDL_EVENT_FINGER_MOTION, 1000 + i,
                               t.x + (t.x2 - t.x) * way, t.y + (t.y2 - t.y) * way);
                    }
                    touch.set_window(window_width());
                    // The editor's changes, written once the fingers are off.
                    if (touch.use() == TouchUse::Edit && !(touch.layout() == extras.touch.layout)) {
                        extras.touch.layout = touch.layout();
                        layout_changed = true;
                    }
                    touch.set_layout(extras.touch.layout);
                    touch.show_fps(extras.fps);
                    if (layout_changed && !touch.touched()) {
                        layout_changed = false;
                        if (opt.extras && !extras.save(opt.extras_file)) TXRD2R_LOG_ERROR("can't write %s", opt.extras_file.c_str());
                    }
                    touch.set_use(manager.touch_use());
                    const auto steering = static_cast<TouchSettings::Steering>(extras.touch.steering);
                    const bool turning = steering == TouchSettings::kGyro && presence.shown() && (touch.use() == TouchUse::Drive || touch.use() == TouchUse::DriveManual);
                    const auto turned = opt.tilt && turning ? std::clamp(*opt.tilt / extras.touch.gyro_degrees(), -1.0f, 1.0f)
                                                             : tilt.tick(turning, window, extras.touch.gyro_degrees());
                    touch.set_steering(steering, touch.use() == TouchUse::Edit ? std::optional(0.0f) : turned); // GYRO has no buttons to move
                    TouchFrame frame = touch.next_frame();
                    if (frame.buttons != 0 || !touch.in_menu()) taps.forget();
                    if (frame.tap) {
                        const auto at = renderer.to_screen(frame.tap->x, frame.tap->y);
                        taps.tap(at[0], at[1]);
                    }
                    frame.buttons |= taps.next_buttons();
                    taps.begin_frame();
                    input.set_touch(frame);
                }
                ctx.pad = input.next_frame();
                if (ctx.versus) ctx.versus->tick(SDL_GetTicks());
                const ModeId mode = manager.current();
                ctx.shake = 0;
                manager.tick(ctx);
                input.shake(ctx.shake);
                if (autosave) {
                    if (manager.current() != mode) autosave->flush(config, manager.settled());
                    else autosave->tick(config, manager.settled());
                    if (const auto news = autosave->take_notice()) notice.show(*news);
                    if (manager.current() == ModeId::HomeMenu) notice.tick();
                }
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
            const bool faster = extras.graphics.frame_rate > 60 && (refresh_ns == 0 || refresh_ns < tick_ns * 9 / 10); // a 60 Hz screen gains nothing
            if (ticks == 0 && !faster) { // nothing new to show
                SDL_DelayNS(tick_ns - accumulator);
                continue;
            }
            ctx.between = opt.between ? *opt.between : faster ? clock.share(now, accumulator, tick_ns, refresh_ns) : 1.0f;

            renderer.show_keys(opt.extras && ctx.pad.keyboard && !presence.shown() ? &keys : nullptr);
            renderer.show_metric(ctx.metric());
            if (const Graphics& wanted = extras.graphics; !(wanted == shown)) {
                if (kPhone) {} // the window is the screen
                else if (wanted.full_screen != shown.full_screen) SDL_SetWindowFullscreen(window, wanted.full_screen);
                else if (wanted.wide != shown.wide && !wanted.full_screen) shape_window(window, wanted.wide);
                shown = wanted;
                renderer.set_graphics(shown);
            }
            renderer.keep_sides_free(presence.shown());
            renderer.set_moves(presence.shown() ? std::optional(hud_moves(extras.touch.layout, window_width())) : std::nullopt);
            renderer.begin_frame({0, 0, 0, 255});
            const u64 began = SDL_GetTicksNS();
            manager.draw(ctx);
            if (opt.timing && gpu) timing.frame(began, gpu);
            if (presence.shown()) draw_touch_controls(renderer, touch, 40 + 20 * extras.touch.opacity);
            fps.frame(SDL_GetTicksNS());
            const TouchControl counter = hud_control(HudPiece::Fps, opt.touch ? extras.touch.layout : TouchLayout{}, window_width());
            if (extras.fps && fps.shown() >= 0 && !counter.hidden) { // over everything
                const std::string name = "fps/" + std::to_string(fps.shown());
                const Texture* t = renderer.find_texture(name);
                if (!t) t = renderer.texture_from_rgba(name, kFpsPictureWidth, kFpsPictureHeight, draw_fps_picture(fps.shown()));
                if (t) renderer.draw_over(*t, counter.at.x - counter.across, counter.at.y - counter.down, 2 * counter.across, 2 * counter.down);
            }
            if (manager.current() == ModeId::HomeMenu) notice.draw(renderer);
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
        if (autosave) autosave->flush(config, manager.settled());
        set_tap_targets(nullptr);
        set_mode_manager(nullptr);
    }
    SDL_DestroyRenderer(sdl_renderer);
    if (gpu) SDL_DestroyGPUDevice(gpu);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return rc;
}
