// CONNECTION NET (docs/specs/connection_net.md). The disc's counts and orders were checked against the game's own tables.
#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/iso9660.hpp"
#include "formats/text.hpp"
#include "game/connection_net.hpp"
#include "game/connection_text.hpp"
#include "save/save_state.hpp"
#include "vfs/vfs.hpp"

#include <string>
#include <vector>

using namespace txrd2r;

namespace {

const std::vector<Mailbox::Info> kPlain{{0, -1, {-1, -1, -1}}, {Mailbox::Info::kChallenge | Mailbox::Info::kToImportant, 12, {0, 47, -1}}};

} // namespace

TXRD2R_TEST(letters_in_their_boxes)
{
    SaveState s;
    s.start_conquest("TEST");
    CHECK(Mailbox::letters(s, 0).empty() && Mailbox::letters(s, 1).empty());
    for (int i = 0; i < 3; ++i) Mailbox::deliver(s, kPlain[0], i);
    Mailbox::deliver(s, kPlain[1], 7);
    std::vector<Mailbox::Letter> normal = Mailbox::letters(s, Mailbox::kNormal);
    REQUIRE(normal.size() == 3);
    CHECK(normal[0].id == 2 && normal[2].id == 0 && Mailbox::unread(s, Mailbox::kNormal) == 3);

    Mailbox::mark_read(s, Mailbox::kNormal, 1);
    CHECK(Mailbox::unread(s, Mailbox::kNormal) == 2);
    Mailbox::remove(s, Mailbox::kNormal, 1);
    normal = Mailbox::letters(s, Mailbox::kNormal);
    CHECK(normal.size() == 2 && normal[0].id == 2 && normal[1].id == 0);

    const std::vector<Mailbox::Letter> important = Mailbox::letters(s, Mailbox::kImportant);
    REQUIRE(important.size() == 1);
    CHECK(important[0].id == 7 && important[0].challenge() && important[0].sections.size() == 1 && !Mailbox::accepted(s, 7));
    Mailbox::accept(s, Mailbox::kImportant, 0);
    CHECK(Mailbox::accepted(s, 7) && !Mailbox::accepted(s, 6));

    // a full box: the last letter that was read makes room, without one the last
    for (int i = 0; i < Mailbox::kMost - 2; ++i) Mailbox::deliver(s, kPlain[0], 50);
    CHECK(static_cast<int>(Mailbox::letters(s, Mailbox::kNormal).size()) == Mailbox::kMost);
    Mailbox::mark_read(s, Mailbox::kNormal, Mailbox::kMost - 2); // number 2
    Mailbox::deliver(s, kPlain[0], 51);
    normal = Mailbox::letters(s, Mailbox::kNormal);
    CHECK(static_cast<int>(normal.size()) == Mailbox::kMost && normal.front().id == 51 && normal.back().id == 0);
    CHECK(normal[normal.size() - 2].id == 50);
    Mailbox::deliver(s, kPlain[0], 52);
    CHECK(Mailbox::letters(s, Mailbox::kNormal).back().id == 50);
    for (int i = 0; i < Mailbox::kMost; ++i) Mailbox::remove(s, Mailbox::kNormal, 0);
    CHECK(Mailbox::letters(s, Mailbox::kNormal).empty());
    Mailbox::deliver(s, kPlain[0], 3);
    CHECK(Mailbox::letters(s, Mailbox::kNormal).size() == 1);
}

TXRD2R_TEST(news_and_posts_in_the_save)
{
    SaveState s;
    s.start_conquest("TEST");
    CHECK(NewsList::count(s) == 0);
    NewsList::add(s, 12);
    NewsList::add(s, 4);
    REQUIRE(NewsList::count(s) == 2);
    const NewsList::Item n = NewsList::item(s, 1);
    CHECK(n.number == 4 && !n.read && n.year >= 2026 && n.month >= 1 && n.month <= 12 && n.day >= 1 && n.day <= 31);
    NewsList::mark_read(s, 1);
    CHECK(NewsList::item(s, 1).read && !NewsList::item(s, 0).read);

    // the boards follow each other without a hole, but not in the order of their courses
    std::vector<bool> used(1200, false);
    int all = 0;
    for (int b = 0; b < MessageBoards::kBoards; ++b)
        for (int p = 0; p < MessageBoards::posts(b); ++p, ++all) {
            const std::size_t at = (MessageBoards::at(b, p) - 0x6AE0) / 8;
            REQUIRE(at < used.size() && !used[at]);
            used[at] = true;
        }
    CHECK(all == 1143);
    for (int i = 0; i < all; ++i) CHECK(used[static_cast<std::size_t>(i)]);
    CHECK(MessageBoards::posts(9) == 57 && MessageBoards::posts(10) == 56 && MessageBoards::posts(18) == 21 && MessageBoards::posts(19) == 24);
}

