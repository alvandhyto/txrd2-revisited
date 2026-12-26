#include "formats/text.hpp"

#include "base/ee_float.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace txrd2r {

namespace {

// Glyph numbers 11..31 (font.md §2): the punctuation that comes after the digits.
constexpr const char* kPunctuation = "!\"#%&'()*+,-./:;<=>?@";

std::vector<std::vector<u16>> split(ByteSpan d)
{
    std::vector<std::vector<u16>> out(1);
    for (std::size_t i = 0; i + 1 < d.size(); i += 2) {
        const u16 w = read_le16(&d[i]);
        if (w == kTextEnd) out.emplace_back();
        else out.back().push_back(w);
    }
    if (out.back().empty()) out.pop_back(); // nothing after the last separator
    return out;
}

} // namespace

std::optional<TextBank> TextBank::decode(ByteSpan short_bank, ByteSpan long_bank, std::string* error)
{
    if (short_bank.size() % 2 || long_bank.size() % 2) {
        if (error) *error = "text bank of odd size";
        return std::nullopt;
    }
    TextBank t;
    t.short_ = split(short_bank);
    t.long_ = split(long_bank);
    return t;
}

std::optional<TextBank> TextBank::load(const Vfs& vfs, std::string* error, u32 long_entry)
{
    const auto a = vfs.load(kShortTextEntry, error);
    if (!a) return std::nullopt;
    const auto b = vfs.load(long_entry, error);
    if (!b) return std::nullopt;
    return decode(*a, *b, error);
}

const std::vector<u16>& TextBank::string(u32 id) const
{
    static const std::vector<u16> empty;
    // text.md §2: ids below 709 are the short bank's, the rest count from the long bank's start.
    if (id < kLongTextFirstId) return id < short_.size() ? short_[id] : empty;
    const std::size_t i = id - kLongTextFirstId;
    return i < long_.size() ? long_[i] : empty;
}

namespace {

// The whole part, then the rest times a power of ten and a half more, cut. (0x20786C)
std::string with_decimals(float value, int places)
{
    using ee::Real;
    const Real size = std::fabs(value);
    int whole = static_cast<int>(size.v), unit = 1;
    for (int i = 0; i < places; ++i) unit *= 10;
    int part = static_cast<int>(((size - Real(static_cast<float>(whole))) * Real(static_cast<float>(unit)) + Real(0.5f)).v);
    if (part == unit) {
        part = 0;
        ++whole;
    }
    std::string out = (value < 0 ? "-" : "") + std::to_string(whole);
    if (places > 0) out += "." + std::to_string(unit + part).substr(1);
    return out;
}

} // namespace

std::vector<u16> format_text(const std::vector<u16>& format, const std::vector<TextArg>& args)
{
    // text.md §3.1 (0x2072E0): each argument code takes the next argument. 0xFFFD takes a palette number (written as
    // 0xFFFD n); 0xFFFB a string; 0xFFFA - k a number padded with spaces to k digits (k = 0: as is); 0xFFE6 - k a
    // number padded with zeros to k digits; 0xFFF0 - k one with k decimals, rounded; 0xFFD6 thousands. 0xFFFC carries an argument word of its own and is copied.
    std::vector<u16> out;
    std::size_t next = 0;
    const auto take = [&]() -> const TextArg* { return next < args.size() ? &args[next++] : nullptr; };
    for (std::size_t i = 0; i < format.size(); ++i) {
        const u16 g = format[i];
        if (g == kTextArgCode && i + 1 < format.size()) {
            out.push_back(g);
            out.push_back(format[++i]);
            continue;
        }
        if (g == kTextPalette) {
            // a missing argument leaves the palette as it is
            if (const TextArg* a = take(); a && a->is_number) {
                out.push_back(g);
                out.push_back(static_cast<u16>(a->number));
            }
            continue;
        }
        const bool is_string = g == 0xFFFB || g == 0xFFD5; // a player's titles come as one string
        const bool spaced = g >= 0xFFF1 && g <= 0xFFFA, zeroed = g >= 0xFFDD && g <= 0xFFE6;
        const bool fraction = g >= 0xFFE7 && g <= 0xFFF0, thousands = g == 0xFFD6;
        if (!is_string && !spaced && !zeroed && !fraction && !thousands) {
            out.push_back(g);
            continue;
        }
        const TextArg* a = take();
        if (!a) continue; // a missing argument prints nothing
        if (!a->is_number) {
            out.insert(out.end(), a->glyphs.begin(), a->glyphs.end());
            continue;
        }
        std::string digits = std::to_string(a->number);
        if (fraction) digits = with_decimals(a->fraction, 0xFFF0 - g);
        if (thousands && a->number != 0) digits += "000";
        const std::size_t width = static_cast<std::size_t>(spaced ? 0xFFFA - g : zeroed ? 0xFFE6 - g : 0);
        if (digits.size() < width) digits.insert(0, width - digits.size(), zeroed ? '0' : ' ');
        const auto glyphs = ascii_to_glyphs(digits);
        out.insert(out.end(), glyphs.begin(), glyphs.end());
    }
    return out;
}

std::string text_to_ascii(const std::vector<u16>& glyphs)
{
    std::string s;
    for (const u16 g : glyphs) {
        if (g == 0) s += ' ';
        else if (g >= 1 && g <= 10) s += static_cast<char>('0' + g - 1);
        else if (g >= 11 && g <= 31) s += kPunctuation[g - 11];
        else if (g >= 37 && g <= 62) s += static_cast<char>('A' + g - 37);
        else if (g >= 63 && g <= 88) s += static_cast<char>('a' + g - 63);
        else if (g == kTextNewLine) s += '\n';
        else {
            char buf[8];
            std::snprintf(buf, sizeof buf, "{%04x}", g);
            s += buf;
        }
    }
    return s;
}

std::vector<u16> ascii_to_glyphs(const std::string& s)
{
    std::vector<u16> out;
    for (const char c : s) {
        if (c == ' ') out.push_back(0);
        else if (c >= '0' && c <= '9') out.push_back(static_cast<u16>(1 + c - '0'));
        else if (c >= 'A' && c <= 'Z') out.push_back(static_cast<u16>(37 + c - 'A'));
        else if (c >= 'a' && c <= 'z') out.push_back(static_cast<u16>(63 + c - 'a'));
        else if (c == '\n') out.push_back(kTextNewLine);
        else
            for (u16 i = 0; kPunctuation[i]; ++i)
                if (kPunctuation[i] == c) out.push_back(static_cast<u16>(11 + i));
    }
    return out;
}

void change_unit(std::vector<u16>& text, const std::string& from, const std::string& to)
{
    const auto old = ascii_to_glyphs(from), fresh = ascii_to_glyphs(to);
    if (text.size() < old.size() || !std::equal(old.begin(), old.end(), text.end() - static_cast<std::ptrdiff_t>(old.size()))) return;
    text.resize(text.size() - old.size());
    text.insert(text.end(), fresh.begin(), fresh.end());
}

} // namespace txrd2r
