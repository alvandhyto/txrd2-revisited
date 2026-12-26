// HOMEMENU's pages (docs/specs/frontend.md §2): the front-end state the pages share and the page interface.
//
// The original keeps one front-end state (pointer at 0x501498) and makes a page object for the current page from a
// factory (0x20EA90, by page number). Ours does the same with FrontEnd and FrontEndPage.
#pragma once

#include "formats/anim.hpp"
#include "game/modes.hpp"
#include "game/record_challenge.hpp"

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class HelpBar;
class SaveState;
class TextRenderer;
struct SystemConfig;

struct FrontEnd {
    int page = -1;          // +0x18: the current page
    int previous_page = -1; // +0x20: the page the current one was entered from
    u32 help_hints = 6;     // +0x7C: help-bar hint bits; the HOMEMENU set-up (0x212910) starts them at 6
    TextRenderer* text = nullptr;
    const AnimBank* anims = nullptr;
    HelpBar* help_bar = nullptr;
    SystemConfig* config = nullptr; // the option settings (frontend.md §6.2)
    const Extras* extras = nullptr; // the port's own (extras.hpp); null without
    bool metric() const { return extras && extras->metric; }
    // Page 1's request (memcard.md §4): the job, 1 load and 2 save from GAME OPTION, 0 when none.
    int system_data_job = 0;
    int return_page = -1;
    std::string player_name;  // page 0's name (PLACEHOLDER until the save state's Conquest data is modelled)
    int movie_after_page = -1; // a movie a page queued for MOVIE (boot.md §4), -1: none // +0x6C: the page to open when HOMEMENU comes back from another mode (frontend.md §8.5)
    // Page 1's stash of GAME OPTION's icon cursor and "from" page (frontend.md §6.1, §8): restored when page 22 is
    // made again coming back from page 1.
    int option_icon_stash = 0;
    int parts_library_mode = 0; // TUNE UP → page 23: 0 EQUIPMENT, 1 SCRAP PARTS, 2 TAKE OFF PARTS (frontend.md §16.3)
    int option_from_stash = -1;

    bool layout_open = false; // GAME OPTION's editor for the touch buttons is up (docs/dev/TOUCH.md)

    bool versus_joins = false; // VS BATTLE goes to a friend's room instead of opening one

    TestRun test_run; // what page 42 hands to the race

    // The car of CUSTOM FACTORY that the pages of TUNE UP work on, instead of the garage's; they go back to it then.
    std::optional<CustomCar> custom;
    int tuning_page() const; // where those pages go back to
    std::vector<u8> tuned_record(const SaveState* save) const; // empty without a car
    void set_tuned_byte(SaveState& save, u32 offset, u8 value);

    // PLAYER'S CAR (page 25) as a list to pick a garage car from (frontend.md §15.12): the page that asked, −1 for the page's
    // ordinary use, and the car's list position, both ways.
    int pick_for_page = -1, picked_car = 0;
    bool pick_custom = false; // from the cars of CUSTOM FACTORY
    // The TUNED CAR DEALER's car while TEST RUN or that list is open: its drive layout and dealer colour (§22.6).
    int tuned_layout = 0, tuned_colour = 0;
    // The same for the USED CAR DEALER (§13.7): its used car, and whether the list was opened for SELL CAR.
    int used_car = 0;
    bool used_selling = false;

    // What page 4 is asked to show (docs/specs/course_data.md §2.3), and where its caller stood.
    struct CourseVisit {
        int course = 0, from = 0, to = 0; // the run, from place to place
        bool corners = false;             // it is about drifts
        int posts = -1;                   // the gymkhana's way instead, 0-9
        int number = 0, trial_kind = 0;   // which of its list, for pages 2 and 43
    };
    CourseVisit course_visit;
    int rival_asked = 0; // +0x13A8: whom the BBS asks RIVAL INFO about
    // The post the BBS goes back to from there.
    struct BoardVisit {
        int kind = 0, course_top = 0, course_row = 0, top = 0, row = 0;
    };
    BoardVisit board_visit;
    // Where TIE-UP SPONSOR was opened from, the hub or the parking areas (0x31DFB0): it goes back there, and page 4 is no such place.
    int sponsors_from = -1;

    RecordChoice record;        // what RECORD CHALLENGE's pages choose between them
    int record_category = 0; // of the cars its car page is to offer
    int record_line = 0;     // of its two lines RP EXCHANGE and CUSTOM FACTORY were opened from

    // Which row of DRESS UP SHOP's menu page 6 was opened from (+0x464).
    int colour_row = 0;

    // A page change asked for by the current page (0x20C5C0); carried out by HOMEMENU after the frame.
    int requested_page = -1;
    bool requested_timer = false;
    void request_page(int p, bool timer)
    {
        requested_page = p;
        requested_timer = timer;
    }
    const Anim* anim(u32 n) const { return anims ? anims->get(n) : nullptr; }
};

class FrontEndPage {
public:
    virtual ~FrontEndPage() = default;
    virtual void enter(GameContext& ctx, FrontEnd& fe) = 0;
    virtual void tick(GameContext& ctx, FrontEnd& fe) = 0;
    virtual void draw(GameContext& ctx, FrontEnd& fe) = 0;
    // False while the save is between two steps of one thing, such as a car that is in the garage and not paid for yet.
    virtual bool settled() const { return true; }
    // The state it is in, by the game's numbers, for the pages whose music goes by it (menu_music.hpp).
    virtual int state_number() const { return 0; }
};

