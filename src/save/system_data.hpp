// LOAD / SAVE SYSTEM DATA: the SYS save (docs/formats/memcard.md §4-7) between the save state and an emulated card.
//
// Saving writes the whole save state with the current settings stored into it, exactly as the PS2 does; loading
// checks the data file the way the game does (§5.2) and takes the settings back out of it.
#pragma once

#include "save/memcard.hpp"
#include "save/save_state.hpp"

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

private:
    memcard::CardFolder card_;
    std::vector<u8> icon_;
    memcard::IconSysLook look_;
    SaveState state_;
};

} // namespace txrd2r
