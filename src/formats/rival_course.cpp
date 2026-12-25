#include "formats/rival_course.hpp"

#include "disc/exe_image.hpp"
#include "formats/course.hpp"

#include <bit>

namespace txrd2r {

namespace {

constexpr u32 kEntries = 0x3B3970; // a row of the course table: the entry for direction 0, then for direction 1
constexpr std::size_t kHeader = 0x18, kSection = 0x20;

RivalSection read_section(const u8* p)
{
    return {p[0], static_cast<int>(read_le32(p + 4)), static_cast<int>(read_le32(p + 8)),
            std::bit_cast<float>(read_le32(p + 0x10)), static_cast<int>(read_le32(p + 0x14))};
}

std::nullopt_t fail(std::string* error, const char* what)
{
    if (error) *error = what;
    return std::nullopt;
}

} // namespace

const RivalSection& RivalCourse::beside(int section, int step) const
{
    const int i = section + step;
    return i < 0 ? before_first : i >= static_cast<int>(sections.size()) ? after_last : sections[static_cast<std::size_t>(i)];
}

int rival_course_entry(const ExeImage& exe, int course, int direction)
{
    u8 word[4];
    if (course < 0 || course >= kCourseCount || direction < 0 || direction > 1) return -1;
    if (!exe.read(kEntries + static_cast<u32>(course * 8 + direction * 4), word, sizeof word)) return -1;
    return static_cast<int>(read_le32(word));
}

std::optional<RivalCourse> decode_rival_course(ByteSpan file, std::string* error)
{
    if (file.size() < kHeader || file[0] != 'A' || file[1] != 'I' || read_le16(&file[2]) != 5)
        return fail(error, "rival course: not a file of version 5");
    const u32 points = read_le32(&file[4]), sections = read_le32(&file[8]);
    if (points == 0 || sections == 0 || points > file.size() || sections > file.size()
        || kHeader + 4 * std::size_t{points} + kSection * std::size_t{sections} > file.size())
        return fail(error, "rival course: cut short");
    RivalCourse c;
    c.steady = std::bit_cast<float>(read_le32(&file[0xC]));
    const u8* p = file.data() + kHeader;
    for (u32 i = 0; i < points; ++i, p += 4) {
        const u32 w = read_le32(p);
        c.points.push_back({static_cast<int>(w & 0x3FF), static_cast<int>(w >> 10 & 0x3FF), static_cast<int>(w >> 20)});
    }
    if (points >= kSection / 4) c.before_first = read_section(p - kSection);
    for (u32 i = 0; i < sections; ++i, p += kSection) c.sections.push_back(read_section(p));
    return c;
}

} // namespace txrd2r
