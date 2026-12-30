// Keyboard layout of PadInput (README "Controls"). No disc needed.

#include "test.hpp"

#include "input/menu_code.hpp"
#include "input/pad.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

using namespace txrd2r;

namespace {

void key(PadInput& in, SDL_Keycode k, bool down)
{
    SDL_Event e{};
    e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    e.key.key = k;
    in.handle_event(e);
}

} // namespace

TXRD2R_TEST(keyboard_menu_keys)
{
    PadInput in;
    MenuCodeReader r;
    key(in, SDLK_RETURN, true);
    PadState s = in.next_frame();
    CHECK(s.down(kPadCross) && s.down(kPadStart));
    CHECK(r.next(s) == MenuCode::Confirm); // confirm beats Start
    key(in, SDLK_RETURN, false);
    in.next_frame();
    key(in, SDLK_ESCAPE, true);
    CHECK(r.next(in.next_frame()) == MenuCode::Back);
    key(in, SDLK_ESCAPE, false);
    key(in, SDLK_D, true);
    CHECK(r.next(in.next_frame()) == MenuCode::Right);
    key(in, SDLK_D, false);
    in.next_frame();
    key(in, SDLK_A, true);
    CHECK(r.next(in.next_frame()) == MenuCode::Left);
}

TXRD2R_TEST(keyboard_two_keys_one_button)
{
    PadInput in;
    key(in, SDLK_LEFT, true);
    key(in, SDLK_A, true);
    key(in, SDLK_LEFT, false);
    CHECK(in.next_frame().down(kPadLeft)); // A still holds it
    key(in, SDLK_A, false);
    CHECK(!in.next_frame().down(kPadLeft));
}

TXRD2R_TEST(keyboard_bindings)
{
    // key_bindings.cpp spells SDL's codes out; the names are ours.
    const std::pair<SDL_Keycode, const char*> named[] = {
        {SDLK_RETURN, "ENTER"}, {SDLK_ESCAPE, "ESC"}, {SDLK_BACKSPACE, "BACKSPACE"}, {SDLK_TAB, "TAB"},
        {SDLK_SPACE, "SPACE"}, {SDLK_DELETE, "DELETE"}, {SDLK_RIGHT, "RIGHT ARROW"}, {SDLK_LEFT, "LEFT ARROW"},
        {SDLK_DOWN, "DOWN ARROW"}, {SDLK_UP, "UP ARROW"}, {SDLK_CAPSLOCK, "CAPS LOCK"}, {SDLK_INSERT, "INSERT"},
        {SDLK_HOME, "HOME"}, {SDLK_PAGEUP, "PAGE UP"}, {SDLK_END, "END"}, {SDLK_PAGEDOWN, "PAGE DOWN"},
        {SDLK_KP_DIVIDE, "KEYPAD /"}, {SDLK_KP_MULTIPLY, "KEYPAD *"}, {SDLK_KP_MINUS, "KEYPAD -"},
        {SDLK_KP_PLUS, "KEYPAD +"}, {SDLK_KP_ENTER, "KEYPAD ENTER"}, {SDLK_KP_1, "KEYPAD 1"}, {SDLK_KP_9, "KEYPAD 9"},
        {SDLK_KP_0, "KEYPAD 0"}, {SDLK_KP_PERIOD, "KEYPAD ."}, {SDLK_LCTRL, "LEFT CTRL"}, {SDLK_LSHIFT, "LEFT SHIFT"},
        {SDLK_LALT, "LEFT ALT"}, {SDLK_LGUI, "LEFT CMD"}, {SDLK_RCTRL, "RIGHT CTRL"}, {SDLK_RSHIFT, "RIGHT SHIFT"},
        {SDLK_RALT, "RIGHT ALT"}, {SDLK_RGUI, "RIGHT CMD"}, {SDLK_F1, "F1"}, {SDLK_F12, "F12"}, {SDLK_G, "G"}};
    for (const auto& [code, name] : named) CHECK(key_name(code) == name && key_from_name(name) == code);

    PadInput in;
    KeyBindings b = KeyBindings::defaults();
    b.keys[static_cast<std::size_t>(KeyFunction::Accel)] = {SDLK_G, 0};
    in.set_bindings(b);
    key(in, SDLK_G, true);
    PadState s = in.next_frame();
    CHECK(s.key_functions == key_function_bit(KeyFunction::Accel) && s.key_pressed == SDLK_G && s.held == 0);
    key(in, SDLK_G, true); // the system's key repeat
    s = in.next_frame();
    CHECK(s.key_functions == key_function_bit(KeyFunction::Accel) && s.key_pressed == 0);
    key(in, SDLK_G, false);
    CHECK(in.next_frame().key_functions == 0);
}

