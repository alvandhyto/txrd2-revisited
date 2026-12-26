#include "input/key_bindings.hpp"

#include "input/pad.hpp"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <sstream>

namespace txrd2r {

namespace {

// SDL keycodes, spelled out so that this file needs no SDL: a character's own code, or the key's place plus bit 30.
// tests/test_pad.cpp checks them against SDL's names.
constexpr u32 place(u32 scancode) { return 0x40000000u | scancode; }
constexpr u32 kEnter = '\r', kEscape = 0x1B, kBackspace = 8, kTab = 9, kSpace = ' ', kDelete = 0x7F;
constexpr u32 kRightArrow = place(79), kLeftArrow = place(80), kDownArrow = place(81), kUpArrow = place(82);
constexpr u32 kKeypadEnter = place(88);

struct Named {
    u32 key;
    const char* name;
};
constexpr Named kNames[] = {
    {kEnter, "ENTER"}, {kEscape, "ESC"}, {kBackspace, "BACKSPACE"}, {kTab, "TAB"}, {kSpace, "SPACE"},
    {kDelete, "DELETE"}, {kRightArrow, "RIGHT ARROW"}, {kLeftArrow, "LEFT ARROW"}, {kDownArrow, "DOWN ARROW"},
    {kUpArrow, "UP ARROW"}, {place(57), "CAPS LOCK"}, {place(73), "INSERT"}, {place(74), "HOME"},
    {place(75), "PAGE UP"}, {place(77), "END"}, {place(78), "PAGE DOWN"}, {place(84), "KEYPAD /"},
    {place(85), "KEYPAD *"}, {place(86), "KEYPAD -"}, {place(87), "KEYPAD +"}, {kKeypadEnter, "KEYPAD ENTER"},
    {place(98), "KEYPAD 0"}, {place(99), "KEYPAD ."}, {place(224), "LEFT CTRL"}, {place(225), "LEFT SHIFT"},
    {place(226), "LEFT ALT"}, {place(227), "LEFT CMD"}, {place(228), "RIGHT CTRL"}, {place(229), "RIGHT SHIFT"},
    {place(230), "RIGHT ALT"}, {place(231), "RIGHT CMD"},
};

constexpr const char* kFunctionKeys[kKeyFunctions] = {
    "accel", "brake", "side_brake", "shift_up", "shift_down", "back", "view_change", "back_view", "passing", "light",
    "pause", "hazards", "menu_ok", "menu_cancel", "up", "down", "left", "right",
    "menu_l1", "menu_r1", "menu_l2", "menu_r2", "menu_select", "menu_start",
};

// The defaults of the files without a "version" line, one key each.
constexpr u32 kFirstDefaults[kKeyFunctions] = {kSpace, 'f', '3', 'e', 'q', 'r', kBackspace, 'c', '1', 'z', 'p', 'h', kEnter, kEscape,
                                               kUpArrow, kDownArrow, kLeftArrow, kRightArrow, 'q', 'e', '1', '3', kTab, 'p'};

constexpr int index(KeyFunction f) { return static_cast<int>(f); }
bool for_driving(int f) { return f <= index(KeyFunction::Hazards) || f == index(KeyFunction::Left) || f == index(KeyFunction::Right); }
bool for_menus(int f) { return f >= index(KeyFunction::MenuOk); }
bool together(int f, int g) { return (for_driving(f) && for_driving(g)) || (for_menus(f) && for_menus(g)); }
bool has(const KeyBindings::Keys& keys, u32 key) { return key && std::find(keys.begin(), keys.end(), key) != keys.end(); }

// MenuOk also presses Start, for the "press Start" screens; menus give confirm priority over it (input.md §3), so one
// press never does both there.
constexpr u16 kMenuButtons[] = {static_cast<u16>(kPadCross | kPadStart), kPadTriangle, kPadUp, kPadDown, kPadLeft, kPadRight,
                                kPadL1, kPadR1, kPadL2, kPadR2, kPadSelect, kPadStart};
// Every key of the fixed layout; of two with one button, the first is the one to show.
constexpr u32 kFixedKeys[] = {kEnter, kEscape, kUpArrow, kDownArrow, kLeftArrow, kRightArrow, kSpace, kBackspace, 'r', 'f', 'p',
                              kTab, 'q', 'e', '1', '3', 'z', 'c', 'w', 's', 'a', 'd', kKeypadEnter};

u16 fixed_buttons(u32 key)
{
    switch (key) {
    case kUpArrow:
    case 'w': return kPadUp;
    case kDownArrow:
    case 's': return kPadDown;
    case kLeftArrow:
    case 'a': return kPadLeft;
    case kRightArrow:
    case 'd': return kPadRight;
    case kEnter:
    case kKeypadEnter: return static_cast<u16>(kPadCross | kPadStart);
    case kSpace: return kPadCross;
    case kEscape:
    case kBackspace: return kPadTriangle;
    case 'r': return kPadCircle;
    case 'f': return kPadSquare;
    case 'p': return kPadStart;
    case kTab: return kPadSelect;
    case 'q': return kPadL1;
    case 'e': return kPadR1;
    case '1': return kPadL2;
    case '3': return kPadR2;
    case 'z': return kPadL3;
    case 'c': return kPadR3;
    default: return 0;
    }
}

std::string trimmed(const std::string& s)
{
    const auto a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

} // namespace

KeyBindings KeyBindings::defaults()
{
    return {{{{kUpArrow, 'w'}, {kDownArrow, 's'}, {kSpace}, {'e'}, {'q'}, {'r'}, {'v'}, {'c'}, {'1'}, {'z'}, {'p'}, {'h'},
              {kEnter}, {kEscape}, {kUpArrow, 'w'}, {kDownArrow, 's'}, {kLeftArrow, 'a'}, {kRightArrow, 'd'},
              {'q'}, {'e'}, {'1'}, {'3'}, {kTab}, {'p'}}}};
}

u32 KeyBindings::menu_key(u16 button) const
{
    for (int f = kKeyFunctions - 1; f >= index(KeyFunction::MenuOk); --f) // from the end: START before OK, which presses it too
        if (kMenuButtons[f - index(KeyFunction::MenuOk)] & button)
            for (const u32 key : keys[static_cast<std::size_t>(f)])
                if (key) return key;
    for (const u32 key : kFixedKeys)
        if (menu_buttons(key) & button) return key;
    return 0;
}

u16 KeyBindings::menu_buttons(u32 key) const
{
    if (!key) return 0;
    u16 buttons = 0;
    for (int f = index(KeyFunction::MenuOk); f < kKeyFunctions; ++f)
        if (has(keys[static_cast<std::size_t>(f)], key))
            buttons = static_cast<u16>(buttons | kMenuButtons[f - index(KeyFunction::MenuOk)]);
    return buttons ? buttons : fixed_buttons(key);
}

u32 KeyBindings::functions(u32 key) const
{
    u32 bits = 0;
    for (std::size_t f = 0; key && f < keys.size(); ++f)
        if (has(keys[f], key)) bits |= 1u << f;
    return bits;
}

void KeyBindings::bind(int f, int slot, u32 key)
{
    Keys& mine = keys[static_cast<std::size_t>(f)];
    u32& place = mine[static_cast<std::size_t>(slot)];
    const u32 old = place;
    if (!key || key == old) {
        place = 0;
        return;
    }
    for (u32& k : mine)
        if (k == key) k = 0;
    place = key;
    for (int g = 0; g < kKeyFunctions; ++g) {
        if (g == f || !together(f, g)) continue;
        for (u32& k : keys[static_cast<std::size_t>(g)]) {
            if (k != key) continue;
            k = old;
            if (shared(g)) k = 0;
        }
    }
}

bool KeyBindings::shared(int f) const
{
    for (const u32 key : keys[static_cast<std::size_t>(f)])
        for (int g = 0; key && g < kKeyFunctions; ++g)
            if (g != f && together(f, g) && has(keys[static_cast<std::size_t>(g)], key)) return true;
    return false;
}

bool KeyBindings::any_shared() const
{
    for (int f = 0; f < kKeyFunctions; ++f)
        if (shared(f)) return true;
    return false;
}

std::string KeyBindings::to_text() const
{
    std::string s = "# txrd2r keyboard: function = key, key. Set in GAME OPTION, BUTTON CONFIG, KEYBOARD.\nversion = 2\n";
    for (std::size_t f = 0; f < keys.size(); ++f) {
        s += std::string(kFunctionKeys[f]) + " = " + key_name(keys[f][0]);
        s += keys[f][1] ? ", " + key_name(keys[f][1]) + "\n" : "\n";
    }
    return s;
}

KeyBindings KeyBindings::from_text(const std::string& text)
{
    KeyBindings b = defaults();
    bool first_version = true;
    std::array<bool, kKeyFunctions> chosen{};
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        const auto eq = line.find('=');
        if (line.empty() || line[0] == '#' || eq == std::string::npos) continue;
        const std::string name = trimmed(line.substr(0, eq)), value = trimmed(line.substr(eq + 1));
        if (name == "version") first_version = false;
        const auto comma = value.find(", "); // the comma key itself has no space after it, or a comma too
        const std::string words[kKeysEach] = {value.substr(0, comma), comma == std::string::npos ? "NONE" : trimmed(value.substr(comma + 2))};
        Keys read{};
        bool understood = true;
        for (std::size_t i = 0; i < read.size(); ++i) {
            read[i] = key_from_name(words[i]);
            if (!read[i] && words[i] != "NONE") understood = false;
        }
        for (std::size_t f = 0; understood && f < b.keys.size(); ++f)
            if (name == kFunctionKeys[f]) {
                if (first_version && read[0] == kFirstDefaults[f]) continue;
                b.keys[f] = read;
                chosen[f] = true;
            }
    }
    // A key the player chose isn't also a default of another function.
    for (int f = 0; f < kKeyFunctions; ++f)
        for (int g = 0; chosen[static_cast<std::size_t>(f)] && g < kKeyFunctions; ++g)
            for (u32& k : b.keys[static_cast<std::size_t>(g)])
                if (!chosen[static_cast<std::size_t>(g)] && together(f, g) && has(b.keys[static_cast<std::size_t>(f)], k)) k = 0;
    return b;
}

KeyBindings KeyBindings::load(const std::string& path)
{
    std::ifstream f(path, std::ios::binary);
    if (!f) return defaults();
    return from_text({std::istreambuf_iterator<char>(f), {}});
}

bool KeyBindings::save(const std::string& path) const
{
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    f << to_text();
    f.flush();
    return static_cast<bool>(f);
}

std::string key_name(u32 key)
{
    for (const Named& n : kNames)
        if (n.key == key) return n.name;
    if (key >= place(58) && key <= place(69)) return "F" + std::to_string(key - place(57));
    if (key >= place(89) && key <= place(97)) return "KEYPAD " + std::to_string(key - place(88));
    if (key >= 'a' && key <= 'z') return std::string(1, static_cast<char>(key - 'a' + 'A'));
    if (key > ' ' && key < 0x7F) return std::string(1, static_cast<char>(key));
    return key ? "KEY " + std::to_string(key) : "NONE";
}

std::string key_short_name(u32 key)
{
    switch (key) {
    case kLeftArrow: return "\x1<";
    case kRightArrow: return "\x1>";
    case kUpArrow: return "\x1^";
    case kDownArrow: return "\x1_";
    case kBackspace: return "BKSP";
    case kDelete: return "DEL";
    case place(57): return "CAPS";
    case place(73): return "INS";
    case place(75): return "PGUP";
    case place(78): return "PGDN";
    case kKeypadEnter: return "ENTER";
    default: break;
    }
    std::string s = key_name(key);
    for (const char* side : {"LEFT ", "RIGHT ", "KEYPAD "})
        if (s.rfind(side, 0) == 0) return s.substr(std::char_traits<char>::length(side));
    return s.rfind("KEY ", 0) == 0 ? "?" : s;
}

u32 key_from_name(const std::string& name)
{
    for (const Named& n : kNames)
        if (name == n.name) return n.key;
    if (name.size() == 1 && name[0] > ' ' && name[0] < 0x7F) {
        const char c = name[0];
        return static_cast<u32>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
    }
    const auto number = [&](std::size_t from) {
        u32 v = 0;
        const char* end = name.data() + name.size();
        const auto r = std::from_chars(name.data() + from, end, v);
        return r.ec == std::errc() && r.ptr == end ? v : 0u;
    };
    if (name.rfind("KEYPAD ", 0) == 0) {
        const u32 n = number(7);
        return n >= 1 && n <= 9 ? place(88) + n : 0;
    }
    if (name.rfind("KEY ", 0) == 0) return number(4);
    if (name.size() > 1 && name[0] == 'F') {
        const u32 n = number(1);
        return n >= 1 && n <= 12 ? place(57) + n : 0;
    }
    return 0;
}

} // namespace txrd2r
