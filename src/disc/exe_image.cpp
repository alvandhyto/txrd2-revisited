#include "disc/exe_image.hpp"

#include "disc/disc_id.hpp"
#include "disc/iso9660.hpp"

#include <cstring>

namespace txrd2r {

std::optional<ExeImage> ExeImage::load(const IsoImage& iso, const DiscInfo& disc, std::string* error)
{
    auto bytes = iso.read_all(disc.exe);
    if (!bytes) {
        if (error) *error = "cannot read boot executable";
        return std::nullopt;
    }
    return from_bytes(std::move(*bytes), error);
}

std::optional<ExeImage> ExeImage::from_bytes(std::vector<u8> file, std::string* error)
{
    auto elf = parse_elf(ByteSpan(file.data(), file.size()), error);
    if (!elf) return std::nullopt;
    ExeImage img;
    img.file_ = std::move(file);
    img.elf_ = std::move(*elf);
    return img;
}

bool ExeImage::read(u32 vaddr, void* dst, std::size_t count) const
{
    auto* out = static_cast<u8*>(dst);
    while (count > 0) {
        const ElfSegment* seg = nullptr;
        for (const auto& s : elf_.segments) {
            if (s.type == 1 && vaddr >= s.vaddr && vaddr - s.vaddr < s.file_size) seg = &s;
        }
        if (!seg) return false;
        const u64 off = u64(seg->file_offset) + (vaddr - seg->vaddr);
        const std::size_t n = std::min<std::size_t>(count, seg->file_size - (vaddr - seg->vaddr));
        if (off + n > file_.size()) return false;
        std::memcpy(out, file_.data() + off, n);
        out += n;
        vaddr += static_cast<u32>(n);
        count -= n;
    }
    return true;
}

std::optional<u32> ExeImage::word(u32 vaddr) const
{
    u8 b[4];
    if (!read(vaddr, b, 4)) return std::nullopt;
    return u32(b[0]) | u32(b[1]) << 8 | u32(b[2]) << 16 | u32(b[3]) << 24;
}

std::optional<std::vector<u8>> ExeImage::c_string(u32 vaddr, std::size_t max_len) const
{
    std::vector<u8> s;
    for (std::size_t i = 0; i < max_len; ++i) {
        u8 c;
        if (!read(vaddr + static_cast<u32>(i), &c, 1)) return std::nullopt;
        if (c == 0) return s;
        s.push_back(c);
    }
    return s;
}

} // namespace txrd2r