inline constexpr int kMainMenuPage = 15;
inline constexpr int kOptionPage = 22;
inline constexpr int kSystemDataPage = 1; // memory card load / save (memcard.md §4)
// 0x20B2E0 (frontend.md §8.5): asking for these pages leaves HOMEMENU for another mode.
inline constexpr int kCarRunPage = 52, kMoviePage = 53, kHomeMenuAgainPage = 54;

std::unique_ptr<FrontEndPage> make_main_menu_page();
std::unique_ptr<FrontEndPage> make_option_page();
std::unique_ptr<FrontEndPage> make_system_data_page();
std::unique_ptr<FrontEndPage> make_name_entry_page();
std::unique_ptr<FrontEndPage> make_conquest_hub_page();
std::unique_ptr<FrontEndPage> make_night_hub_page();
inline constexpr int kConquestHubPage = 12, kNightHubPage = 13;
std::unique_ptr<FrontEndPage> make_shop_page();
inline constexpr int kGaragePage = 10;
std::unique_ptr<FrontEndPage> make_garage_page();
inline constexpr int kPlayerCarPage = 25;
std::unique_ptr<FrontEndPage> make_player_car_page();
inline constexpr int kTuneUpPage = 44;
std::unique_ptr<FrontEndPage> make_tune_up_page();
inline constexpr int kPartsLibraryPage = 23;
std::unique_ptr<FrontEndPage> make_parts_library_page();
inline constexpr int kPartsShopPage = 24;
std::unique_ptr<FrontEndPage> make_parts_shop_page();
inline constexpr int kNumberPlatePage = 21;
std::unique_ptr<FrontEndPage> make_number_plate_page();
inline constexpr int kSettingsPage = 38;
std::unique_ptr<FrontEndPage> make_settings_page();
inline constexpr int kRomSettingsPage = 37;
std::unique_ptr<FrontEndPage> make_rom_settings_page();
inline constexpr int kRecordPage = 30, kRecordCarPage = 28, kRecordCoursePage = 29, kRecordExchangePage = 32, kRecordFactoryPage = 31; // RECORD CHALLENGE and its car and course
std::unique_ptr<FrontEndPage> make_record_challenge_page();
std::unique_ptr<FrontEndPage> make_record_car_page();
std::unique_ptr<FrontEndPage> make_record_course_page();
std::unique_ptr<FrontEndPage> make_record_exchange_page();
std::unique_ptr<FrontEndPage> make_record_factory_page();
inline constexpr int kTunedCarDealerPage = 45;
std::unique_ptr<FrontEndPage> make_tuned_car_dealer_page();
inline constexpr int kTestRunPage = 42;
inline constexpr int kGoPassPage = 11;
std::unique_ptr<FrontEndPage> make_go_pass_page();
inline constexpr int kRaceEntryPage = 2;
std::unique_ptr<FrontEndPage> make_race_entry_page();
inline constexpr int kPracticePage = 26;
std::unique_ptr<FrontEndPage> make_practice_page();
inline constexpr int kCourseDataPage = 4;
std::unique_ptr<FrontEndPage> make_course_data_page();
inline constexpr int kParkingPage = 9;
std::unique_ptr<FrontEndPage> make_parking_page();
inline constexpr int kSponsorPage = 43;
std::unique_ptr<FrontEndPage> make_sponsor_page();
inline constexpr int kMysteriousShopPage = 16;
std::unique_ptr<FrontEndPage> make_mysterious_shop_page();
inline constexpr int kDollPage = 5;
std::unique_ptr<FrontEndPage> make_doll_page();
inline constexpr int kRivalInfoPage = 36;
std::unique_ptr<FrontEndPage> make_rival_info_page();
// CONNECTION NET: its menu, INFORMATION, the BBS and MAIL
inline constexpr int kConnectionPage = 3, kNewsPage = 18, kBoardsPage = 17, kMailPage = 19;
std::unique_ptr<FrontEndPage> make_connection_page();
std::unique_ptr<FrontEndPage> make_news_page();
std::unique_ptr<FrontEndPage> make_boards_page();
std::unique_ptr<FrontEndPage> make_mail_page();
std::unique_ptr<FrontEndPage> make_test_run_page();
inline constexpr int kPlayerStatsPage = 41, kSponsorInfoPage = 40, kPrizeInfoPage = 27;
std::unique_ptr<FrontEndPage> make_player_stats_page();
std::unique_ptr<FrontEndPage> make_sponsor_info_page();
std::unique_ptr<FrontEndPage> make_prize_info_page();
// DRESS UP SHOP (docs/specs/dress_up_shop.md), its STICKER TUNE for the sponsors' stickers and its BODY COLOR CHANGE
inline constexpr int kDressUpPage = 8, kSponsorStickersPage = 7, kBodyColourPage = 6;
std::unique_ptr<FrontEndPage> make_dress_up_page();
std::unique_ptr<FrontEndPage> make_sponsor_stickers_page();
std::unique_ptr<FrontEndPage> make_body_colour_page();
inline constexpr int kShopPage = 39;
std::unique_ptr<FrontEndPage> make_car_dealer_page();
inline constexpr int kNewCarDealerPage = 20;
std::unique_ptr<FrontEndPage> make_used_car_dealer_page();
inline constexpr int kUsedCarDealerPage = 46;
std::unique_ptr<FrontEndPage> make_versus_page();
inline constexpr int kVersusPage = 47;
inline constexpr int kNameEntryPage = 0;

} // namespace txrd2r
