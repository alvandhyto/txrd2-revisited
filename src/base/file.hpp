// Random-access read-only file (64-bit offsets, thread-safe reads) and whole-file helpers.
#pragma once

#include "base/bytes.hpp"

#include <cstdio>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class File {
public:
    static std::unique_ptr<File> open(const std::filesystem::path& path, std::string* error);
    ~File();

    File(const File&) = delete;
    File& operator=(const File&) = delete;

    u64 size() const { return size_; }

    // Reads exactly `count` bytes at `offset`. Returns false on a short read or I/O error.
    bool read_at(u64 offset, void* dst, std::size_t count) const;

private:
    File(std::FILE* f, u64 size) : file_(f), size_(size) {}

    std::FILE* file_;
    u64 size_;
    mutable std::mutex mutex_;
};

std::optional<std::vector<u8>> read_whole_file(const std::filesystem::path& path);
bool write_whole_file(const std::filesystem::path& path, ByteSpan data);
// For what must not be lost: writes `path`.tmp, waits until the disk has it, and puts it in the place of `path`. Whenever the
// program or the machine stops, `path` is the old file or the new one, whole.
bool replace_whole_file(const std::filesystem::path& path, ByteSpan data, std::string* error);
void sync_folder(const std::filesystem::path& folder); // a rename or a new file in it is kept from here on

} // namespace txrd2r
