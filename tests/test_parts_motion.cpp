// The parts screens' slides and help pages (docs/specs/frontend.md §24.6, §24.7), with the game's own screens.
#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/iso9660.hpp"
#include "formats/anim.hpp"
#include "formats/text.hpp"
#include "game/parts_motion.hpp"
#include "vfs/vfs.hpp"

#include <string>
#include <vector>

using namespace txrd2r;

TXRD2R_DISC_TEST(lists_slide_by_a_row)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    const Vfs vfs(*archive);
    const auto file = vfs.load(kAnimBankEntry, &error);
    REQUIRE(file);
    const auto anims = AnimBank::decode(*file, &error);
    REQUIRE(anims);
    auto list = ScreenView::load(vfs, 19495, &error);
    REQUIRE(list);

    constexpr i32 kTexts = 60, kY = 3;
    const auto y = [&] { return list->property(list->item_by_id(kTexts), kY); };
    const auto rows = [](const RowSlide& s, int top) {
        std::vector<int> out;
        for (int r = 0; r < 6; ++r) out.push_back(s.entry(top, r, 5));
        return out;
    };
    const float rest = y();
    RowSlide slide;
    CHECK(rows(slide, 2) == (std::vector{2, 3, 4, 5, 6, -1}));

    slide.start(*list, anims->get(502), 1); // from rows 1 to 5 down to 2 to 6
    slide.advance();
    CHECK(rows(slide, 2) == (std::vector{1, 2, 3, 4, 5, 6}));
    CHECK(y() == rest && slide.behind() == 1.0f);
    for (int i = 0; i < 5; ++i) slide.advance();
    CHECK(slide.active() && y() == rest - 32);
    slide.advance();
    CHECK(!slide.active() && y() == rest && slide.behind() == 0.0f);

    slide.start(*list, anims->get(503), -1); // and up again
    for (int i = 0; i < 3; ++i) slide.advance();
    CHECK(rows(slide, 1) == (std::vector{2, 3, 4, 5, 6, 1}));
    CHECK(y() > rest);
    slide.stop();
    CHECK(!slide.active() && y() == rest);
}

TXRD2R_DISC_TEST(help_turns_its_pages_and_closes)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    const Vfs vfs(*archive);
    const auto file = vfs.load(kAnimBankEntry, &error);
    REQUIRE(file);
    const auto anims = AnimBank::decode(*file, &error);
    REQUIRE(anims);
    const auto bank = TextBank::load(vfs, &error);
    REQUIRE(bank);
    PartsHelp help;
    REQUIRE(help.load(vfs, &error));

    const auto wait = [&] {
        for (int i = 0; i < 60; ++i) help.advance();
    };
    for (const auto topic : {PartsHelp::Topic::Engine, PartsHelp::Topic::Turbo}) {
        help.open(topic, *anims);
        help.handle(MenuCode::Confirm); // too early
        wait();
        for (int page = 0; page < PartsHelp::pages(topic); ++page) {
            CHECK(help.shown() && help.page() == page);
            CHECK(!bank->string(PartsHelp::first_line(topic, page)).empty());
            help.fill(*bank);
            help.handle(MenuCode::Back); // is no way out
            wait();
            CHECK(help.shown() && help.page() == page);
            help.handle(MenuCode::Confirm);
            wait();
        }
        CHECK(!help.shown());
    }
}
