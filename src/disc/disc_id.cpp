#include "disc/disc_id.hpp"

#include "base/sha1.hpp"

#include <array>
#include <cctype>

namespace txrd2r {

namespace {

// Add a row per release once its executable hash has been read from a real disc. Never guess a hash.
constexpr std::array<KnownRelease, 1> kReleases{{
    {"us", "Tokyo Xtreme Racer: Drift 2", "NTSC-U", "SLUS_213.94", "cc3e10615987319a4e2659e9980ea32f7d475a5a", "1.01",
     true},
}};

std::string trim(std::string_view s)
{
    std::size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return std::string(s.substr(a, b - a));
}

} // namespace

std::span<const KnownRelease> known_releases() { return kReleases; }

std::optional<SystemCnf> parse_system_cnf(std::string_view text)
{
    SystemCnf cnf;
    std::size_t pos = 0;
    while (pos < text.size()) {
        std::size_t end = text.find('\n', pos);
        if (end == std::string_view::npos) end = text.size();
        const std::string_view line = text.substr(pos, end - pos);
        pos = end + 1;
        const auto eq = line.find('=');
        if (eq == std::string_view::npos) continue;
        const std::string key = trim(line.substr(0, eq));
        const std::string value = trim(line.substr(eq + 1));
        if (key == "BOOT2") cnf.boot2 = value;
        else if (key == "VER") cnf.version = value;
        else if (key == "VMODE") cnf.vmode = value;
    }
    if (cnf.boot2.empty()) return std::nullopt;

    std::string_view name = cnf.boot2;
    if (const auto colon = name.find(':'); colon != std::string_view::npos) name = name.substr(colon + 1);
    if (const auto slash = name.find_last_of("\\/"); slash != std::string_view::npos) name = name.substr(slash + 1);
    if (const auto semi = name.find(';'); semi != std::string_view::npos) name = name.substr(0, semi);
    cnf.exe_name = std::string(name);
    return cnf;
}

std::optional<DiscInfo> identify_disc(const IsoImage& iso, std::string* error)
{
    const auto cnf_entry = iso.find("SYSTEM.CNF");
    if (!cnf_entry) {
        if (error) *error = "SYSTEM.CNF not found: not a PS2 game disc";
        return std::nullopt;
    }
    const auto cnf_bytes = iso.read_all(*cnf_entry);
    if (!cnf_bytes) {
        if (error) *error = "cannot read SYSTEM.CNF";
        return std::nullopt;
    }
    auto cnf = parse_system_cnf(std::string_view(reinterpret_cast<const char*>(cnf_bytes->data()), cnf_bytes->size()));
    if (!cnf) {
        if (error) *error = "SYSTEM.CNF has no BOOT2 line";
        return std::nullopt;
    }
    const auto exe = iso.find(cnf->exe_name);
    if (!exe) {
        if (error) *error = "boot executable " + cnf->exe_name + " not found";
        return std::nullopt;
    }
    const auto exe_bytes = iso.read_all(*exe);
    if (!exe_bytes) {
        if (error) *error = "cannot read boot executable";
        return std::nullopt;
    }

    DiscInfo info;
    info.cnf = std::move(*cnf);
    info.exe = *exe;
    info.exe_sha1 = Sha1::hex(*exe_bytes);
    for (const auto& r : kReleases) {
        if (info.cnf.exe_name == r.exe_name && info.exe_sha1 == r.exe_sha1) info.release = &r;
    }
    return info;
}

} // namespace txrd2r