TXRD2R_TEST(lines_of_a_letter)
{
    const std::vector<u16> t{1, kTextNewLine, 2, kTextNewLine, kTextNewLine, 3};
    CHECK(ConnectionText::lines(t) == 4);
    CHECK(ConnectionText::from_line(t, 0, 2) == (std::vector<u16>{1, kTextNewLine, 2}));
    CHECK(ConnectionText::from_line(t, 1, 9) == (std::vector<u16>{2, kTextNewLine, kTextNewLine, 3}));
    CHECK(ConnectionText::from_line(t, 3, 1) == (std::vector<u16>{3}));
}

TXRD2R_DISC_TEST(connection_net_on_the_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    const Vfs vfs(*archive);
    const auto infos = Mailbox::load(vfs, &error);
    const auto boards = MessageBoards::load(vfs, &error);
    const auto text = ConnectionText::load(vfs, &error);
    const auto bank = TextBank::load(vfs, &error);
    REQUIRE(infos && boards && text && bank);
    REQUIRE(static_cast<int>(infos->size()) == Mailbox::kLetters);
    for (const Mailbox::Info& i : *infos) CHECK(!i.challenge() || i.box() == Mailbox::kImportant);

    SaveState s;
    s.start_conquest("TEST");
    CHECK(boards->list(s, 0).empty());
    for (int b = 0; b < MessageBoards::kBoards; ++b) {
        std::vector<u8> bytes(s.bytes().begin(), s.bytes().end());
        for (int p = 0; p < MessageBoards::posts(b); ++p) {
            bytes[MessageBoards::at(b, p)] = MessageBoards::kNew;
            bytes[MessageBoards::at(b, p) + 4] = static_cast<u8>(1 + p % 200);
        }
        SaveState full = s;
        full.assign(bytes);
        const std::vector<MessageBoards::Shown> list = boards->list(full, b);
        REQUIRE(static_cast<int>(list.size()) == MessageBoards::posts(b));
        CHECK(MessageBoards::unread(full, b) == MessageBoards::posts(b));
        int day = 1000;
        for (std::size_t i = 0; i < list.size(); ++i) { // threads whole, each from its root, the latest first
            if (list[i].post.depth == 0) {
                CHECK(list[i].day <= day);
                day = list[i].day;
            } else {
                CHECK(i > 0 && list[i - 1].post.thread == list[i].post.thread && list[i - 1].post.depth <= list[i].post.depth);
            }
            CHECK(!ConnectionText::post_words(*bank, b, list[i].index).empty() && !ConnectionText::post_writer(*bank, full, b, list[i].index, list[i].post).empty());
        }
    }

    // a save that the port began before it kept letters
    std::vector<u8> bytes(s.bytes().begin(), s.bytes().end());
    for (u32 box = 0x8EA8; box < 0x8EA8 + 2 * 8140; box += 8140)
        for (u32 at = 508; at < 516; ++at) bytes[box + at] = 0x11;
    bytes[0x8E98] = 0x03; // the first two letters
    bytes[0x8EA8 + 518] = 0;
    s.assign(bytes);
    CHECK(!Mailbox::mended(s));
    Mailbox::mend(s, *infos);
    CHECK(Mailbox::mended(s) && Mailbox::letters(s, 0).size() + Mailbox::letters(s, 1).size() == 2);
    Mailbox::mend(s, *infos);
    CHECK(Mailbox::letters(s, 0).size() + Mailbox::letters(s, 1).size() == 2);
    for (int box = 0; box < Mailbox::kBoxes; ++box)
        for (const Mailbox::Letter& l : Mailbox::letters(s, box))
            CHECK(!text->letter_words(*bank, s, l, (*infos)[static_cast<std::size_t>(l.id)]).empty());
}
