#include "disc/iso9660.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>

namespace txrd2r {

namespace {

// Directory record field offsets (ECMA-119 §9.1). Multi-byte fields are stored both-endian; we read the LE half.
constexpr std::size_t kRecLength = 0;
constexpr std::size_t kRecLba = 2;
constexpr std::size_t kRecSize = 10;
constexpr std::size_t kRecFlags = 25;
constexpr std::size_t kRecNameLength = 32;
constexpr std::size_t kRecName = 33;
constexpr u8 kFlagDirectory = 0x02;

std::string trim_right(std::string s)
{
    while (!s.empty() && (s.back() == ' ' || s.back() == '\0')) s.pop_back();
    return s;
}

bool iequal(std::string_view a, std::string_view b)
{
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
               return std::toupper(static_cast<unsigned char>(x)) == std::toupper(static_cast<unsigned char>(y));
           });
}

std::optional<IsoEntry> parse_record(const u8* rec, std::size_t len)
{
    if (len < kRecName) return std::nullopt;
    const std::size_t name_len = rec[kRecNameLength];
    if (kRecName + name_len > len) return std::nullopt;
    IsoEntry e;
    e.lba = read_le32(rec + kRecLba);
    e.size = read_le32(rec + kRecSize);
    e.is_dir = (rec[kRecFlags] & kFlagDirectory) != 0;
    if (name_len == 1 && (rec[kRecName] == 0 || rec[kRecName] == 1)) {
        e.name = rec[kRecName] == 0 ? "." : "..";
    } else {
        e.name.assign(reinterpret_cast<const char*>(rec + kRecName), name_len);
        if (const auto semi = e.name.find(';'); semi != std::string::npos) e.name.resize(semi);
        if (!e.is_dir && !e.name.empty() && e.name.back() == '.') e.name.pop_back();
    }
    return e;
}

} // namespace

std::unique_ptr<IsoImage> IsoImage::open(const std::filesystem::path& path, std::string* error)
{
    auto file = File::open(path, error);
    if (!file) return nullptr;

    u8 pvd[kIsoSectorSize];
    if (!file->read_at(16ull * kIsoSectorSize, pvd, sizeof pvd)) {
        if (error) *error = "image too small for an ISO9660 volume descriptor";
        return nullptr;
    }
    if (pvd[0] != 1 || std::memcmp(pvd + 1, "CD001", 5) != 0) {
        if (error) *error = "no ISO9660 primary volume descriptor at sector 16 (not a 2048-byte-sector .iso?)";
        return nullptr;
    }

    std::unique_ptr<IsoImage> iso(new IsoImage(std::move(file)));
    iso->volume_id_ = trim_right(std::string(reinterpret_cast<const char*>(pvd + 40), 32));
    auto root = parse_record(pvd + 156, 34);
    if (!root || !root->is_dir) {
        if (error) *error = "bad root directory record";
        return nullptr;
    }
    root->name = "";
    iso->root_ = *root;
    return iso;
}

std::vector<IsoEntry> IsoImage::list(const IsoEntry& dir) const
{
    std::vector<IsoEntry> out;
    if (!dir.is_dir) return out;
    std::vector<u8> data(dir.size);
    if (!file_->read_at(dir.byte_offset(), data.data(), data.size())) return out;

    // Records never straddle a sector; a zero length byte means "rest of this sector is padding".
    std::size_t pos = 0;
    while (pos < data.size()) {
        const std::size_t len = data[pos + kRecLength];
        if (len == 0) {
            pos = (pos / kIsoSectorSize + 1) * kIsoSectorSize;
            continue;
        }
        if (pos + len > data.size()) break;
        if (auto e = parse_record(data.data() + pos, len); e && e->name != "." && e->name != "..") {
            out.push_back(std::move(*e));
        }
        pos += len;
    }
    return out;
}

std::optional<IsoEntry> IsoImage::find(std::string_view path) const
{
    IsoEntry current = root_;
    std::size_t pos = 0;
    while (pos < path.size()) {
        while (pos < path.size() && (path[pos] == '/' || path[pos] == '\\')) ++pos;
        if (pos >= path.size()) break;
        std::size_t end = path.find_first_of("/\\", pos);
        if (end == std::string_view::npos) end = path.size();
        std::string_view part = path.substr(pos, end - pos);
        if (const auto semi = part.find(';'); semi != std::string_view::npos) part = part.substr(0, semi);

        bool found = false;
        for (auto& e : list(current)) {
            if (iequal(e.name, part)) {
                current = e;
                found = true;
                break;
            }
        }
        if (!found) return std::nullopt;
        pos = end;
    }
    return current;
}

bool IsoImage::read(const IsoEntry& entry, u64 offset, void* dst, std::size_t count) const
{
    if (offset > entry.size || count > entry.size - offset) return false;
    return file_->read_at(entry.byte_offset() + offset, dst, count);
}

std::optional<std::vector<u8>> IsoImage::read_all(const IsoEntry& entry) const
{
    std::vector<u8> data(entry.size);
    if (!data.empty() && !read(entry, 0, data.data(), data.size())) return std::nullopt;
    return data;
}

} // namespace txrd2r
