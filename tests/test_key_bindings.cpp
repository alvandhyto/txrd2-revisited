// The keyboard's keys (docs/dev/APP.md "Keyboard"). Unit tests only.
#include "test.hpp"

#include "input/key_bindings.hpp"
#include "input/pad.hpp"
#include "menu/key_pictures.hpp"
#include "menu/keyboard_picture.hpp"

#include <vector>

using namespace txrd2r;

namespace {
u32& key_of(KeyBindings& b, KeyFunction f) { return b.keys[static_cast<std::size_t>(f)][0]; }
} // namespace

TXRD2R_TEST(key_bindings_defaults)
{
    const KeyBindings b = KeyBindings::defaults();
    CHECK(!b.any_shared());
    for (const auto& two : b.keys) {
        CHECK(two[0] != 0);
        for (const u32 k : two) CHECK(k == 0 || key_from_name(key_name(k)) == k);
    }
    CHECK(b.menu_buttons('\r') == (kPadCross | kPadStart));
    CHECK(b.menu_buttons(0x1B) == kPadTriangle && b.menu_buttons('a') == kPadLeft && b.menu_buttons('e') == kPadR1);
    CHECK(b.functions(' ') == key_function_bit(KeyFunction::SideBrake) && (b.functions('w') & key_function_bit(KeyFunction::Accel)) && b.functions('y') == 0 && b.menu_buttons(0) == 0);
}

TXRD2R_TEST(key_bindings_sets)
{
    // A driving function and a menu function may share a key, as the arrows do; left and right are read in both.
    KeyBindings b = KeyBindings::defaults();
    CHECK(key_of(b, KeyFunction::Accel) == key_of(b, KeyFunction::Up) && !b.any_shared());
    key_of(b, KeyFunction::Brake) = key_of(b, KeyFunction::Left);
    CHECK(b.shared(static_cast<int>(KeyFunction::Brake)) && b.shared(static_cast<int>(KeyFunction::Left)));
    // A key given to a menu function loses its fixed meaning in menus; the function's old key keeps its own.
    b = KeyBindings::defaults();
    key_of(b, KeyFunction::Up) = 'c';
    CHECK(b.menu_buttons('c') == kPadUp && b.menu_buttons('w') == kPadUp);
    CHECK(b.functions('c') == (key_function_bit(KeyFunction::Up) | key_function_bit(KeyFunction::BackView)));
    key_of(b, KeyFunction::Up) = 'e'; // L1 to START are menu functions too
    CHECK(b.shared(static_cast<int>(KeyFunction::MenuR1)) && !b.shared(static_cast<int>(KeyFunction::ShiftUp)));
}

TXRD2R_TEST(key_bindings_bind)
{
    const auto at = [](KeyFunction f) { return static_cast<int>(f); };
    KeyBindings b = KeyBindings::defaults();
    b.bind(at(KeyFunction::Accel), 1, 'i');
    CHECK(b.functions('i') == key_function_bit(KeyFunction::Accel) && !(b.functions('w') & key_function_bit(KeyFunction::Accel)));
    // A key another driving function has changes places with the old one.
    b.bind(at(KeyFunction::SideBrake), 0, 'v');
    CHECK(b.functions('v') == key_function_bit(KeyFunction::SideBrake) && b.functions(' ') == key_function_bit(KeyFunction::ViewChange));
    // In an empty place there is nothing to give back.
    b.bind(at(KeyFunction::Light), 1, 'c');
    CHECK(b.keys[static_cast<std::size_t>(KeyFunction::BackView)] == KeyBindings::Keys{});
    // The other place of the same function, then the same key again: it goes.
    b.bind(at(KeyFunction::Light), 0, 'c');
    CHECK((b.keys[static_cast<std::size_t>(KeyFunction::Light)] == KeyBindings::Keys{'c', 0}));
    b.bind(at(KeyFunction::Light), 0, 'c');
    CHECK(b.functions('c') == 0);
    // Whatever is chosen, no key ever has two functions of one set.
    b = KeyBindings::defaults();
    const char some[] = "wasdeqrvcz1p";
    for (unsigned n = 0; n < 2000; ++n) {
        b.bind(static_cast<int>(n * 7 % kKeyFunctions), static_cast<int>(n / 3 % 2), static_cast<u32>(some[n * 5 % 12]));
        CHECK(!b.any_shared());
    }
    CHECK(KeyBindings::from_text(b.to_text()) == b);
}

TXRD2R_TEST(key_bindings_old_file)
{
    // One key each and no version: what was changed stays, the rest is today's defaults, less the keys that are taken.
    const KeyBindings b = KeyBindings::from_text("accel = SPACE\nbrake = A\nright = RIGHT ARROW\nmenu_l1 = K\n");
    const KeyBindings d = KeyBindings::defaults();
    CHECK(b.keys[0] == d.keys[0] && (b.keys[1] == KeyBindings::Keys{'a', 0}));
    CHECK(b.functions('a') == key_function_bit(KeyFunction::Brake) && b.menu_buttons('k') == kPadL1 && !b.any_shared());
    // The comma is a key too.
    KeyBindings c = d;
    c.bind(0, 0, ',');
    CHECK(KeyBindings::from_text(c.to_text()) == c);
    c.bind(0, 1, ',');
    CHECK(KeyBindings::from_text(c.to_text()) == c);
}

