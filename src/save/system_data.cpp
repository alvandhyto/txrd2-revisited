#include "save/system_data.hpp"

#include "base/log.hpp"
#include "disc/exe_image.hpp"

#include <algorithm>
#include <ctime>
#include <filesystem>

namespace txrd2r {

using namespace memcard;

namespace {

constexpr std::size_t kStampLength = 19;

// "2026-12-26_03-24-05", the player's time
std::string time_stamp()
{
    const std::time_t now = std::time(nullptr);
    std::tm t{};
#if defined(_WIN32)
    localtime_s(&t, &now);
#else
    localtime_r(&now, &t);
#endif
    char text[32];
    return {text, std::strftime(text, sizeof text, "%Y-%m-%d_%H-%M-%S", &t)};
}

} // namespace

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
    if (!state_.assign(std::move(data))) return;
    on_card_ = state_.bytes();
    config = state_.load_config();
}

bool SystemDataStore::save(const SystemConfig& config, std::string* error)
{
    state_.store_config(config);
    std::string why;
    // the player asked for it, so it goes on without the copy
    if (!keep_copy(&why)) TXRD2R_LOG_ERROR("backup: %s", why.c_str());
    return write(error);
}

bool SystemDataStore::write(std::string* error)
{
    if (icon_.empty()) {
        if (error) *error = "no icon (archive entry 0)";
        return false;
    }
    // §4: page 22 asks for no summary.
    const auto data_file = pack_data_file(state_.bytes(), 0);
    const auto icon_sys = build_icon_sys(look_, SaveKind::System, kSlot);
    if (!card_.write_save(SaveKind::System, kSlot, data_file, icon_, icon_sys, error)) return false;
    on_card_ = state_.bytes();
    copied_ = true; // the save there is this run's from now on
    return true;
}

bool SystemDataStore::unsaved(const SystemConfig& config)
{
    state_.store_config(config);
    return !SaveState::same_but_time(state_.bytes(), on_card_); // the time played alone is nothing to save
}

SystemDataStore::Auto SystemDataStore::autosave(const SystemConfig& config, std::string* error)
{
    if (on_card_.empty() && !state_.conquest_started()) return Auto::Nothing;
    if (!unsaved(config)) return Auto::Nothing;
    std::error_code ec;
    if (std::filesystem::exists(card_.save_dir(SaveKind::System, kSlot), ec) || ec) {
        std::vector<u8> there;
        if (on_card_.empty() || read(&there) != LoadStatus::Ok || there != on_card_) return Auto::Waiting;
    }
    return keep_copy(error) && write(error) ? Auto::Saved : Auto::Failed;
}

bool SystemDataStore::keep_copy(std::string* error) const
{
    namespace fs = std::filesystem;
    std::vector<u8> there;
    if (read(&there) != LoadStatus::Ok) return true; // nothing worth keeping
    if (copied_ && there == on_card_) return true;

    std::error_code ec;
    std::vector<fs::path> copies; // by their names, which begin with the date
    for (const auto& e : fs::directory_iterator(backups_dir(), ec)) {
        const std::string name = e.path().filename().string();
        const auto digit = [&](std::size_t i) { return name[i] >= '0' && name[i] <= '9'; };
        if (name.size() >= kStampLength && digit(0) && digit(3) && name[4] == '-' && digit(9)) copies.push_back(e.path());
    }
    std::ranges::sort(copies);
    const auto body = [](const fs::path& copy) {
        std::vector<u8> data;
        const auto file = CardFolder(copy).read_file(SaveKind::System, kSlot, kFileData);
        if (file) unpack_data_file(*file, kSaveStateSize, &data);
        return data;
    };
    if (!copies.empty() && body(copies.back()) == there) return true;

    const std::string stamp = time_stamp();
    fs::path copy = backups_dir() / stamp;
    for (int n = 2; fs::exists(copy, ec); ++n) copy = backups_dir() / (stamp + "_" + std::to_string(n));
    const auto file = [&](int which) { return card_.read_file(SaveKind::System, kSlot, which).value_or(std::vector<u8>{}); };
    if (!CardFolder(copy).write_save(SaveKind::System, kSlot, file(kFileData), file(kFileIcon0), file(kFileIconSys), error)) return false;
    for (std::size_t i = 0; copies.size() + 1 > kBackups + i; ++i) fs::remove_all(copies[i], ec);
    return true;
}

LoadStatus SystemDataStore::load(SystemConfig& config)
{
    std::vector<u8> data;
    const LoadStatus st = read(&data);
    if (st == LoadStatus::Ok) apply(std::move(data), config);
    return st;
}

} // namespace txrd2r