// The mixer (src/audio/audio_out.cpp): a voice plays once at the right speed and is dropped at its end.
#include "audio/audio_out.hpp"

TXRD2R_TEST(audio_mixer_one_shot)
{
    AudioOutput out; // not opened: mix() still works
    auto pcm = std::make_shared<std::vector<i16>>(480, static_cast<i16>(16384));
    out.play(pcm, AudioOutput::kRate, 2.0, 1.0f, 0.5f); // twice as fast: 240 output frames
    std::vector<float> buf(2 * 300);
    out.mix(buf.data(), 300);
    CHECK(buf[0] == 0.5f && buf[1] == 0.25f);
    CHECK(buf[2 * 238] == 0.5f);
    CHECK(buf[2 * 250] == 0.0f);
    out.mix(buf.data(), 10);
    CHECK(buf[0] == 0.0f);
}

TXRD2R_TEST(live_voice_loops_changes_and_fades)
{
    AudioOutput out; // not opened: mix() still works
    auto s = std::make_shared<LoopedSound>();
    s->pcm.assign(100, 0);
    std::fill(s->pcm.begin() + 50, s->pcm.end(), static_cast<i16>(16384));
    s->loop = 50;
    const int id = out.play_live(s, AudioOutput::kRate, 1, 0.5f);
    std::vector<float> buf(2 * 1000);
    out.mix(buf.data(), 1000);
    CHECK(buf[2 * 10] == 0 && buf[2 * 60] == 0.5f && buf[2 * 999] == 0.5f && buf[2 * 999 + 1] == 0.25f);
    out.change(id, 2 * AudioOutput::kRate, 0.5f, 0.5f);
    out.mix(buf.data(), 1000);
    CHECK(buf[0] > 0.45f && buf[2 * 999] < 0.26f); // no jump
    out.mix(buf.data(), 1000);
    CHECK(buf[0] == 0.25f && buf[2 * 999] == 0.25f);
    out.release(id, 0.01f); // 480 frames
    out.mix(buf.data(), 1000);
    CHECK(buf[0] == 0.25f && std::fabs(buf[2 * 240] - 0.125f) < 0.002f && buf[2 * 500] == 0);
    out.mix(buf.data(), 10);
    CHECK(buf[0] == 0);
}

// The music player (src/audio/music_player.cpp) fills the mixer's queue from the disc and the mixer plays it.
#include "audio/music_player.hpp"
#include "disc/build_archive.hpp"
#include "disc/iso9660.hpp"
#include "vfs/vfs.hpp"

TXRD2R_DISC_TEST(music_player_streams_home_day)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    Vfs vfs(*archive);
    AudioOutput out; // not opened: the queue and mix() still work
    MusicPlayer music(vfs, &out);
    REQUIRE(music.ok());
    music.play(1);
    music.tick();
    using Stream = AudioOutput::Stream;
    CHECK(out.music_buffered_seconds(Stream::Music) >= 0.5);
    CHECK(out.music_buffered_seconds(Stream::Place) == 0);
    std::vector<float> buf(2 * 4800);
    out.mix(buf.data(), 4800); // 0.1 s
    float peak = 0;
    for (const float x : buf) peak = std::max(peak, std::abs(x));
    std::fprintf(stderr, "    buffered %.2f s, peak %.3f in the first 0.1 s\n", out.music_buffered_seconds(Stream::Music), peak);
    CHECK(out.music_buffered_seconds(Stream::Music) < 0.95);
    // While it waits, nothing is played of it.
    const double left = out.music_buffered_seconds(Stream::Music);
    music.pause(true);
    std::fill(buf.begin(), buf.end(), 0.0f);
    out.mix(buf.data(), 4800);
    CHECK(out.music_buffered_seconds(Stream::Music) == left);
    CHECK(std::all_of(buf.begin(), buf.end(), [](float x) { return x == 0; }));
    music.pause(false);
    out.mix(buf.data(), 4800);
    CHECK(out.music_buffered_seconds(Stream::Music) < left);
}

