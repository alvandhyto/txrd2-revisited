// The posts of the lots that are driven round posts, and the ways through them (docs/formats/post_course.md).
#pragma once

#include "base/bytes.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

struct PostGate { int from = 0, to = 0; }; // passed between these two posts
using PostRun = std::vector<PostGate>;     // in the order they are driven

inline constexpr int kPostRunsEntry = 19184; // of the archive

std::optional<std::vector<PostRun>> decode_post_runs(ByteSpan file, std::string* error);
// Where a course's posts stand, from its fixed scenery file; none on most courses.
std::vector<std::array<float, 3>> course_posts(ByteSpan fixed_scenery);

} // namespace txrd2r
