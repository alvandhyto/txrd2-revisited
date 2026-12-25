#include "save/system_data.hpp"

#include "disc/exe_image.hpp"

#include <filesystem>

namespace txrd2r {

using namespace memcard;

SystemDataStore::SystemDataStore(CardFolder card, std::vector<u8> icon, const ExeImage* exe)
    : card_(std::move(card)), icon_(std::move(icon))
{
    std::optional<IconSysLook> look;
    if (exe) look = read_icon_sys_look(*exe, SaveKind::System);
    look_ = look ? std::move(*look) : fallback_icon_sys_look(SaveKind::System);
}

int SystemDataStore::slot_state() const
{
    std::error_code ec;
    if (!std::filesystem::is_directory(card_.save_dir(SaveKind::System, kSlot), ec)) return 1;
    auto size_of = [&](int file) -> std::optional<u64> {
        std::error_code e;
        const auto n = std::filesystem::file_size(card_.file_path(SaveKind::System, kSlot, file), e);
        if (e) return std::nullopt;
        return n;
    };
    const auto sys = size_of(kFileIconSys), icon = size_of(kFileIcon0), data = size_of(kFileData);
    if (!sys || !icon || !data) return 3;
    if (*sys != kIconSysSize || *icon != icon_.size()) return 3;
    return 4; // the data file only has to hold the summary, which is empty for SYS
}

bool SystemDataStore::can_save() const { return !icon_.empty(); }

LoadStatus SystemDataStore::read(std::vector<u8>* data) const
{
    const auto file = card_.read_file(SaveKind::System, kSlot, kFileData);
    if (!file) return LoadStatus::Missing;
    return unpack_data_file(*file, kSaveStateSize, data);
}

void SystemDataStore::apply(std::vector<u8> data, SystemConfig& config)
{
    if (state_.assign(std::move(data))) config = state_.load_config();
}

bool SystemDataStore::save(const SystemConfig& config, std::string* error)
{
    state_.store_config(config);
    if (icon_.empty()) {
        if (error) *error = "no icon (archive entry 0)";
        return false;
    }
    // §4: page 22 asks for no summary.
    const auto data_file = pack_data_file(state_.bytes(), 0);
    const auto icon_sys = build_icon_sys(look_, SaveKind::System, kSlot);
    return card_.write_save(SaveKind::System, kSlot, data_file, icon_, icon_sys, error);
}

LoadStatus SystemDataStore::load(SystemConfig& config)
{
    std::vector<u8> data;
    const LoadStatus st = read(&data);
    if (st == LoadStatus::Ok) apply(std::move(data), config);
    return st;
}

} // namespace txrd2r
