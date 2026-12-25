// Reader for PS2 memory card images as PCSX2 keeps them (Mcd001.ps2 …): Sony's card filesystem, docs/formats/
// ps2_card_image.md. Used to import a player's saves into our card folders (memcard.hpp); read-only.
#pragma once

#include "base/bytes.hpp"

#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

struct Ps2CardEntry {
    std::string name;
    bool directory = false;
    u32 size = 0;         // files: bytes; directories: entry count
    u32 first_cluster = 0; // relative to the allocation area
};

class Ps2CardImage {
public:
    // `image`: the whole file, with or without the 16 spare (ECC) bytes after each 512-byte page.
    static std::optional<Ps2CardImage> open(std::vector<u8> image, std::string* error);

    // The entries of a directory ("/" or "/NAME"), without "." and "..".
    std::optional<std::vector<Ps2CardEntry>> list(const std::string& dir, std::string* error) const;
    // A file's bytes ("/DIR/FILE").
    std::optional<std::vector<u8>> read(const std::string& path, std::string* error) const;

private:
    Ps2CardImage() = default;
    const u8* page(u32 index) const;
    const u8* cluster(u32 absolute) const; // 1,024 bytes (two pages), copied into a scratch buffer
    std::optional<u32> fat_next(u32 relative) const;
    std::optional<std::vector<u8>> chain(u32 first_relative, u32 bytes) const;
    std::optional<std::vector<Ps2CardEntry>> entries_of(u32 first_relative, u32 count) const;
    std::optional<Ps2CardEntry> find(const std::string& path) const;

    std::vector<u8> image_;
    u32 page_stride_ = 512; // 528 with the spare bytes
    u32 page_size_ = 512, pages_per_cluster_ = 2, alloc_offset_ = 0, root_cluster_ = 0, clusters_ = 0;
    u32 indirect_[32]{};
    mutable std::vector<u8> scratch_;
};

} // namespace txrd2r
