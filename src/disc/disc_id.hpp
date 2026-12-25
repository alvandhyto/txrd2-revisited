// Disc identification: which release of the game is this? (docs/FORMATS.md §2)
//
// A release is identified by its boot executable's name AND the SHA-1 of its bytes, never by the volume label
// (the reference disc's label is blank).
#pragma once

#include "base/bytes.hpp"
#include "disc/iso9660.hpp"

#include <optional>
#include <span>
#include <string>

namespace txrd2r {

struct KnownRelease {
    const char* id;          // short stable name used in code and docs, e.g. "us"
    const char* title;       // title as printed on that release
    const char* region;      // "NTSC-U", "PAL", "NTSC-J"
    const char* exe_name;    // boot executable on the disc
    const char* exe_sha1;    // lowercase hex
    const char* cnf_version; // SYSTEM.CNF VER =
    bool primary;            // addresses in docs/specs are quoted for this release
};

std::span<const KnownRelease> known_releases();

struct SystemCnf {
    std::string boot2;   // raw BOOT2 value, e.g. "cdrom0:\SLUS_213.94;1"
    std::string exe_name; // file name part of BOOT2 without device, path or ";1"
    std::string version;
    std::string vmode;
};

std::optional<SystemCnf> parse_system_cnf(std::string_view text);

struct DiscInfo {
    SystemCnf cnf;
    IsoEntry exe;
    std::string exe_sha1;
    const KnownRelease* release = nullptr; // null when the disc is readable but not a known release
};

std::optional<DiscInfo> identify_disc(const IsoImage& iso, std::string* error);

} // namespace txrd2r
