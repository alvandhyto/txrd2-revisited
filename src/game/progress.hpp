// What the Conquest opens up as it is played: drivers, courses, cars, parts, posts and mail, by the game's event list, and
// the messages of the menu's guide (docs/specs/progress.md).
#pragma once

#include "base/bytes.hpp"
#include "game/connection_net.hpp"
#include "game/used_stock.hpp"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class CarDatabase;
class SaveState;
class Vfs;
struct RaceTables;

class Progress {
public:
    static constexpr u32 kEvents = 3135, kMessages = 3136;
    static std::optional<Progress> load(const Vfs& vfs, std::string* error);

    // Gives everything that has become due. Once at a new game and once every morning. (0x238290)
    void run(SaveState& save, const CarDatabase& db, const RaceTables& tables) const;
    // What follows at once when a post of that board is answered (0x238610), and when a letter's challenge is accepted (0x233AD0):
    // only what waits for nothing but such things.
    void answered(SaveState& save, const CarDatabase& db, const RaceTables& tables, int board) const;
    void accepted(SaveState& save, const CarDatabase& db, const RaceTables& tables) const;
    // Marks the guide's messages that have become due, and puts them on the list of things to tell. (0x237E80)
    void tell(SaveState& save) const;
    // False for a save the port made before it had the event list: nobody waits anywhere yet.
    static bool begun(const SaveState& save);

    // What the menus say is waiting to be read: pieces of news (0x319810), letters (0x319360), and posts of the boards that are
    // open (0x319530).
    struct Unread {
        int news = 0, letters = 0, posts = 0;
    };
    static Unread unread(const SaveState& save);

    const std::vector<Mailbox::Info>& letters() const { return letters_; }

private:
    // `looks_at`: the kinds of conditions there are now; an event with another one isn't looked at.
    void run(SaveState& save, const CarDatabase& db, const RaceTables& tables, const std::function<bool(int)>& looks_at) const;

    std::vector<GameEvent> events_, messages_;
    std::vector<Mailbox::Info> letters_;
};

} // namespace txrd2r
