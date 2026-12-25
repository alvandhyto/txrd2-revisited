// Screen animations: the bank at entry 19,722 and how a key's property maps to an item's record
// (docs/formats/anim.md).
#pragma once

#include "base/bytes.hpp"
#include "formats/screen.hpp"

#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

inline constexpr u32 kAnimBankEntry = 19722;

enum class AnimShape : u8 { Linear = 0, Curve = 1, Hold = 2 };

struct AnimKey {
    i32 item = 0;     // index into the screen's item table
    i32 property = 0; // anim.md §3
    AnimShape shape = AnimShape::Curve;
    i32 frame = 0;
    float value = 0;  // for properties >= 60: the bits of an unsigned value, see AnimKey::unsigned_value
    u32 value_bits = 0;
    float tangent_in = 0, tangent_out = 0;
};

struct Anim {
    i32 length = 0;
    std::vector<AnimKey> keys;
};

class AnimBank {
public:
    static std::optional<AnimBank> decode(ByteSpan data, std::string* error);
    const Anim* get(std::size_t index) const { return index < anims_.size() ? &anims_[index] : nullptr; }
    std::size_t size() const { return anims_.size(); }

private:
    std::vector<Anim> anims_;
};

// Where a property lives in an item's record (as 32-bit words) and how it's stored (anim.md §3).
enum class FieldKind : u8 { Int, Float, Unsigned };
struct FieldSlot {
    u32 word = 0;
    FieldKind kind = FieldKind::Int;
};
std::optional<FieldSlot> property_slot(ScreenItemType type, i32 property);

} // namespace txrd2r
