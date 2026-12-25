// ELF32 little-endian header reader for the PS2 main executable (docs/FORMATS.md §3).
// Reads headers only: entry point, program headers (what gets loaded where) and section headers.
#pragma once

#include "base/bytes.hpp"

#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

struct ElfSegment {
    u32 type = 0; // 1 = PT_LOAD
    u32 file_offset = 0;
    u32 vaddr = 0;
    u32 file_size = 0;
    u32 mem_size = 0;
    u32 flags = 0; // bit 0 = executable, bit 1 = writable, bit 2 = readable
    u32 align = 0;
};

struct ElfSection {
    std::string name;
    u32 type = 0;
    u32 flags = 0;
    u32 addr = 0;
    u32 file_offset = 0;
    u32 size = 0;
};

struct ElfInfo {
    u16 type = 0;
    u16 machine = 0; // 8 = MIPS
    u32 entry = 0;
    u32 flags = 0;
    std::vector<ElfSegment> segments;
    std::vector<ElfSection> sections;
};

std::optional<ElfInfo> parse_elf(ByteSpan data, std::string* error);

} // namespace txrd2r
