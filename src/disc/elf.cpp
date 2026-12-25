#include "disc/elf.hpp"

#include <cstring>

namespace txrd2r {

std::optional<ElfInfo> parse_elf(ByteSpan d, std::string* error)
{
    auto fail = [&](const char* why) -> std::optional<ElfInfo> {
        if (error) *error = why;
        return std::nullopt;
    };
    if (d.size() < 52 || std::memcmp(d.data(), "\x7f" "ELF", 4) != 0) return fail("not an ELF file");
    if (d[4] != 1) return fail("not ELF32");
    if (d[5] != 1) return fail("not little-endian");

    ElfInfo info;
    info.type = read_le16(&d[16]);
    info.machine = read_le16(&d[18]);
    info.entry = read_le32(&d[24]);
    const u32 phoff = read_le32(&d[28]);
    const u32 shoff = read_le32(&d[32]);
    info.flags = read_le32(&d[36]);
    const u16 phentsize = read_le16(&d[42]);
    const u16 phnum = read_le16(&d[44]);
    const u16 shentsize = read_le16(&d[46]);
    const u16 shnum = read_le16(&d[48]);
    const u16 shstrndx = read_le16(&d[50]);

    if (phnum && (phentsize < 32 || static_cast<u64>(phoff) + static_cast<u64>(phnum) * phentsize > d.size()))
        return fail("program headers out of range");
    for (u16 i = 0; i < phnum; ++i) {
        const u8* p = &d[phoff + static_cast<std::size_t>(i) * phentsize];
        ElfSegment s;
        s.type = read_le32(p + 0);
        s.file_offset = read_le32(p + 4);
        s.vaddr = read_le32(p + 8);
        s.file_size = read_le32(p + 16);
        s.mem_size = read_le32(p + 20);
        s.flags = read_le32(p + 24);
        s.align = read_le32(p + 28);
        if (s.type == 1 && static_cast<u64>(s.file_offset) + s.file_size > d.size())
            return fail("loadable segment extends past end of file");
        info.segments.push_back(s);
    }

    // Section headers are optional on the PS2 (the loader ignores them); keep going if they are absent or bad.
    if (shnum && shentsize >= 40 && static_cast<u64>(shoff) + static_cast<u64>(shnum) * shentsize <= d.size()) {
        std::vector<u32> name_offsets;
        for (u16 i = 0; i < shnum; ++i) {
            const u8* p = &d[shoff + static_cast<std::size_t>(i) * shentsize];
            ElfSection s;
            name_offsets.push_back(read_le32(p + 0));
            s.type = read_le32(p + 4);
            s.flags = read_le32(p + 8);
            s.addr = read_le32(p + 12);
            s.file_offset = read_le32(p + 16);
            s.size = read_le32(p + 20);
            info.sections.push_back(s);
        }
        if (shstrndx < info.sections.size()) {
            const auto& strtab = info.sections[shstrndx];
            const u64 end = static_cast<u64>(strtab.file_offset) + strtab.size;
            if (end <= d.size()) {
                for (std::size_t i = 0; i < info.sections.size(); ++i) {
                    u64 pos = static_cast<u64>(strtab.file_offset) + name_offsets[i];
                    std::string name;
                    while (pos < end && d[pos] != 0) name += static_cast<char>(d[pos++]);
                    info.sections[i].name = std::move(name);
                }
            }
        }
    }
    return info;
}

} // namespace txrd2r