TXRD2R_TEST(gamepad_triggers_and_driving_side)
{
    PadInput in;
    const auto axis = [&in](Uint8 which, Sint16 value) {
        SDL_Event e{};
        e.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
        e.gaxis.axis = which;
        e.gaxis.value = value;
        in.handle_event(e);
    };
    axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 16384);
    axis(SDL_GAMEPAD_AXIS_RIGHTX, -32768);
    PadState s = in.next_frame();
    CHECK(s.just_pressed(kPadR2) && (s.gamepad_pressed & kPadR2) && s.r2 == 128 && s.rx == 0 && s.lx == 128);
    axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 0);
    CHECK(!in.next_frame().down(kPadR2));
    // Keys press pad buttons in menus only.
    key(in, SDLK_SPACE, true);
    s = in.next_frame();
    CHECK(s.down(kPadCross) && s.gamepad == 0 && (s.key_functions & key_function_bit(KeyFunction::SideBrake)));
}

TXRD2R_TEST(keyboard_or_gamepad_in_use)
{
    PadInput in;
    CHECK(in.next_frame().keyboard); // no gamepad yet
    SDL_Event e{};
    e.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
    e.gaxis.axis = SDL_GAMEPAD_AXIS_LEFTX;
    e.gaxis.value = 3000; // a stick that rests off centre
    in.handle_event(e);
    CHECK(in.next_frame().keyboard);
    e.gaxis.value = 30000;
    in.handle_event(e);
    CHECK(!in.next_frame().keyboard);
    key(in, SDLK_UP, true);
    CHECK(in.next_frame().keyboard);
    e = {};
    e.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    e.gbutton.button = SDL_GAMEPAD_BUTTON_SOUTH;
    in.handle_event(e);
    CHECK(!in.next_frame().keyboard);
}

// The engine's player (src/audio/engine_player.cpp) makes a sound of the notes.
#include "audio/engine_player.hpp"
#include "disc/disc_id.hpp"
#include "disc/exe_image.hpp"

TXRD2R_DISC_TEST(engine_plays)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto disc = identify_disc(*iso, &error);
    REQUIRE(disc);
    const auto exe = ExeImage::load(*iso, *disc, &error);
    REQUIRE(exe);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    Vfs vfs(*archive);
    // From the slowest to the fastest it turns, an engine is never silent, whatever the view; once stopped it is.
    auto sound = EngineSound::load(*exe, 3, 0, &error);
    REQUIRE(sound);
    AudioOutput out;
    const auto engine = EnginePlayer::load(vfs, *sound, out, &error);
    REQUIRE(engine);
    std::vector<float> buf(2 * 800);
    for (int f = 0; f < 240; ++f) {
        engine->frame(1000 + 25.0f * static_cast<float>(f), 7000, 1, f >= 120, kSoundPort);
        out.mix(buf.data(), 800);
        float peak = 0;
        for (const float x : buf) peak = std::max(peak, std::fabs(x));
        CHECK(peak > 0.005f);
    }
    engine->stop();
    for (int f = 0; f < 10; ++f) out.mix(buf.data(), 800);
    CHECK(*std::max_element(buf.begin(), buf.end()) == 0);
}

TXRD2R_TEST(keyboard_letters_for_the_photo_camera)
{
    PadInput in;
    key(in, SDLK_W, true);
    key(in, SDLK_J, true);
    PadState s = in.next_frame();
    CHECK(s.held == kPadUp && s.letter_dpad == kPadUp && s.letter_move == kPadLeft);
    key(in, SDLK_UP, true); // the arrow gives the button too: it is the menu's
    s = in.next_frame();
    CHECK(s.held == kPadUp && s.letter_dpad == 0);
    key(in, SDLK_UP, false);
    in.inject(kPadUp);
    CHECK(in.next_frame().letter_dpad == 0);
    // The wheel and a finger's drag go to the view, once
    SDL_Event wheel{};
    wheel.type = SDL_EVENT_MOUSE_WHEEL;
    wheel.wheel.y = 1;
    in.handle_event(wheel);
    TouchFrame touch;
    touch.view.turn_x = 0.2f;
    in.set_touch(touch);
    s = in.next_frame();
    CHECK(s.view.closer > 0 && s.view.turn_x == 0.2f);
    CHECK(in.next_frame().view == ViewDrag{});
}
