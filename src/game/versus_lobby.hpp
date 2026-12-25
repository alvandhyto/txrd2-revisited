// VS BATTLE between two machines, from the moment one of them opens a room to the moment they part: who plays, in which car, what
// is driven, and when a race starts (docs/dev/ONLINE.md). It lives in the GameContext, so it outlasts the front end's pages and
// the races.
#pragma once

#include "game/race_rules.hpp"
#include "net/peer_link.hpp"

#include <array>
#include <atomic>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class CarDatabase;
class ExeImage;
class Vfs;

// What the two race for. The first three are the original's own (docs/specs/vs_battle.md); the others are made of the kinds of race
// its Conquest has.
struct BattleMode {
    int kind;                // of the race, race_rules.md §2
    int icon;                // the picture on BATTLE MODE: 0 speed, 1 a drift, 2 a crash
    u32 name_id, help_id;    // strings of the game; 0: the words below
    const char *name, *help;
    bool asks_contact;       // whether the cars can be let through each other
};
inline constexpr int kBattleModes = 7;
const BattleMode& battle_mode(int mode);

struct VersusSettings {
    static constexpr int kCourses = 19, kLongCourses = 11;

    u8 course = 0, direction = 0; // as TestRun
    u8 weather = 0;               // likewise, a kind and not an icon
    u8 night = 0;
    u8 mode = 0;                  // battle_mode
    u8 contact = 1;               // the cars can touch

    bool operator==(const VersusSettings&) const = default;
    bool fits() const; // something the menus can choose
};

struct VersusPlayer {
    std::string name;
    std::vector<u8> record; // of the car, as in the garage; empty: none chosen
    bool automatic = true;
    u16 ready_for = 0;      // the plan the player agrees to; 0: none
    u8 loaded = 0;          // the race whose course is there
    u8 done = 0;            // the last race that is over here

    static constexpr std::size_t kMostName = 10;
    static constexpr std::size_t kRecordSize = 216;
};

// The outcome of a race, for the sheet after it. Index 0 is the host.
struct VersusOutcome {
    int winner = 3; // 1, 2 or 3 for nobody
    int reason = 0; // RaceResult
    bool broken_off = false; // the connection went, or the games no longer agreed
    BattleMode mode{};
    std::array<int, 2> time{}, score{}, life{};
};

class VersusLobby {
public:
    // The network's own version: raised whenever two builds would no longer play the same race.
    static constexpr u32 kBuild = 1;

    // What two machines have to have in common: the disc's program and its cars.
    static u32 disc_mark(const ExeImage& exe, const Vfs& vfs);

    static std::shared_ptr<VersusLobby> host(u16 port, u32 disc, std::string* error);
    // `where`: a room code, four numbers, or a machine's name, each but the code with or without a port.
    static std::shared_ptr<VersusLobby> join(const std::string& where, u32 disc, std::string* error);
    // For the tests, over any wire.
    VersusLobby(std::unique_ptr<net::Wire> wire, bool hosting, u32 disc, u64 luck);
    ~VersusLobby();

    // Once a frame, wherever the game is. ms.
    void tick(u64 now);

    bool hosting() const { return hosting_; }
    std::size_t own() const { return hosting_ ? 0 : 1; } // of the players
    const net::PeerLink& link() const { return link_; }
    net::PeerLink& link() { return link_; }
    bool looking_up() const { return search_ != nullptr; }
    bool name_unknown() const { return name_unknown_; }
    // The rooms' codes for a friend, the likeliest first; none without a network.
    const std::vector<net::Address>& addresses() const { return addresses_; }

    const VersusPlayer& player(std::size_t i) const { return players_[i]; }
    bool here(std::size_t i) const { return i == own() || (link_.connected() && met_); }
    const VersusSettings& settings() const { return settings_; }

    // What this machine's player chooses. Anything new takes back what was agreed to.
    void introduce(const std::string& name);
    void choose_car(std::vector<u8> record, bool automatic);
    void choose(const VersusSettings& s); // the host only
    bool can_be_ready() const { return here(1 - own()) && !me().record.empty() && !them().record.empty(); }
    void set_ready(bool ready);
    bool ready(std::size_t i) const { return players_[i].ready_for != 0 && players_[i].ready_for == plan_; }
    // Checks what the other's machine says about its car against the game's own figures.
    void set_database(std::shared_ptr<const CarDatabase> db) { db_ = std::move(db); }

    // A race both agreed to that hasn't been driven here yet; its number.
    std::optional<u8> race_due() const;
    void begin_race(); // it is being loaded
    // What was agreed to for it, whatever is chosen since.
    const VersusPlayer& racer(std::size_t i) const { return racers_[i]; }
    const VersusSettings& race_settings() const { return race_settings_; }
    void loaded();
    bool both_loaded() const { return race_ != 0 && players_[0].loaded == race_ && players_[1].loaded == race_; }
    u8 race() const { return race_; }
    void end_race(const VersusOutcome& outcome);
    // The other is no longer in this race.
    bool other_left_race() const { return !link_.connected() || (race_ != 0 && them().done == race_); }
    const std::optional<VersusOutcome>& outcome() const { return outcome_; }
    void forget_outcome() { outcome_.reset(); }
    std::array<int, 2> wins() const { return wins_; }

    // The race's packets carry its number.
    void send_race(ByteSpan packet);
    std::vector<net::Bytes> take_race();
    // Goes on telling the other the last of a race that has ended here.
    void keep_telling(net::Bytes last) { last_words_ = std::move(last), last_words_for_ = 180; }

    static bool record_fits(const std::vector<u8>& record, const CarDatabase* db);

private:
    struct Search { // for the address of a name, on a thread of its own that may outlast this
        std::atomic<bool> done{false};
        std::optional<u32> found;
    };
    VersusPlayer& me() { return players_[own()]; }
    const VersusPlayer& me() const { return players_[own()]; }
    const VersusPlayer& them() const { return players_[1 - own()]; }
    void tell();
    void listen_to(const net::Bytes& status);
    void start_over(); // without the other
    static u32 mark(const VersusPlayer& p); // of the car

    net::PeerLink link_;
    bool hosting_;
    std::vector<net::Address> addresses_;
    std::shared_ptr<Search> search_;
    u16 port_ = 0;
    bool name_unknown_ = false;
    std::shared_ptr<const CarDatabase> db_;

    std::array<VersusPlayer, 2> players_;
    VersusSettings settings_;
    u16 plan_ = 1; // the host's count of what it has changed, and of the guest's changes
    u8 race_ = 0, begun_ = 0; // the last race that was agreed to, and begun here
    std::array<VersusPlayer, 2> racers_;
    VersusSettings race_settings_;
    std::vector<VersusPlayer> agreed_; // the guest's cars it has been ready with: the host may start with any of the last ones
    bool met_ = false; // the other's status has come
    std::optional<VersusOutcome> outcome_;
    std::array<int, 2> wins_{};
    net::Bytes heard_, last_words_;
    int last_words_for_ = 0;
};

} // namespace txrd2r
