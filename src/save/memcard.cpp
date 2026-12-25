#include "save/memcard.hpp"

#include "base/checksum.hpp"
#include "base/file.hpp"
#include "disc/exe_image.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <system_error>
#include <utility>

namespace txrd2r::memcard {

namespace {

constexpr KindInfo kKinds[kKindCount] = {
    {"BASLUS-21394-SYS", 1},  {"BASLUS-21394-RCQ", 20}, {"BASLUS-21394-RTA", 20}, {"BASLUS-21394-RCA", 20},
    {"BASLUS-21394-REC", 20}, {"BASLUS-21394-T", 20},   {"BASLUS-21394-C", 20},
};

// §6, NTSC-U addresses of the tables icon.sys is built from.
constexpr u32 kTitleTable = 0x3C8EF0; // 8-byte records: title pointer, line break
constexpr u32 kBackground = 0x3C8E50;
constexpr u32 kLightDirs = 0x3C8E90;
constexpr u32 kLightColours = 0x3C8EC0;
constexpr u32 kAmbient = 0x3C8E40;
constexpr std::size_t kTitleMax = 0x44;

void put32(std::vector<u8>& v, std::size_t at, u32 x)
{
    for (int i = 0; i < 4; ++i) v[at + i] = static_cast<u8>(x >> (8 * i));
}
u32 get32(ByteSpan v, std::size_t at)
{
    return u32(v[at]) | u32(v[at + 1]) << 8 | u32(v[at + 2]) << 16 | u32(v[at + 3]) << 24;
}

std::string two_digits(int n)
{
    n = ((n % 100) + 100) % 100; // the names have room for two digits
    return std::string{static_cast<char>('0' + n / 10), static_cast<char>('0' + n % 10)};
}

} // namespace

const KindInfo& kind_info(SaveKind kind) { return kKinds[static_cast<int>(kind)]; }

std::string entry_name(SaveKind kind, int slot, int file)
{
    static const char* const kIconNames[4] = {"icon.sys", "icon.00", "icon.01", "icon.02"};
    if (file >= 0 && file < 4) return kIconNames[file];
    std::string name = kind_info(kind).folder;
    if (slot >= 0) name += "." + two_digits(slot);
    if (file >= 5) name += "." + two_digits(file - 4);
    return name;
}

std::vector<u8> pack_data_file(ByteSpan data, u32 summary_size)
{
    if (summary_size > data.size()) summary_size = static_cast<u32>(data.size());
    std::vector<u8> out(kDataHeaderSize + data.size());
    put32(out, 0x0, summary_size);
    put32(out, 0x4, crc16_ccitt(data.first(summary_size)));
    put32(out, 0x8, static_cast<u32>(data.size()));
    put32(out, 0xC, crc16_ccitt(data));
    std::copy(data.begin(), data.end(), out.begin() + kDataHeaderSize);
    return out;
}

const char* load_status_name(LoadStatus s)
{
    switch (s) {
    case LoadStatus::Ok: return "ok";
    case LoadStatus::Missing: return "missing";
    case LoadStatus::WrongSize: return "wrong size";
    case LoadStatus::BadChecksum: return "bad checksum";
    }
    return "?";
}

LoadStatus unpack_data_file(ByteSpan file, u32 expected_size, std::vector<u8>* data)
{
    if (file.size() < kDataHeaderSize) return LoadStatus::WrongSize;
    if (get32(file, 0x8) != expected_size) return LoadStatus::WrongSize;
    if (file.size() != kDataHeaderSize + expected_size) return LoadStatus::WrongSize;
    const ByteSpan body = file.subspan(kDataHeaderSize);
    if (crc16_ccitt(body) != (get32(file, 0xC) & 0xFFFF)) return LoadStatus::BadChecksum;
    if (data) data->assign(body.begin(), body.end());
    return LoadStatus::Ok;
}

std::optional<IconSysLook> read_icon_sys_look(const ExeImage& exe, SaveKind kind)
{
    IconSysLook look;
    if (!exe.read(kBackground, look.background.data(), look.background.size())) return std::nullopt;
    if (!exe.read(kLightDirs, look.light_dirs.data(), look.light_dirs.size())) return std::nullopt;
    if (!exe.read(kLightColours, look.light_colours.data(), look.light_colours.size())) return std::nullopt;
    if (!exe.read(kAmbient, look.ambient.data(), look.ambient.size())) return std::nullopt;
    const u32 rec = kTitleTable + 8u * static_cast<u32>(kind);
    const auto title_ptr = exe.word(rec);
    const auto line_break = exe.word(rec + 4);
    if (!title_ptr || !line_break) return std::nullopt;
    auto title = exe.c_string(*title_ptr, kTitleMax - 1);
    if (!title) return std::nullopt;
    look.title = std::move(*title);
    look.line_break = static_cast<u16>(*line_break);
    return look;
}

IconSysLook fallback_icon_sys_look(SaveKind kind)
{
    IconSysLook look;
    // Opaque grey background, one white light from the front, mid-grey ambient. Floats as on the PS2 (LE).
    auto put_f = [](u8* p, float f) {
        u32 x;
        static_assert(sizeof x == sizeof f);
        std::memcpy(&x, &f, 4);
        for (int i = 0; i < 4; ++i) p[i] = static_cast<u8>(x >> (8 * i));
    };
    for (int c = 0; c < 4; ++c) {
        u8* p = look.background.data() + 16 * c;
        p[0] = p[4] = p[8] = 0x40;
        p[12] = 0x80;
    }
    put_f(look.light_dirs.data() + 8, 1.0f);
    for (int i = 0; i < 3; ++i) put_f(look.light_colours.data() + 4 * i, 1.0f);
    for (int i = 0; i < 3; ++i) put_f(look.ambient.data() + 4 * i, 0.5f);
    std::string t = std::string("TXRD2r ") + kind_info(kind).folder;
    look.title.assign(t.begin(), t.end());
    look.line_break = 7;
    return look;
}

std::vector<u8> build_icon_sys(const IconSysLook& look, SaveKind kind, int slot)
{
    std::vector<u8> s(kIconSysSize, 0);
    s[0] = 'P', s[1] = 'S', s[2] = '2', s[3] = 'D';
    s[6] = static_cast<u8>(look.line_break), s[7] = static_cast<u8>(look.line_break >> 8);
    put32(s, 0x0C, 0x60);
    std::copy(look.background.begin(), look.background.end(), s.begin() + 0x10);
    std::copy(look.light_dirs.begin(), look.light_dirs.end(), s.begin() + 0x50);
    std::copy(look.light_colours.begin(), look.light_colours.end(), s.begin() + 0x80);
    std::copy(look.ambient.begin(), look.ambient.end(), s.begin() + 0xB0);
    const std::size_t n = std::min(look.title.size(), kTitleMax - 1);
    std::copy_n(look.title.begin(), n, s.begin() + 0xC0);
    // Kinds with several slots: the title's last two full-width digits become slot + 1.
    if (kind_info(kind).slots >= 2 && n >= 3) {
        const int number = slot + 1;
        s[0xC0 + n - 3] = static_cast<u8>(s[0xC0 + n - 3] + number / 10);
        s[0xC0 + n - 1] = static_cast<u8>(s[0xC0 + n - 1] + number % 10);
    }
    const std::string icon = entry_name(kind, slot, kFileIcon0);
    for (std::size_t at : {0x104u, 0x144u, 0x184u}) std::copy(icon.begin(), icon.end(), s.begin() + at);
    return s;
}

std::filesystem::path CardFolder::save_dir(SaveKind kind, int slot) const
{
    return root_ / entry_name(kind, slot, kFolder);
}

std::filesystem::path CardFolder::file_path(SaveKind kind, int slot, int file) const
{
    return save_dir(kind, slot) / entry_name(kind, slot, file);
}

bool CardFolder::has_save(SaveKind kind, int slot) const
{
    std::error_code ec;
    return std::filesystem::is_regular_file(file_path(kind, slot, kFileData), ec);
}

bool CardFolder::write_save(SaveKind kind, int slot, ByteSpan data_file, ByteSpan icon, ByteSpan icon_sys,
                            std::string* error) const
{
    namespace fs = std::filesystem;
    const fs::path dir = save_dir(kind, slot);
    const std::pair<int, ByteSpan> files[] = {{kFileIcon0, icon}, {kFileIconSys, icon_sys}, {kFileData, data_file}};
    std::error_code ec;
    if (fs::exists(dir, ec)) {
        for (const auto& [file, bytes] : files) {
            if (file != kFileData)
                if (const auto old = read_file(kind, slot, file); old && std::ranges::equal(*old, bytes)) continue;
            if (!replace_whole_file(file_path(kind, slot, file), bytes, error)) return false;
        }
        return true;
    }
    // A first save is made beside its place, so that there is never a folder with a part of it.
    fs::path made = dir;
    made += ".new";
    fs::remove_all(made, ec);
    fs::create_directories(made, ec);
    if (ec) {
        if (error) *error = "cannot make " + made.string() + ": " + ec.message();
        return false;
    }
    for (const auto& [file, bytes] : files)
        if (!replace_whole_file(made / entry_name(kind, slot, file), bytes, error)) return false;
    fs::rename(made, dir, ec);
    if (ec) {
        if (error) *error = "cannot rename " + made.string() + ": " + ec.message();
        return false;
    }
    sync_folder(root_);
    return true;
}

std::optional<std::vector<u8>> CardFolder::read_file(SaveKind kind, int slot, int file) const
{
    std::ifstream f(file_path(kind, slot, file), std::ios::binary);
    if (!f) return std::nullopt;
    return std::vector<u8>(std::istreambuf_iterator<char>(f), {});
}

std::filesystem::path default_cards_dir(const std::filesystem::path& disc, const std::filesystem::path& current)
{
    const auto beside = (disc.is_absolute() ? disc : current / disc).parent_path() / "memcards", here = current / "memcards";
    const auto saved = [](const std::filesystem::path& cards) { return CardFolder(cards / "card1").has_save(SaveKind::System, 0); };
    if (!saved(beside) && saved(here)) return here;
    std::error_code ec;
    std::filesystem::create_directories(beside, ec);
    return ec ? here : beside;
}

} // namespace txrd2r::memcard
