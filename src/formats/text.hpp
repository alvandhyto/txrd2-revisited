// Text banks: the game's strings, addressed by one id (docs/formats/text.md).
#pragma once

#include "base/bytes.hpp"

#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

inline constexpr u32 kShortTextEntry = 19074; // ids below kLongTextFirstId
inline constexpr u32 kLongTextEntry = 19075;
inline constexpr u32 kRaceTextEntry = 19076; // the long bank of a race
inline constexpr u32 kLongTextFirstId = 709;

// Control codes (text.md §3).
inline constexpr u16 kTextEnd = 0xFFFF;
inline constexpr u16 kTextNewLine = 0xFFFE;
inline constexpr u16 kTextPalette = 0xFFFD; // followed by the palette number
inline constexpr u16 kTextArgCode = 0xFFFC; // followed by one word, meaning open

class TextBank {
public:
    // Splits both files at 0xFFFF.
    static std::optional<TextBank> decode(ByteSpan short_bank, ByteSpan long_bank, std::string* error);
    static std::optional<TextBank> load(const class Vfs& vfs, std::string* error, u32 long_entry = kLongTextEntry);

    // The glyph words of string `id`, without the final 0xFFFF. Empty for an unknown id.
    const std::vector<u16>& string(u32 id) const;
    std::size_t short_count() const { return short_.size(); }
    std::size_t long_count() const { return long_.size(); }

private:
    std::vector<std::vector<u16>> short_, long_;
};

// text.md §3 [I]: a string's arguments, taken in the order of its placeholders. 0xFFFB takes a string (its glyphs),
// the number codes a number (in decimal), 0xFFF0..0xFFE7 one with that many decimals.
struct TextArg {
    bool is_number = true;
    int number = 0;
    std::vector<u16> glyphs{};
    float fraction = 0.0f;
    static TextArg num(int n) { return TextArg{true, n, {}}; }
    static TextArg real(float f) { return TextArg{true, 0, {}, f}; }
    static TextArg str(std::vector<u16> g) { return TextArg{false, 0, std::move(g)}; }
};
std::vector<u16> format_text(const std::vector<u16>& format, const std::vector<TextArg>& args);

// For logs and tests: glyph words as ASCII where the font has one, `{xxxx}` otherwise.
std::string text_to_ascii(const std::vector<u16>& glyphs);
// The reverse, for the ASCII subset (font.md §2); used by tests.
std::vector<u16> ascii_to_glyphs(const std::string& s);
// Puts another unit where a text ends with `from`, for metric ones.
void change_unit(std::vector<u16>& text, const std::string& from, const std::string& to);

} // namespace txrd2r
