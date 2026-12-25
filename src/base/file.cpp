#include "base/file.hpp"

namespace txrd2r {

namespace {

bool seek64(std::FILE* f, u64 offset)
{
#if defined(_WIN32)
    return _fseeki64(f, static_cast<long long>(offset), SEEK_SET) == 0;
#else
    return fseeko(f, static_cast<off_t>(offset), SEEK_SET) == 0;
#endif
}

} // namespace

std::unique_ptr<File> File::open(const std::filesystem::path& path, std::string* error)
{
    std::error_code ec;
    const auto size = std::filesystem::file_size(path, ec);
    if (ec) {
        if (error) *error = "cannot stat " + path.string() + ": " + ec.message();
        return nullptr;
    }
#if defined(_WIN32)
    std::FILE* f = _wfopen(path.c_str(), L"rb");
#else
    std::FILE* f = std::fopen(path.c_str(), "rb");
#endif
    if (!f) {
        if (error) *error = "cannot open " + path.string();
        return nullptr;
    }
    return std::unique_ptr<File>(new File(f, static_cast<u64>(size)));
}

File::~File()
{
    if (file_) std::fclose(file_);
}

bool File::read_at(u64 offset, void* dst, std::size_t count) const
{
    if (offset > size_ || count > size_ - offset) return false;
    std::lock_guard lock(mutex_);
    if (!seek64(file_, offset)) return false;
    return std::fread(dst, 1, count, file_) == count;
}

std::optional<std::vector<u8>> read_whole_file(const std::filesystem::path& path)
{
    auto file = File::open(path, nullptr);
    if (!file) return std::nullopt;
    std::vector<u8> data(static_cast<std::size_t>(file->size()));
    if (!data.empty() && !file->read_at(0, data.data(), data.size())) return std::nullopt;
    return data;
}

bool write_whole_file(const std::filesystem::path& path, ByteSpan data)
{
#if defined(_WIN32)
    std::FILE* f = _wfopen(path.c_str(), L"wb");
#else
    std::FILE* f = std::fopen(path.c_str(), "wb");
#endif
    if (!f) return false;
    const bool ok = data.empty() || std::fwrite(data.data(), 1, data.size(), f) == data.size();
    return std::fclose(f) == 0 && ok;
}

} // namespace txrd2r
