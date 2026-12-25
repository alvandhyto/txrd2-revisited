// Virtual file system: every asset load goes through here so mods can replace any archive entry.
//
// Layering, highest priority first:
//   1. override directories, in the order they were added: <dir>/<index as 5 digits>.bin holds the
//      entry's real (decompressed) contents, e.g. mods/my_mod/03101.bin
//   2. BUILD.DAT on the player's disc
#pragma once

#include "disc/build_archive.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class Vfs {
public:
    explicit Vfs(const BuildArchive& archive) : archive_(archive) {}

    void add_override_dir(std::filesystem::path dir) { overrides_.push_back(std::move(dir)); }

    std::size_t entry_count() const { return archive_.count(); }
    bool is_overridden(std::size_t index) const;
    std::optional<std::vector<u8>> load(std::size_t index, std::string* error) const;
    // Part of an entry (override file or archive), for streams too big to load whole.
    bool load_range(std::size_t index, u64 offset, void* dst, std::size_t count, std::string* error) const;
    // The entry's size as load() would return it (override file size, or the archive entry's size).
    u64 size(std::size_t index) const;

    // The entry's tag in the archive's list: a chunk's place in its scenery group, among others (build_archive.md §2.3).
    u32 tag(std::size_t index) const { return index < archive_.count() ? archive_.entry(index).tag : 0; }

    static std::string override_file_name(std::size_t index);

private:
    const BuildArchive& archive_;
    std::vector<std::filesystem::path> overrides_;
};

} // namespace txrd2r
