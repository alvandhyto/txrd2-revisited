// What CONNECTION NET keeps: the news, the posts on the boards and the letters (docs/specs/connection_net.md).
#pragma once

#include "base/bytes.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class SaveState;
class Vfs;

// The pieces of news, in the order they came.
class NewsList {
public:
    struct Item {
        int number = 0; // which piece: its text is string 4394 + number
        bool read = false;
        int minute = 0, hour = 0, day = 0, month = 0, year = 0; // when it came, by the player's clock
    };
    static constexpr int kMost = 295;

    static int count(const SaveState& save);
    static Item item(const SaveState& save, int index);
    static void mark_read(SaveState& save, int index);
    // Puts a piece on the list with the computer's time. (0x233E70)
    static void add(SaveState& save, int number);
};

// The twenty boards: everybody's, then one for each course.
class MessageBoards {
public:
    static constexpr int kBoards = 20;
    enum State : u8 { kNone = 0, kNew = 1, kRead = 2, kAnswered = 3 };

    // Entries 3105-3124: what the disc says of a post, 16 bytes each.
    struct Post {
        bool by_player = false;
        bool challenge = false;
        int thread = 0; // which thread of its board, and how deep in it; 0 begins it
        int depth = 0;
        int driver = -1; // who wrote it, if it is a driver
    };
    // A post that has come, as the lists show it.
    struct Shown {
        int index = 0; // on its board
        int day = 0;
        State state = kNew;
        Post post;
    };

    static std::optional<MessageBoards> load(const Vfs& vfs, std::string* error);

    static int posts(int board);
    static u32 at(int board, int post); // where the save keeps it
    static State state(const SaveState& save, int board, int post);
    static void mark_read(SaveState& save, int board, int post); // one that was new
    static void mark_answered(SaveState& save, int board, int post);
    static int unread(const SaveState& save, int board);

    // The latest threads first and each from its beginning. (0x341370, 0x341A48)
    std::vector<Shown> list(const SaveState& save, int board) const;

private:
    std::array<std::vector<Post>, kBoards> posts_;
};

// The two boxes of letters.
class Mailbox {
public:
    static constexpr int kBoxes = 2, kImportant = 0, kNormal = 1;
    static constexpr int kMost = 120; // in a box
    static constexpr int kSections = 3, kArguments = 3;
    enum State : u8 { kNew = 0, kRead = 1, kAccepted = 2 };
    // The first letters are the same for everybody; the last three are put together from a sponsor's driver's own parts.
    static constexpr int kLetters = 127, kFirstTeamDriver = 115, kFirstWeekly = 124;

    // Entry 3125: what the disc says of a letter, 12 bytes each.
    struct Info {
        static constexpr u8 kChallenge = 8, kToImportant = 0x40;
        u8 flags = 0;
        int driver = -1;
        std::array<int, kArguments> kinds{-1, -1, -1}; // what its text is filled in with
        bool challenge() const { return (flags & kChallenge) != 0; }
        int box() const { return (flags & kToImportant) != 0 ? kImportant : kNormal; }
    };
    struct Section {
        int part = 0; // of a weekly letter
        std::array<u32, kArguments> values{};
    };
    struct Letter {
        State state = kNew;
        u8 flags = 0; // from its Info, but a challenge can lapse
        int day = 0, id = 0;
        std::vector<Section> sections;
        bool challenge() const { return (flags & Info::kChallenge) != 0; }
    };

    static std::optional<std::vector<Info>> load(const Vfs& vfs, std::string* error);

    // The latest first.
    static std::vector<Letter> letters(const SaveState& save, int box);
    static int unread(const SaveState& save, int box);
    static bool accepted(const SaveState& save, int id); // a challenge: they are all in the first box
    static void mark_read(SaveState& save, int box, int index);
    static void accept(SaveState& save, int box, int index);
    static void remove(SaveState& save, int box, int index);
    // Writes the letter and puts it on top of its box. A full box loses its last letter that was read, or its last. (0x340C90)
    static void deliver(SaveState& save, const Info& info, int id);
    static void deliver(SaveState& save, const Info& info, int id, const std::vector<Section>& sections, int box);
    static void note(SaveState& save, int id);  // that it has come, for the list of events
    static void lapse(SaveState& save, int id); // its challenge, if it isn't there any more
    // What a text of these kinds is filled in with now. (0x233100)
    static Section section(const SaveState& save, int part, const std::array<int, kArguments>& kinds);

    // The port kept no letters before round 93. A save it began gets all those that were due, any other the challenges, once.
    // Boxes whose lists are broken are laid out anew whenever they are met; the letters of this game in them stay.
    static bool mended(const SaveState& save);
    static void mend(SaveState& save, const std::vector<Info>& infos);

private:
    static bool whole(const SaveState& save, int box); // every node once, used or free, and the count right
    static u32 record(const SaveState& save, int box, int index); // where in the save
    static std::vector<int> nodes(const SaveState& save, int box);
    static u32 value(const SaveState& save, int kind);
};

} // namespace txrd2r
