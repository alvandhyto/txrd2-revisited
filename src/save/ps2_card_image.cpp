#include "save/ps2_card_image.hpp"

#include <cstring>

namespace txrd2r {

namespace {
u32 le32(const u8* p) { return p[0] | p[1] << 8 | p[2] << 16 | static_cast<u32>(p[3]) << 24; }
u16 le16(const u8* p) { return static_cast<u16>(p[0] | p[1] << 8); }
constexpr char kMagic[] = "Sony PS2 Memory Card Format ";
constexpr u16 kModeExists = 0x8000, kModeDirectory = 0x0020;
} // namespace

std::optional<Ps2CardImage> Ps2CardImage::open(std::vector<u8> image, std::string* error)
{
    auto fail = [&](const char* why) -> std::optional<Ps2CardImage> {
        if (error) *error = why;
        return std::nullopt;
    };
    if (image.size() < 0x200 || std::memcmp(image.data(), kMagic, sizeof kMagic - 1) != 0)
        return fail("not a PS2 memory card image (no superblock)");
    Ps2CardImage c;
    const u8* sb = image.data();
    c.page_size_ = le16(sb + 0x28);
    c.pages_per_cluster_ = le16(sb + 0x2A);
    c.clusters_ = le32(sb + 0x30);
    c.alloc_offset_ = le32(sb + 0x34);
    c.root_cluster_ = le32(sb + 0x3C);
    for (int i = 0; i < 32; ++i) c.indirect_[i] = le32(sb + 0x50 + 4 * i);
    if (c.page_size_ != 512 || c.pages_per_cluster_ == 0 || c.pages_per_cluster_ > 16) return fail("unsupported page or cluster size");
    const u64 pages = static_cast<u64>(c.clusters_) * c.pages_per_cluster_;
    if (image.size() == pages * 528) c.page_stride_ = 528;
    else if (image.size() >= pages * 512) c.page_stride_ = 512;
    else return fail("image smaller than its superblock says");
    c.image_ = std::move(image);
    c.scratch_.resize(static_cast<std::size_t>(c.page_size_) * c.pages_per_cluster_);
    return c;
}

const u8* Ps2CardImage::page(u32 index) const
{
    const u64 at = static_cast<u64>(index) * page_stride_;
    return at + page_size_ <= image_.size() ? image_.data() + at : nullptr;
}

const u8* Ps2CardImage::cluster(u32 absolute) const
{
    if (absolute >= clusters_) return nullptr;
    for (u32 p = 0; p < pages_per_cluster_; ++p) {
        const u8* src = page(absolute * pages_per_cluster_ + p);
        if (!src) return nullptr;
        std::memcpy(scratch_.data() + static_cast<std::size_t>(p) * page_size_, src, page_size_);
    }
    return scratch_.data();
}

// FAT entry of a relative cluster: indirect list → FAT cluster → entry (256 per 1,024-byte cluster).
std::optional<u32> Ps2CardImage::fat_next(u32 relative) const
{
    const u32 per = static_cast<u32>(scratch_.size() / 4);
    const u32 fat_cluster_no = relative / per;
    const u32 indirect_slot = fat_cluster_no / per;
    if (indirect_slot >= 32) return std::nullopt;
    const u8* ind = cluster(indirect_[indirect_slot]);
    if (!ind) return std::nullopt;
    const u32 fat_cluster = le32(ind + 4 * (fat_cluster_no % per));
    const u8* fat = cluster(fat_cluster);
    if (!fat) return std::nullopt;
    return le32(fat + 4 * (relative % per));
}

std::optional<std::vector<u8>> Ps2CardImage::chain(u32 first_relative, u32 bytes) const
{
    std::vector<u8> out;
    const u32 csize = static_cast<u32>(scratch_.size());
    u32 c = first_relative;
    for (u32 guard = 0; out.size() < bytes && guard < clusters_; ++guard) {
        const u8* data = cluster(alloc_offset_ + c);
        if (!data) return std::nullopt;
        out.insert(out.end(), data, data + csize);
        if (out.size() >= bytes) break;
        const auto next = fat_next(c);
        if (!next || (*next & 0x80000000u) == 0) return std::nullopt; // free cluster in the middle of a file
        const u32 n = *next & 0x7FFFFFFFu;
        if (n == 0x7FFFFFFFu) break; // end of chain
        c = n;
    }
    if (out.size() < bytes) return std::nullopt;
    out.resize(bytes);
    return out;
}

std::optional<std::vector<Ps2CardEntry>> Ps2CardImage::entries_of(u32 first_relative, u32 count) const
{
    const auto raw = chain(first_relative, count * 512u);
    if (!raw) return std::nullopt;
    std::vector<Ps2CardEntry> out;
    for (u32 i = 0; i < count; ++i) {
        const u8* e = raw->data() + static_cast<std::size_t>(i) * 512;
        const u16 mode = le16(e);
        if (!(mode & kModeExists)) continue;
        Ps2CardEntry ent;
        ent.directory = (mode & kModeDirectory) != 0;
        ent.size = le32(e + 4);
        ent.first_cluster = le32(e + 0x10);
        ent.name.assign(reinterpret_cast<const char*>(e + 0x40), strnlen(reinterpret_cast<const char*>(e + 0x40), 32));
        if (ent.name == "." || ent.name == "..") continue;
        out.push_back(ent);
    }
    return out;
}

std::optional<Ps2CardEntry> Ps2CardImage::find(const std::string& path) const
{
    // the root's own entry ("." in the root directory) gives the number of root entries
    const u8* root = cluster(alloc_offset_ + root_cluster_);
    if (!root) return std::nullopt;
    Ps2CardEntry cur{"/", true, le32(root + 4), root_cluster_};
    std::size_t at = 0;
    while (at < path.size()) {
        while (at < path.size() && path[at] == '/') ++at;
        const std::size_t end = path.find('/', at);
        const std::string part = path.substr(at, end == std::string::npos ? std::string::npos : end - at);
        at = end == std::string::npos ? path.size() : end;
        if (part.empty()) break;
        if (!cur.directory) return std::nullopt;
        const auto list = entries_of(cur.first_cluster, cur.size);
        if (!list) return std::nullopt;
        bool found = false;
        for (const auto& e : *list)
            if (e.name == part) {
                cur = e;
                found = true;
                break;
            }
        if (!found) return std::nullopt;
    }
    return cur;
}

std::optional<std::vector<Ps2CardEntry>> Ps2CardImage::list(const std::string& dir, std::string* error) const
{
    const auto e = find(dir);
    if (!e || !e->directory) {
        if (error) *error = "no directory " + dir;
        return std::nullopt;
    }
    auto out = entries_of(e->first_cluster, e->size);
    if (!out && error) *error = "damaged directory " + dir;
    return out;
}

std::optional<std::vector<u8>> Ps2CardImage::read(const std::string& path, std::string* error) const
{
    const auto e = find(path);
    if (!e || e->directory) {
        if (error) *error = "no file " + path;
        return std::nullopt;
    }
    if (e->size == 0) return std::vector<u8>{};
    auto out = chain(e->first_cluster, e->size);
    if (!out && error) *error = "damaged file " + path;
    return out;
}

} // namespace txrd2r
