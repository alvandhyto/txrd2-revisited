#include "vfs/vfs.hpp"

#include <fstream>

#include "base/file.hpp"

#include <cstdio>

namespace txrd2r {

std::string Vfs::override_file_name(std::size_t index)
{
    char name[32];
    std::snprintf(name, sizeof name, "%05zu.bin", index);
    return name;
}

bool Vfs::is_overridden(std::size_t index) const
{
    std::error_code ec;
    for (const auto& dir : overrides_)
        if (std::filesystem::is_regular_file(dir / override_file_name(index), ec)) return true;
    return false;
}

std::optional<std::vector<u8>> Vfs::load(std::size_t index, std::string* error) const
{
    if (index >= archive_.count()) {
        if (error) *error = "entry index out of range";
        return std::nullopt;
    }
    std::error_code ec;
    for (const auto& dir : overrides_) {
        const auto path = dir / override_file_name(index);
        if (std::filesystem::is_regular_file(path, ec)) {
            auto data = read_whole_file(path);
            if (!data && error) *error = "cannot read override " + path.string();
            return data;
        }
    }
    return archive_.read(index, error);
}

bool Vfs::load_range(std::size_t index, u64 offset, void* dst, std::size_t count, std::string* error) const
{
    if (index >= archive_.count()) {
        if (error) *error = "entry index out of range";
        return false;
    }
    std::error_code ec;
    for (const auto& dir : overrides_) {
        const auto path = dir / override_file_name(index);
        if (std::filesystem::is_regular_file(path, ec)) {
            std::ifstream f(path, std::ios::binary);
            f.seekg(static_cast<std::streamoff>(offset));
            f.read(static_cast<char*>(dst), static_cast<std::streamsize>(count));
            if (!f) {
                if (error) *error = "cannot read override " + path.string();
                return false;
            }
            return true;
        }
    }
    return archive_.read_range(index, offset, dst, count, error);
}

u64 Vfs::size(std::size_t index) const
{
    if (index >= archive_.count()) return 0;
    std::error_code ec;
    for (const auto& dir : overrides_) {
        const auto path = dir / override_file_name(index);
        if (std::filesystem::is_regular_file(path, ec)) return std::filesystem::file_size(path, ec);
    }
    return archive_.entry(index).size();
}

} // namespace txrd2r
