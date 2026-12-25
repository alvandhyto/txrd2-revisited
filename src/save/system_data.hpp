// LOAD / SAVE SYSTEM DATA: the SYS save (docs/formats/memcard.md §4-7) between the save state and an emulated card.
//
// Saving writes the whole save state with the current settings stored into it, exactly as the PS2 does; loading
// checks the data file the way the game does (§5.2) and takes the settings back out of it.
#pragma once

#include "save/memcard.hpp"
#include "save/save_state.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class ExeImage;

class SystemDataStore {
public:
    // `icon` is icon.00 (archive entry 0, memcard.md §7; empty if it couldn't be read). `exe` is the player's
    // executable when it is a release whose icon.sys tables are known (NTSC-U), else null.
    SystemDataStore(memcard::CardFolder card, std::vector<u8> icon, const ExeImage* exe);

    const memcard::CardFolder& card() const { return card_; }
    SaveState& state() { return state_; }

    bool has_save() const { return card_.has_save(memcard::SaveKind::System, kSlot); }
    // memcard.md §5, frontend.md §8.2 (0x3400B0): 1 no folder, 3 broken (a file missing or of the wrong size), 4 a save.
    int slot_state() const;
    // Whether a save could be written (the icon can be read): 0x33FBD0 failing gives "not enough space".
    bool can_save() const;
    // The read and the checks of a load, without applying it (memcard.md §5.2).
    memcard::LoadStatus read(std::vector<u8>* data) const;
    // Applies data that read() accepted.
    void apply(std::vector<u8> data, SystemConfig& config);
    bool save(const SystemConfig& config, std::string* error);
    // On success the save state is replaced and `config` gets its settings.
    memcard::LoadStatus load(SystemConfig& config);

    static constexpr int kSlot = 0; // SYS has one slot (§4)

    // Saving without being asked (docs/dev/APP.md "Autosave"). It only ever goes on with the save this game came from: another
    // one on the card, as after NEW GAME, is the player's to replace.
    enum class Auto : u8 {
        Nothing, // no game to save, or nothing new
        Saved,
        Waiting, // the card holds another save
        Failed,
    };
    Auto autosave(const SystemConfig& config, std::string* error);
    bool unsaved(const SystemConfig& config); // something changed since the last load or save
    bool goes_on() const { return !on_card_.empty(); } // with the save on the card
    void forget_save() { on_card_.clear(); }  // a new game began: what is on the card isn't its save

    // Copies of the save as it was before this run of the program first replaced it, or before another game did:
    // `backups/<date and time>/` beside the card, each the save's own folder. The newest kBackups stay.
    static constexpr std::size_t kBackups = 20;
    std::filesystem::path backups_dir() const { return card_.root().parent_path() / "backups"; }

private:
    bool write(std::string* error);
    bool keep_copy(std::string* error) const;

    memcard::CardFolder card_;
    std::vector<u8> icon_;
    memcard::IconSysLook look_;
    SaveState state_;
    std::vector<u8> on_card_; // the save this game goes on from, as last read or written; empty: none
    bool copied_ = false;     // a backup was made in this run
};

} // namespace txrd2r
