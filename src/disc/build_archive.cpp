#include "disc/build_archive.hpp"

#include "disc/disc_id.hpp"
#include "formats/ucl.hpp"

#include <algorithm>
#include <string_view>

namespace txrd2r {

std::unique_ptr<BuildArchive> BuildArchive::open(const IsoImage& iso, std::string* error)
{
    auto fail = [&](const std::string& why) -> std::unique_ptr<BuildArchive> {
        if (error) *error = why;
        return nullptr;
    };
    const auto toc_entry = iso.find("BUILD.TOC");
    const auto dat_entry = iso.find("BUILD.DAT");
    if (!toc_entry || !dat_entry) return fail("BUILD.TOC / BUILD.DAT not found");
    const auto toc = iso.read_all(*toc_entry);
    if (!toc || toc->size() < kTocHeaderSize) return fail("cannot read BUILD.TOC");

    const u32 count = read_le32(toc->data());
    if (kTocHeaderSize + static_cast<u64>(count) * kTocEntrySize != toc->size())
        return fail("BUILD.TOC size does not match its entry count");

    std::unique_ptr<BuildArchive> archive(new BuildArchive(iso));
    archive->dat_ = *dat_entry;
    for (int i = 0; i < 3; ++i) archive->header_words_[i] = read_le32(toc->data() + 4 + 4 * i);
    archive->entries_.resize(count);
    for (u32 i = 0; i < count; ++i) {
        const u8* p = toc->data() + kTocHeaderSize + static_cast<std::size_t>(i) * kTocEntrySize;
        BuildEntry& e = archive->entries_[i];
        e.sector = read_le32(p + 0);
        e.stored_size = read_le32(p + 4);
        e.unpacked_size = read_le32(p + 8);
        e.tag = read_le32(p + 12);
        if (!archive->is_external(i) &&
            static_cast<u64>(e.sector) * kIsoSectorSize + e.stored_size > archive->dat_.size)
            return fail("BUILD.TOC entry " + std::to_string(i) + " points past the end of BUILD.DAT");
    }
    archive->match_external_files();
    return archive;
}

// §2.4: the external entries are, in order, the movie paths the boot executable names ("\MOV\...PSS;1"
// strings, in the order they appear in the executable). That list is read from the player's own executable,
// then every pairing is checked against the TOC's stored size. Match only if the whole sequence agrees.
void BuildArchive::match_external_files()
{
    std::vector<std::size_t> indices;
    for (std::size_t i = 0; i < entries_.size(); ++i)
        if (is_external(i)) indices.push_back(i);
    if (indices.empty()) return;

    const auto cnf_entry = iso_.find("SYSTEM.CNF");
    if (!cnf_entry) return;
    const auto cnf_bytes = iso_.read_all(*cnf_entry);
    if (!cnf_bytes) return;
    const auto cnf =
        parse_system_cnf(std::string_view(reinterpret_cast<const char*>(cnf_bytes->data()), cnf_bytes->size()));
    if (!cnf) return;
    const auto exe_entry = iso_.find(cnf->exe_name);
    if (!exe_entry) return;
    const auto exe = iso_.read_all(*exe_entry);
    if (!exe) return;

    std::vector<IsoEntry> files;
    const std::string_view text(reinterpret_cast<const char*>(exe->data()), exe->size());
    for (std::size_t pos = text.find("\\MOV\\"); pos != std::string_view::npos; pos = text.find("\\MOV\\", pos + 1)) {
        const std::size_t end = text.find('\0', pos);
        if (end == std::string_view::npos) break;
        const std::string_view path = text.substr(pos, end - pos);
        if (path.size() < 7 || path.substr(path.size() - 6) != ".PSS;1") continue;
        const auto f = iso_.find(path);
        if (!f || f->is_dir) return;
        IsoEntry named = *f;
        named.name = std::string(path.substr(1, path.size() - 3)); // drop leading '\' and ";1"
        std::replace(named.name.begin(), named.name.end(), '\\', '/');
        files.push_back(named);
    }
    if (files.size() != indices.size()) return;
    for (std::size_t k = 0; k < indices.size(); ++k)
        if (files[k].size != entries_[indices[k]].stored_size) return;
    for (std::size_t k = 0; k < indices.size(); ++k) externals_.emplace_back(indices[k], files[k]);
}

const IsoEntry* BuildArchive::external_file(std::size_t index) const
{
    for (const auto& [i, f] : externals_)
        if (i == index) return &f;
    return nullptr;
}

std::optional<std::vector<u8>> BuildArchive::read_stored(std::size_t index, std::string* error) const
{
    if (index >= entries_.size()) {
        if (error) *error = "entry index out of range";
        return std::nullopt;
    }
    if (is_external(index)) {
        const IsoEntry* f = external_file(index);
        if (!f) {
            if (error) *error = "external entry " + std::to_string(index) + " has no matching disc file";
            return std::nullopt;
        }
        return iso_.read_all(*f);
    }
    const BuildEntry& e = entries_[index];
    std::vector<u8> data(e.stored_size);
    if (!data.empty() && !iso_.read(dat_, static_cast<u64>(e.sector) * kIsoSectorSize, data.data(), data.size())) {
        if (error) *error = "read error in BUILD.DAT";
        return std::nullopt;
    }
    return data;
}

bool BuildArchive::read_range(std::size_t index, u64 offset, void* dst, std::size_t count, std::string* error) const
{
    auto fail = [&](const char* why) {
        if (error) *error = why;
        return false;
    };
    if (index >= entries_.size() || is_external(index)) return fail("not an entry stored in BUILD.DAT");
    const BuildEntry& e = entries_[index];
    if (e.compressed()) return fail("compressed entries can't be read in parts");
    if (offset > e.stored_size || count > e.stored_size - offset) return fail("range outside the entry");
    if (!iso_.read(dat_, static_cast<u64>(e.sector) * kIsoSectorSize + offset, dst, count))
        return fail("read error in BUILD.DAT");
    return true;
}

std::optional<std::vector<u8>> BuildArchive::read(std::size_t index, std::string* error) const
{
    auto stored = read_stored(index, error);
    if (!stored || is_external(index) || !entries_[index].compressed()) return stored;
    std::size_t used = 0;
    auto out = ucl_unpack(*stored, entries_[index].unpacked_size, error, &used);
    if (out && used != stored->size()) {
        if (error) *error = "UCL container shorter than the TOC's stored size";
        return std::nullopt;
    }
    return out;
}

} // namespace txrd2r