TXRD2R_TEST(key_bindings_text)
{
    KeyBindings b = KeyBindings::defaults();
    key_of(b, KeyFunction::Accel) = key_from_name("RIGHT CTRL");
    key_of(b, KeyFunction::Brake) = '=';
    key_of(b, KeyFunction::Light) = '#';
    key_of(b, KeyFunction::Pause) = key_from_name("F12");
    key_of(b, KeyFunction::Back) = key_from_name("KEYPAD 7");
    key_of(b, KeyFunction::Passing) = 0xE4; // a letter without a name here
    CHECK(key_name(0xE4) == "KEY 228" && key_from_name("F12") != 0 && key_from_name("F13") == 0);
    CHECK(KeyBindings::from_text(b.to_text()) == b);
    // Lines that aren't understood keep the defaults.
    CHECK(KeyBindings::from_text("accel = NO SUCH KEY\njump = A\n\naccel\n= \n") == KeyBindings::defaults());
    CHECK(KeyBindings::load("/no/such/file") == KeyBindings::defaults());
}

TXRD2R_TEST(key_bindings_shown_in_menus)
{
    KeyBindings b = KeyBindings::defaults();
    CHECK(b.menu_key(kPadCross) == '\r' && b.menu_key(kPadTriangle) == 0x1B && b.menu_key(kPadR1) == 'e');
    CHECK(b.menu_key(kPadStart) == 'p');  // not Enter, which presses START as well
    CHECK(b.menu_key(kPadCircle) == 'r'); // the fixed layout's
    // The key shown for a button always presses it.
    for (const u16 button : {kPadCross, kPadCircle, kPadTriangle, kPadL1, kPadR1, kPadL2, kPadR2, kPadSelect, kPadStart})
        CHECK(b.menu_buttons(b.menu_key(button)) & button);
    // Another key for R1 shows at once and presses it.
    key_of(b, KeyFunction::MenuR1) = 'k';
    CHECK(b.menu_key(kPadR1) == 'k' && b.menu_buttons('k') == kPadR1);
    // A file from before these functions existed gives them their defaults.
    CHECK(KeyBindings::from_text("accel = SPACE\nright = RIGHT ARROW\n") == KeyBindings::defaults());
}

TXRD2R_TEST(key_pictures_drawn)
{
    // Every key that can be bound has a picture of the size asked for, with something written on it.
    std::vector<u32> keys;
    for (u32 k = 0x20; k < 0x7F; ++k)
        if (k < 'A' || k > 'Z') keys.push_back(k);
    for (const char* name : {"ENTER", "ESC", "BACKSPACE", "TAB", "UP ARROW", "DOWN ARROW", "LEFT ARROW", "RIGHT ARROW", "F1", "F12",
                             "KEYPAD 7", "RIGHT CTRL", "KEY 228"})
        keys.push_back(key_from_name(name));
    for (const u32 k : keys) {
        CHECK(k != 0 && !key_short_name(k).empty());
        const int width = key_width(k, 16);
        CHECK(width >= 16);
        const std::vector<u8> drawn = draw_key(k, width, 16), blank = draw_key(0, width, 16);
        CHECK(drawn.size() == static_cast<std::size_t>(width * 16 * 4));
        CHECK(drawn != blank);
    }
    CHECK(key_width('e', 16) < key_width('\r', 16));
}

TXRD2R_TEST(keyboard_picture_drawn)
{
    // As large as the game's drawings, with solid lines and nothing cut off at its edges.
    const std::vector<u8> drawn = draw_keyboard_picture();
    CHECK(drawn.size() == static_cast<std::size_t>(kKeyboardPictureWidth) * kKeyboardPictureHeight * 4);
    int solid = 0, at_edge = 0;
    for (int y = 0; y < kKeyboardPictureHeight; ++y)
        for (int x = 0; x < kKeyboardPictureWidth; ++x) {
            const u8 alpha = drawn[(static_cast<std::size_t>(y) * kKeyboardPictureWidth + static_cast<std::size_t>(x)) * 4 + 3];
            solid += alpha == 255;
            at_edge += alpha > 0 && (x == 0 || y == 0 || x == kKeyboardPictureWidth - 1 || y == kKeyboardPictureHeight - 1);
        }
    CHECK(solid > 1000);
    CHECK(at_edge == 0);
}

TXRD2R_TEST(key_pictures_spots)
{
    // The table is searched by halves, so every picture in it must be found; spots go from left to right without overlap, or
    // downwards in one column.
    int pictures = 0;
    for (u32 entry = 19300; entry < 19730; ++entry)
        for (u32 picture = 0; picture < 64; ++picture) {
            const auto spots = button_spots(entry, picture);
            pictures += !spots.empty();
            for (std::size_t i = 0; i < spots.size(); ++i) {
                CHECK(spots[i].w > 0 && spots[i].h > 0 && spots[i].buttons != 0);
                if (i && spots[i].x == spots[i - 1].x) CHECK(spots[i].w == spots[i - 1].w && spots[i].y >= spots[i - 1].y + spots[i - 1].h);
                else if (i) CHECK(spots[i].x >= spots[i - 1].x + spots[i - 1].w);
            }
        }
    CHECK(pictures == 81);
    CHECK(button_spots(19518, 17).empty()); // BUTTON CONFIG's own buttons say what the pad does, whatever is in use
}
