// The boot executable as the PS2 loads it: read bytes by their address in memory (docs/FORMATS.md §3).
//
// For the few tables the port reads from the player's own disc instead of carrying them (for instance the memory
// card icon.sys colours, docs/formats/memcard.md §6). Addresses are per release; callers check the release.
#pragma once

#include "base/bytes.hpp"
#include "disc/elf.hpp"

#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class IsoImage;
struct DiscInfo;

class ExeImage {
public:
    static std::optional<ExeImage> load(const IsoImage& iso, const DiscInfo& disc, std::string* error);
    static std::optional<ExeImage> from_bytes(std::vector<u8> file, std::string* error);

    // Bytes at [vaddr, vaddr + count) from the loaded segments; false if any of them isn't file-backed.
    bool read(u32 vaddr, void* dst, std::size_t count) const;
    std::optional<u32> word(u32 vaddr) const;
    // A NUL-terminated string at vaddr (at most max_len bytes, without the NUL).
    std::optional<std::vector<u8>> c_string(u32 vaddr, std::size_t max_len) const;

private:
    std::vector<u8> file_;
    ElfInfo elf_;
};

} // namespace txrd2r
