#include "formats/post_course.hpp"

#include <cstring>

namespace txrd2r {

namespace {

template <typename T> T value(ByteSpan d, std::size_t at)
{
    T v{};
    if (at <= d.size() && sizeof(T) <= d.size() - at) std::memcpy(&v, d.data() + at, sizeof(T));
    return v;
}

// A part of a file that begins with a count and that many places.
ByteSpan part(ByteSpan d, u32 index)
{
    if (index >= value<u32>(d, 0)) return {};
    const std::size_t at = value<u32>(d, 4 + 4 * std::size_t{index});
    return at == 0 || at >= d.size() ? ByteSpan{} : d.subspan(at);
}

} // namespace

std::optional<std::vector<PostRun>> decode_post_runs(ByteSpan file, std::string* error)
{
    const u32 count = value<u32>(file, 0);
    std::vector<PostRun> runs;
    for (u32 i = 0; i < count; ++i) {
        const ByteSpan d = part(file, i);
        const std::size_t gates = value<u32>(d, 0);
        if (d.size() < 8 || gates > (d.size() - 8) / 4) {
            if (error) *error = "a run between posts lies outside its file";
            return std::nullopt;
        }
        PostRun& run = runs.emplace_back();
        for (std::size_t g = 0; g < gates; ++g) run.push_back({value<i16>(d, 8 + 4 * g), value<i16>(d, 10 + 4 * g)});
    }
    return runs;
}

std::vector<std::array<float, 3>> course_posts(ByteSpan fixed_scenery)
{
    const ByteSpan pack = part(fixed_scenery, 5);
    const std::size_t first = value<u32>(pack, 4), end = value<u32>(pack, 8);
    std::vector<std::array<float, 3>> posts;
    if (value<u32>(pack, 0) < 2 || end > pack.size()) return posts;
    for (std::size_t at = first; at + 16 <= end && value<float>(pack, at + 12) == 1.0F; at += 16)
        posts.push_back({value<float>(pack, at), value<float>(pack, at + 4), value<float>(pack, at + 8)});
    return posts;
}

} // namespace txrd2r
