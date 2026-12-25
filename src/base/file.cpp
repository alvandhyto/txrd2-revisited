#include "base/file.hpp"

#if defined(_WIN32)
#include <io.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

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

bool sync_file(std::FILE* f)
{
#if defined(_WIN32)
    return _commit(_fileno(f)) == 0;
#elif defined(F_BARRIERFSYNC) // Apple: what comes after it, the rename, can't reach the disk first
    return fcntl(fileno(f), F_BARRIERFSYNC) == 0 || fsync(fileno(f)) == 0;
#else
    return fsync(fileno(f)) == 0;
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

bool replace_whole_file(const std::filesystem::path& path, ByteSpan data, std::string* error)
{
    auto tmp = path;
    tmp += ".tmp";
#if defined(_WIN32)
    std::FILE* f = _wfopen(tmp.c_str(), L"wb");
#else
    std::FILE* f = std::fopen(tmp.c_str(), "wb");
#endif
    if (!f) {
        if (error) *error = "cannot create " + tmp.string();
        return false;
    }
    bool ok = data.empty() || std::fwrite(data.data(), 1, data.size(), f) == data.size();
    ok = ok && std::fflush(f) == 0 && sync_file(f);
    ok = std::fclose(f) == 0 && ok; // a full disk may only show here
    std::error_code ec;
    if (!ok) {
        if (error) *error = "cannot write " + tmp.string();
        std::filesystem::remove(tmp, ec);
        return false;
    }
    std::filesystem::rename(tmp, path, ec);
    if (ec) {
        if (error) *error = "cannot rename " + tmp.string() + ": " + ec.message();
        return false;
    }
    sync_folder(path.parent_path());
    return true;
}

void sync_folder([[maybe_unused]] const std::filesystem::path& folder)
{
#if !defined(_WIN32)
    const int f = ::open(folder.c_str(), O_RDONLY);
    if (f < 0) return;
    fsync(f);
    ::close(f);
#endif
}

} // namespace txrd2r
