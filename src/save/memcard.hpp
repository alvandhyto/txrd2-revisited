// Memory card saves, written byte for byte as the PS2 writes them (docs/formats/memcard.md).
//
// A card is a folder on disk; each save is a sub-folder named as on a real card, holding the same files
// (icon.sys, icon.00, the data file). Saves copied off a real card (for instance with a PS2 save manager that
// exports folders) can be dropped in, and ours can go back.
#pragma once

#include "base/bytes.hpp"

#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class ExeImage;

namespace memcard {

// §1: the save kinds, in the game's order.
enum class SaveKind : u8 { System = 0, ReplayCq, ReplayTa, ReplayCa, Record, RecordTour, Conquest };
inline constexpr int kKindCount = 7;

struct KindInfo {
    const char* folder; // NTSC-U folder name: region, product code, the game's suffix
    int slots;          // saves of this kind a card can hold
};
const KindInfo& kind_info(SaveKind kind);

// §2: file numbers within a save.
inline constexpr int kFolder = -1;
inline constexpr int kFileIconSys = 0;
inline constexpr int kFileIcon0 = 1;
inline constexpr int kFileData = 4;

// §2 (0x19EDF0): the name of a save's folder (file kFolder) or of one of its files.
std::string entry_name(SaveKind kind, int slot, int file);

// §5: the data file is a 16-byte header with two CRC-16s, then the data as is.
inline constexpr std::size_t kDataHeaderSize = 0x10;
std::vector<u8> pack_data_file(ByteSpan data, u32 summary_size);

enum class LoadStatus { Ok, Missing, WrongSize, BadChecksum };
const char* load_status_name(LoadStatus s);
// §5.2: the checks a load makes (size in the header, file size, CRC of the data).
LoadStatus unpack_data_file(ByteSpan file, u32 expected_size, std::vector<u8>* data);

// §6: what icon.sys takes from the executable.
struct IconSysLook {
    std::array<u8, 0x40> background{};
    std::array<u8, 0x30> light_dirs{};
    std::array<u8, 0x30> light_colours{};
    std::array<u8, 0x10> ambient{};
    std::vector<u8> title; // Shift-JIS, without the terminating NUL
    u16 line_break = 0;    // where the title's second line starts, in bytes
};
// The look for a kind, read from an NTSC-U executable. nullopt if the executable doesn't have the tables there.
std::optional<IconSysLook> read_icon_sys_look(const ExeImage& exe, SaveKind kind);
// A neutral look of our own, for releases whose tables aren't traced yet. PLACEHOLDER (not the game's).
IconSysLook fallback_icon_sys_look(SaveKind kind);

inline constexpr std::size_t kIconSysSize = 0x3C4;
std::vector<u8> build_icon_sys(const IconSysLook& look, SaveKind kind, int slot);

// §7: icon.00 is archive entry 0 as is.
inline constexpr std::size_t kIconEntry = 0;

// One emulated card: a folder on disk.
class CardFolder {
public:
    explicit CardFolder(std::filesystem::path root) : root_(std::move(root)) {}
    const std::filesystem::path& root() const { return root_; }

    std::filesystem::path save_dir(SaveKind kind, int slot) const;
    std::filesystem::path file_path(SaveKind kind, int slot, int file) const;
    bool has_save(SaveKind kind, int slot) const;

    // Writes the data file, icon.00 and icon.sys (§5.1), the data last. Whenever it is interrupted the save that was there is
    // still whole, or the new one is; a first save is there with all its files or not at all.
    bool write_save(SaveKind kind, int slot, ByteSpan data_file, ByteSpan icon, ByteSpan icon_sys,
                    std::string* error) const;
    std::optional<std::vector<u8>> read_file(SaveKind kind, int slot, int file) const;

private:
    std::filesystem::path root_;
};

// Where the cards live when --cards doesn't say: `memcards` beside the disc image, so that the saves are found from
// whatever folder the game is started. A `memcards` in the current folder, where older builds kept them, is used if it
// has a system save and the one beside the disc has none, or if there can be no folder beside the disc.
std::filesystem::path default_cards_dir(const std::filesystem::path& disc, const std::filesystem::path& current);

} // namespace memcard
} // namespace txrd2r
