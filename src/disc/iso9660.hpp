// ISO9660 reader for 2048-byte-sector .iso images (docs/FORMATS.md §1).
//
// Only what the PS2 disc uses: the primary volume descriptor at sector 16 and plain directory records.
// No Joliet, no Rock Ridge, no multi-extent files. Raw 2352-byte .bin images and CHD are not yet supported
// (see docs/dev/DISC.md).
#pragma once

#include "base/bytes.hpp"
#include "base/file.hpp"

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace txrd2r {

inline constexpr u32 kIsoSectorSize = 2048;

struct IsoEntry {
    std::string name; // without the ";1" version suffix
    u32 lba = 0;      // first sector
    u32 size = 0;     // bytes
    bool is_dir = false;

    u64 byte_offset() const { return static_cast<u64>(lba) * kIsoSectorSize; }
};

class IsoImage {
public:
    static std::unique_ptr<IsoImage> open(const std::filesystem::path& path, std::string* error);

    const std::string& volume_id() const { return volume_id_; }
    const IsoEntry& root() const { return root_; }
    const File& file() const { return *file_; }

    std::vector<IsoEntry> list(const IsoEntry& dir) const;

    // Case-insensitive lookup of a '/'- or '\'-separated path, e.g. "MOV/MV0/00_OP.PSS".
    std::optional<IsoEntry> find(std::string_view path) const;

    bool read(const IsoEntry& entry, u64 offset, void* dst, std::size_t count) const;
    std::optional<std::vector<u8>> read_all(const IsoEntry& entry) const;

private:
    explicit IsoImage(std::unique_ptr<File> file) : file_(std::move(file)) {}

    std::unique_ptr<File> file_;
    std::string volume_id_;
    IsoEntry root_;
};

} // namespace txrd2r
