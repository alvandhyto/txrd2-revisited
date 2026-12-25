// BUILD.TOC / BUILD.DAT: the game's main asset archive (docs/formats/build_archive.md).
//
// BUILD.DAT is a flat run of sector-aligned entries; BUILD.TOC indexes them by number (there are no names).
// Entries are almost all UCL/NRV2B-compressed. A block of "external" entries stands for the movie files that
// live outside BUILD.DAT under MOV/.
#pragma once

#include "base/bytes.hpp"
#include "disc/iso9660.hpp"

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

struct BuildEntry {
    u32 sector = 0;        // first sector, relative to the start of BUILD.DAT
    u32 stored_size = 0;   // bytes in BUILD.DAT (the UCL container when compressed)
    u32 unpacked_size = 0; // 0 = stored uncompressed
    u32 tag = 0;           // [?] meaning unknown, see build_archive.md §2.3

    bool compressed() const { return unpacked_size != 0; }
    u32 size() const { return compressed() ? unpacked_size : stored_size; }
};

class BuildArchive {
public:
    static constexpr std::size_t kTocHeaderSize = 16;
    static constexpr std::size_t kTocEntrySize = 16;

    static std::unique_ptr<BuildArchive> open(const IsoImage& iso, std::string* error);

    std::size_t count() const { return entries_.size(); }
    const BuildEntry& entry(std::size_t index) const { return entries_[index]; }
    const std::vector<BuildEntry>& entries() const { return entries_; }

    // Header words 1..3 after the entry count; meaning unknown ([?] build_archive.md §2.1).
    const std::array<u32, 3>& header_words() const { return header_words_; }
    const IsoEntry& dat() const { return dat_; }

    // An external entry has no data in BUILD.DAT; its bytes are a file elsewhere on the disc (§2.4).
    bool is_external(std::size_t index) const { return index != 0 && entries_[index].sector == 0; }
    // The disc file an external entry was matched to, if any.
    const IsoEntry* external_file(std::size_t index) const;

    // Bytes exactly as stored on disc (UCL container for compressed entries).
    std::optional<std::vector<u8>> read_stored(std::size_t index, std::string* error) const;
    // The entry's real contents: decompressed if needed, read from the external file if external.
    std::optional<std::vector<u8>> read(std::size_t index, std::string* error) const;
    // Part of an uncompressed entry stored in BUILD.DAT, for streams too big to load whole (music.md).
    bool read_range(std::size_t index, u64 offset, void* dst, std::size_t count, std::string* error) const;

private:
    explicit BuildArchive(const IsoImage& iso) : iso_(iso) {}
    void match_external_files();

    const IsoImage& iso_;
    IsoEntry dat_;
    std::array<u32, 3> header_words_{};
    std::vector<BuildEntry> entries_;
    std::vector<std::pair<std::size_t, IsoEntry>> externals_; // entry index -> disc file
};

} // namespace txrd2r
