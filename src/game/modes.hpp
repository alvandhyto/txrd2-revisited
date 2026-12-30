// Top-level game modes, mirroring the original's mode loop (docs/specs/boot.md §1).
//
// The original runs one mode at a time from a table of five (CAR_RUN, HOMEMENU, INITIALIZE, TITLE, MOVIE), starts
// in INITIALIZE, and switches when a task requests a next mode. Mode 6 ends the loop. We keep the same ids and the
// same "request, then switch at the end of the frame" rule so later code can follow the original's transitions.
#pragma once

#include "base/bytes.hpp"
#include "game/extras.hpp"
#include "input/pad.hpp"
#include "input/touch.hpp"

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class AudioOutput;
class MusicPlayer;

class Renderer2D;
class ExeImage;
class Vfs;
struct SystemConfig;
class SystemDataStore;
class Autosave;
struct RaceSession;
struct KeyBindings;
class VersusLobby;

enum class ModeId : u8 {
    CarRun = 0,
    HomeMenu = 1,
    Initialize = 2,
    Title = 3,
    Movie = 4,
    Quit = 6,
};

const char* mode_name(ModeId id);

// What TEST RUN (frontend.md §21) hands to CAR_RUN: the course by the game's number (0-18 the course selection's, 19 the test
// course, 20 gymkhana), the way round (0 clockwise or downhill), the weather (0 fine, 1 rain, 2 snow, 3 cloudy, 4 storm,
// 5 snowstorm), night, and AT for the shift assist.
// A car on the bench of CUSTOM FACTORY (docs/specs/record_challenge.md §8): its record, and its slot in the registry, -1 before it has one.
struct CustomCar {
    std::vector<u8> record;
    int slot = -1;
};

struct TestRun {
    int course = 0, direction = 0, weather = 0;
    bool night = false, shift_assist = true;
    std::optional<CustomCar> custom{}; // the car of CUSTOM FACTORY that is tried instead of the garage's
};

struct GameContext {
    const Vfs& vfs;
    Renderer2D& renderer;
    PadState pad;
    u8 shake = 0; // of the pad's large motor in this frame; whoever wants it sets it anew each time
    u64 frame = 0; // frames since boot, one per 60 Hz tick
    float between = 1; // for draw(): how far the picture is from the last tick but one to the last (dev/APP.md "More pictures than ticks")
    AudioOutput* audio = nullptr; // null when there's no sound (no device, --mute, headless)
    MusicPlayer* music = nullptr; // likewise
    MusicPlayer* place_sounds = nullptr; // likewise: a race's sounds of the place, under its music (race_sound.md §7)
    SystemConfig* config = nullptr; // the option settings of the system data (frontend.md §6.2); may be null
    SystemDataStore* system_data = nullptr; // LOAD / SAVE SYSTEM DATA on the emulated card (memcard.md); may be null
    const Autosave* autosave = nullptr; // null when the game is only saved by hand
    // The keyboard's keys and the file they are kept in; null leaves KEYBOARD out of BUTTON CONFIG, as in the original.
    KeyBindings* keys = nullptr;
    std::string keys_file{};
    // What the port adds and the player can switch (extras.hpp), likewise; null leaves its rows out of the menus.
    Extras* extras = nullptr;
    std::string extras_file{};
    bool metric() const { return extras && extras->metric; }
    std::filesystem::path photos_folder{}; // where the photo mode puts its pictures
    int photo_size = 0; // their longer side in pixels; 0: as large as they can be
    // The front end's state that outlives one HOMEMENU (the original keeps it in globals, frontend.md §3, §8.5).
    bool home_menu_visited = false; // 0x5014B0: set on the first visit, which opens page 1 (the autoload)
    int home_menu_return_page = -1; // front end +0x6C: the page to open when HOMEMENU comes back (-1: the main menu)
    std::vector<u8> movie_request{}; // the movies a page queued for MOVIE (boot.md §4); none: the boot queue
    ModeId movie_next = ModeId::HomeMenu; // what comes after those
    int go_pass_course = 0;         // the course selection's course and kind of race (0x31DF30, frontend.md §23.2)
    int go_pass_race = 0;
    int go_pass_practice = 0; // 0 TA ATTACK, 1 CA ATTACK
    int parking_lot = 0, parking_place = 0; // where the rival stood (0x31DFA0)
    TestRun test_run{};             // for CAR_RUN
    std::shared_ptr<RaceSession> race{}; // the Conquest's race, until its entry sheet has told of it; null for a test run
    std::shared_ptr<VersusLobby> versus{}; // the room of a race against another player, from its opening to its end
    const ExeImage* exe = nullptr;  // the disc's program, for the tables the port reads from it; may be null
    const ExeImage* sound_library = nullptr; // its LIBSD.IRX, likewise for the echo; may be null
};

class Mode {
public:
    virtual ~Mode() = default;
    virtual void enter(GameContext&) {}
    // One 60 Hz tick of logic. Request a switch with ModeManager::request().
    virtual void tick(GameContext& ctx) = 0;
    virtual void draw(GameContext& ctx) = 0;
    // What a touch screen should offer now (docs/dev/TOUCH.md).
    virtual TouchUse touch_use() const { return TouchUse::Menu; }
    // Whether the save state can be saved as it is now (FrontEndPage::settled).
    virtual bool settled() const { return true; }
};

class ModeManager {
public:
    explicit ModeManager(ModeId first) : current_(first), next_(first) {}

    // Same as the original's "set next mode": takes effect after the current frame.
    void request(ModeId next) { next_ = next; }
    ModeId current() const { return current_; }
    bool quitting() const { return current_ == ModeId::Quit; }

    // Runs one frame: switch if requested, then tick the current mode.
    void tick(GameContext& ctx);
    void draw(GameContext& ctx);
    TouchUse touch_use() const { return mode_ ? mode_->touch_use() : TouchUse::Skip; }
    bool settled() const { return !mode_ || mode_->settled(); }

private:
    std::unique_ptr<Mode> create(ModeId id);

    ModeId current_;
    ModeId next_;
    std::unique_ptr<Mode> mode_;
};

// The single instance, so modes can request transitions (the original keeps this in a global too).
ModeManager& modes();
void set_mode_manager(ModeManager* manager);

} // namespace txrd2r
