// Memory card saves (docs/formats/memcard.md) and the save state's settings. Unit tests, plus disc tests that build
// a SYS save's icon.sys from the player's executable. No game bytes are stored here.

#include "test.hpp"

#include "base/checksum.hpp"
#include "base/file.hpp"
#include "disc/disc_id.hpp"
#include "disc/exe_image.hpp"
#include "disc/iso9660.hpp"
#include "save/autosave.hpp"
#include "save/memcard.hpp"
#include "save/ps2_card_image.hpp"
#include "save/save_state.hpp"
#include "save/system_data.hpp"
#include "save/system_data_job.hpp"
#include "formats/text.hpp"

#include <cstdio>
#include <cstring>
#include <filesystem>

#if !defined(_WIN32)
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

using namespace txrd2r;
using namespace txrd2r::memcard;

TXRD2R_TEST(crc16_ccitt_false)
{
    // The standard check value of CRC-16/CCITT-FALSE.
    const char* s = "123456789";
    CHECK(crc16_ccitt(ByteSpan(reinterpret_cast<const u8*>(s), 9)) == 0x29B1);
    CHECK(crc16_ccitt(ByteSpan()) == 0xFFFF);
}

TXRD2R_TEST(memcard_names)
{
    CHECK(entry_name(SaveKind::System, 0, kFolder) == "BASLUS-21394-SYS.00");
    CHECK(entry_name(SaveKind::System, -1, kFolder) == "BASLUS-21394-SYS");
    CHECK(entry_name(SaveKind::System, 0, kFileData) == "BASLUS-21394-SYS.00");
    CHECK(entry_name(SaveKind::ReplayTa, 12, kFileData) == "BASLUS-21394-RTA.12");
    CHECK(entry_name(SaveKind::ReplayTa, 12, 5) == "BASLUS-21394-RTA.12.01");
    CHECK(entry_name(SaveKind::Conquest, 3, kFileIconSys) == "icon.sys");
    CHECK(entry_name(SaveKind::Conquest, 3, kFileIcon0) == "icon.00");
    CHECK(kind_info(SaveKind::System).slots == 1);
}

TXRD2R_TEST(memcard_data_file)
{
    std::vector<u8> data(1000);
    for (std::size_t i = 0; i < data.size(); ++i) data[i] = static_cast<u8>(i * 7);
    const auto file = pack_data_file(data, 0);
    CHECK(file.size() == 0x10 + 1000);
    CHECK(file[0] == 0 && file[4] == 0xFF && file[5] == 0xFF && file[6] == 0);
    CHECK((file[8] | file[9] << 8) == 1000);
    const u16 crc = crc16_ccitt(data);
    CHECK(file[0xC] == (crc & 0xFF) && file[0xD] == (crc >> 8) && file[0xE] == 0);

    std::vector<u8> back;
    CHECK(unpack_data_file(file, 1000, &back) == LoadStatus::Ok);
    CHECK(back == data);
    CHECK(unpack_data_file(file, 999, nullptr) == LoadStatus::WrongSize);
    auto damaged = file;
    damaged[0x40] ^= 1;
    CHECK(unpack_data_file(damaged, 1000, nullptr) == LoadStatus::BadChecksum);
    auto longer = file;
    longer.push_back(0);
    CHECK(unpack_data_file(longer, 1000, nullptr) == LoadStatus::WrongSize);

    const auto with_summary = pack_data_file(data, 16);
    const u16 sc = crc16_ccitt(ByteSpan(data.data(), 16));
    CHECK(with_summary[0] == 16 && with_summary[4] == (sc & 0xFF) && with_summary[5] == (sc >> 8));
}

TXRD2R_TEST(memcard_icon_sys_layout)
{
    IconSysLook look = fallback_icon_sys_look(SaveKind::ReplayCq);
    // A title ending in two full-width zeros, like the replay kinds'.
    look.title = {0x82, 0x60, 0x81, 0x44, 0x82, 0x4F, 0x82, 0x4F};
    const auto s = build_icon_sys(look, SaveKind::ReplayCq, 11);
    CHECK(s.size() == kIconSysSize);
    CHECK(std::memcmp(s.data(), "PS2D", 4) == 0);
    CHECK(s[0x0C] == 0x60);
    CHECK(s[0xC0 + 5] == 0x4F + 1 && s[0xC0 + 7] == 0x4F + 2); // slot 11 shows as 12
    CHECK(std::memcmp(s.data() + 0x104, "icon.00", 8) == 0);
    CHECK(std::memcmp(s.data() + 0x184, "icon.00", 8) == 0);
    const auto sys = build_icon_sys(look, SaveKind::System, 0); // one slot: title unchanged
    CHECK(sys[0xC0 + 5] == 0x4F && sys[0xC0 + 7] == 0x4F);
}

TXRD2R_TEST(memcard_card_folder_round_trip)
{
    const auto root = std::filesystem::temp_directory_path() / "txrd2r_test_card";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    CardFolder card(root);
    CHECK(!card.has_save(SaveKind::System, 0));
    const std::vector<u8> data(64, 0x5A), icon(32, 1);
    const auto file = pack_data_file(data, 0);
    const auto sys = build_icon_sys(fallback_icon_sys_look(SaveKind::System), SaveKind::System, 0);
    std::string error;
    CHECK(card.write_save(SaveKind::System, 0, file, icon, sys, &error));
    CHECK(card.has_save(SaveKind::System, 0));
    CHECK(std::filesystem::is_regular_file(root / "BASLUS-21394-SYS.00" / "icon.sys"));
    CHECK(std::filesystem::is_regular_file(root / "BASLUS-21394-SYS.00" / "icon.00"));
    const auto back = card.read_file(SaveKind::System, 0, kFileData);
    CHECK(back && *back == file);
    std::filesystem::remove_all(root, ec);
}

TXRD2R_TEST(memcard_default_cards_dir)
{
    namespace fs = std::filesystem;
    const fs::path base = fs::temp_directory_path() / "txrd2r_cards_test";
    fs::remove_all(base);
    const fs::path disc = base / "games" / "game.iso", here = base / "elsewhere";
    fs::create_directories(disc.parent_path());
    fs::create_directories(here);
    const fs::path beside = disc.parent_path() / "memcards";
    const std::vector<u8> file(4);
    const auto save_in = [&](const fs::path& cards) {
        std::string error;
        CHECK(CardFolder(cards / "card1").write_save(SaveKind::System, 0, file, file, file, &error));
    };
    // nothing yet: beside the disc, from any folder and with the disc given either way
    CHECK(default_cards_dir(disc, here) == beside);
    CHECK(fs::equivalent(default_cards_dir("../games/game.iso", here), beside));
    CHECK(default_cards_dir("game.iso", disc.parent_path()) == beside);
    // an older build's save in the current folder counts until there is one beside the disc
    save_in(here / "memcards");
    CHECK(default_cards_dir(disc, here) == here / "memcards");
    save_in(beside);
    CHECK(default_cards_dir(disc, here) == beside);
    fs::remove_all(base);
}

TXRD2R_TEST(save_state_keeps_settings_and_other_bytes)
{
    SaveState st;
    CHECK(st.bytes().size() == 0x21E28);
    std::vector<u8> foreign(kSaveStateSize);
    for (std::size_t i = 0; i < foreign.size(); ++i) foreign[i] = static_cast<u8>(i);
    CHECK(st.assign(foreign));
    CHECK(!st.assign(std::vector<u8>(5)));

    SystemConfig c;
    c.game_switches[0] = 0; // VIBRATION off, +0x24
    c.game_switches[8] = 0; // MT, +0x00
    c.ca_sign = 2;
    c.view_point = 4;
    c.bgm_volume = 3;
    c.se_volume = 9;
    c.window = 1;
    c.players[1].maps[2][5] = kNoButton;
    c.players[0].stick_accel = 1;
    st.store_config(c);

    const auto& b = st.bytes();
    const u32 base = kSystemConfigOffset;
    CHECK(b[base + 0x24] == 0 && b[base + 0x18] == 1 && b[base + 0x00] == 0);
    CHECK(b[base + 0x2C] == 3 && b[base + 0x2D] == 9 && b[base + 0x30] == 1);
    CHECK(b[base + 0x8C + 0x34 + 5] == kNoButton);
    CHECK(b[base + 0x34 + 0x54] == 1);
    CHECK(b[base + 0x09] == static_cast<u8>(base + 0x09)); // a byte between fields is left alone
    CHECK(b[0x100] == 0x00 && b[0x101] == 0x01);           // and so is the rest of the state

    const SystemConfig back = st.load_config();
    CHECK(back.game_switches == c.game_switches);
    CHECK(back.ca_sign == 2 && back.view_point == 4 && back.bgm_volume == 3 && back.se_volume == 9);
    CHECK(back.window == 1 && back.players[1].maps[2][5] == kNoButton && back.players[0].stick_accel == 1);
    CHECK(back.players[0].maps[0] == c.players[0].maps[0]);
}

TXRD2R_DISC_TEST(system_icon_sys_from_executable)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    CHECK(iso != nullptr);
    if (!iso) return;
    const auto disc = identify_disc(*iso, &error);
    CHECK(disc && disc->release && std::strcmp(disc->release->id, "us") == 0);
    if (!disc) return;
    const auto exe = ExeImage::load(*iso, *disc, &error);
    CHECK(exe.has_value());
    if (!exe) return;
    const auto look = read_icon_sys_look(*exe, SaveKind::System);
    CHECK(look.has_value());
    if (!look) return;
    // Two lines of full-width Shift-JIS; the second starts after five characters (memcard.md §6).
    CHECK(look->line_break == 10);
    CHECK(look->title.size() > 10 && look->title.size() % 2 == 0 && look->title[0] == 0x82);
    for (SaveKind k : {SaveKind::ReplayCq, SaveKind::ReplayTa, SaveKind::ReplayCa}) {
        const auto l = read_icon_sys_look(*exe, k);
        CHECK(l && l->title.size() >= 4 && l->title[l->title.size() - 1] == 0x4F && l->title[l->title.size() - 3] == 0x4F);
    }
}

namespace {

using Buttons = SystemDataJob::Buttons;

std::filesystem::path fresh_card(const char* name)
{
    const auto root = std::filesystem::temp_directory_path() / name;
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    return root;
}

// Runs the job until it waits for an answer (or finishes), at most `limit` frames; returns the frames taken.
int run_until_waiting(SystemDataJob& job, int limit = 400)
{
    for (int i = 0; i < limit; ++i) {
        const auto k = SystemDataJob::kind_of(job.status());
        if (k == SystemDataJob::Kind::Question || k == SystemDataJob::Kind::Message || job.status() == SystemDataJob::kDone)
            return i;
        job.step({});
    }
    return limit;
}

void press(SystemDataJob& job, Buttons b) { job.step(b); }
const Buttons kConfirm{false, false, true, false};
const Buttons kNext{false, true, false, false};

} // namespace

TXRD2R_TEST(system_data_job_texts)
{
    CHECK(SystemDataJob::kind_of(13) == SystemDataJob::Kind::Question);
    CHECK(SystemDataJob::kind_of(19) == SystemDataJob::Kind::Message);
    CHECK(SystemDataJob::kind_of(23) == SystemDataJob::Kind::Progress);
    CHECK(SystemDataJob::message_of(13, SystemDataJob::Job::Load) == 1050);
    CHECK(SystemDataJob::message_of(4, SystemDataJob::Job::Save) == 1042);
    CHECK(SystemDataJob::message_of(23, SystemDataJob::Job::Save) == 1061);
    const std::vector<u16> name{1, 2};
    const auto a = SystemDataJob::message_args(1053, name, 1);
    CHECK(a.size() == 2 && !a[0].is_number && a[1].is_number && a[1].number == 1);
    const auto f = format_text({0x10, 0xFFFB, 0x11, 0xFFFA}, a);
    CHECK((f == std::vector<u16>{0x10, 1, 2, 0x11, ascii_to_glyphs("1")[0]}));
}

TXRD2R_TEST(system_data_job_save_then_load)
{
    const auto root = fresh_card("txrd2r_test_job");
    SystemDataStore store(CardFolder(root), std::vector<u8>(100, 7), nullptr);
    SystemConfig config;
    config.bgm_volume = 4;

    // Load with nothing on the card: "not found", then OK closes the page.
    {
        SystemDataJob job(store, config, SystemDataJob::Job::Load);
        run_until_waiting(job);
        CHECK(job.status() == SystemDataJob::kNotFound);
        press(job, kConfirm);
        CHECK(job.status() == SystemDataJob::kClose);
        job.step({});
        CHECK(job.status() == SystemDataJob::kDone);
    }
    // Save: the question starts on NO; NO closes without writing.
    {
        SystemDataJob job(store, config, SystemDataJob::Job::Save);
        run_until_waiting(job);
        CHECK(job.status() == SystemDataJob::kSaveAsk && job.answer() == 0);
        press(job, kConfirm);
        CHECK(job.status() == SystemDataJob::kClose);
        CHECK(!store.has_save());
    }
    // Save with YES: SAVING for a while, then "finished saving".
    {
        SystemDataJob job(store, config, SystemDataJob::Job::Save);
        run_until_waiting(job);
        press(job, kNext);
        CHECK(job.answer() == 1);
        press(job, kConfirm);
        CHECK(job.status() == SystemDataJob::kSaving);
        const int frames = run_until_waiting(job);
        CHECK(frames >= 30);
        CHECK(job.status() == SystemDataJob::kSaved && job.succeeded());
        CHECK(store.has_save() && store.slot_state() == 4);
    }
    // Saving again asks to overwrite.
    {
        SystemDataJob job(store, config, SystemDataJob::Job::Save);
        run_until_waiting(job);
        CHECK(job.status() == SystemDataJob::kOverwriteAsk);
    }
    // Load with YES brings the settings back.
    {
        SystemConfig other;
        SystemDataJob job(store, other, SystemDataJob::Job::Load);
        run_until_waiting(job);
        CHECK(job.status() == SystemDataJob::kLoadAsk);
        press(job, kNext);
        press(job, kConfirm);
        run_until_waiting(job);
        CHECK(job.status() == SystemDataJob::kLoaded && other.bgm_volume == 4);
    }
    // A damaged data file fails the load's checks.
    {
        const auto path = store.card().file_path(SaveKind::System, 0, kFileData);
        auto bytes = *store.card().read_file(SaveKind::System, 0, kFileData);
        bytes[0x40] ^= 0xFF;
        std::filesystem::remove(path);
        CHECK(store.card().write_save(SaveKind::System, 0, bytes,
                                      *store.card().read_file(SaveKind::System, 0, kFileIcon0),
                                      *store.card().read_file(SaveKind::System, 0, kFileIconSys), nullptr));
        SystemConfig other;
        SystemDataJob job(store, other, SystemDataJob::Job::Load);
        run_until_waiting(job);
        press(job, kNext);
        press(job, kConfirm);
        run_until_waiting(job);
        CHECK(job.status() == SystemDataJob::kLoadCorrupt && other.bgm_volume == 15);
    }
    // A missing icon makes the save broken: load says corrupt, save offers to overwrite it.
    {
        std::filesystem::remove(store.card().file_path(SaveKind::System, 0, kFileIcon0));
        SystemDataJob load(store, config, SystemDataJob::Job::Load);
        run_until_waiting(load);
        CHECK(load.status() == SystemDataJob::kCorrupt);
        SystemDataJob save(store, config, SystemDataJob::Job::Save);
        run_until_waiting(save);
        CHECK(save.status() == SystemDataJob::kCorruptOverwriteAsk);
    }
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
}

TXRD2R_TEST(system_data_job_checking_is_held)
{
    const auto root = fresh_card("txrd2r_test_job2");
    SystemDataStore store(CardFolder(root), std::vector<u8>(10, 1), nullptr);
    SystemConfig config;
    SystemDataJob job(store, config, SystemDataJob::Job::Save);
    int shown_checking = 0;
    for (int i = 0; i < 100; ++i) {
        job.step({});
        if (job.shown() == SystemDataJob::kCheckCard) ++shown_checking;
    }
    // frontend.md §8.3: "Checking" is queued with 60 frames and counts down in the frame it is queued: 59 frames on
    // screen, although the job is past it at once.
    CHECK(shown_checking == 59);
    CHECK(job.status() == SystemDataJob::kSaveAsk && job.shown() == SystemDataJob::kSaveAsk);
}

// frontend.md §8.5: the autoload at boot (job 0).
TXRD2R_TEST(system_data_job_autoload)
{
    using Job = SystemDataJob::Job;
    const auto root = fresh_card("txrd2r_test_autoload");
    SystemDataStore store(CardFolder(root), std::vector<u8>(100, 7), nullptr);

    // Nothing on the card, but a save could be written: the game starts at once, nothing asked.
    {
        SystemConfig config;
        SystemDataJob job(store, config, Job::Autoload, true);
        bool asked = false;
        for (int i = 0; i < 100 && job.status() != SystemDataJob::kDone; ++i) {
            job.step({});
            asked |= SystemDataJob::kind_of(job.status()) == SystemDataJob::Kind::Question &&
                     job.status() != SystemDataJob::kClose;
        }
        CHECK(job.status() == SystemDataJob::kDone && !asked && !job.succeeded());
    }
    // A save on the card: LOADING, then at boot "finished loading" goes on without OK, with the settings in place.
    {
        SystemConfig saved;
        saved.bgm_volume = 3;
        std::string error;
        CHECK(store.save(saved, &error));
        SystemConfig config;
        SystemDataJob job(store, config, Job::Autoload, true);
        bool loading = false;
        for (int i = 0; i < 200 && job.status() != SystemDataJob::kDone; ++i) {
            job.step({});
            loading |= job.status() == SystemDataJob::kLoading;
        }
        CHECK(loading && job.status() == SystemDataJob::kDone && job.succeeded() && config.bgm_volume == 3);
    }
    // Not at boot, "finished loading" waits for OK like job 1.
    {
        SystemConfig config;
        SystemDataJob job(store, config, Job::Autoload, false);
        run_until_waiting(job);
        CHECK(job.status() == SystemDataJob::kLoaded);
        job.step({});
        CHECK(job.status() == SystemDataJob::kLoaded);
        press(job, kConfirm);
        CHECK(job.status() == SystemDataJob::kClose);
    }
    // A data file that fails its checks: "corrupt, start without autoloading?", starting on NO; NO gives 3.
    {
        auto bytes = *store.card().read_file(SaveKind::System, 0, kFileData);
        bytes[0x40] ^= 0xFF;
        std::filesystem::remove(store.card().file_path(SaveKind::System, 0, kFileData));
        CHECK(store.card().write_save(SaveKind::System, 0, bytes,
                                      *store.card().read_file(SaveKind::System, 0, kFileIcon0),
                                      *store.card().read_file(SaveKind::System, 0, kFileIconSys), nullptr));
        SystemConfig config;
        SystemDataJob job(store, config, Job::Autoload, true);
        run_until_waiting(job);
        CHECK(job.status() == SystemDataJob::kStartCorrupt && job.answer() == 0 && config.bgm_volume == 15);
        CHECK(SystemDataJob::message_of(job.status(), Job::Autoload) == 1071);
        press(job, kConfirm);
        CHECK(job.status() == SystemDataJob::kCancelled);
    }
    // A broken save (icon missing): the same question before any load; YES starts the game.
    {
        std::filesystem::remove(store.card().file_path(SaveKind::System, 0, kFileIcon0));
        SystemConfig config;
        SystemDataJob job(store, config, Job::Autoload, true);
        run_until_waiting(job);
        CHECK(job.status() == SystemDataJob::kStartCorrupt);
        press(job, kNext);
        press(job, kConfirm);
        CHECK(job.status() == SystemDataJob::kClose);
    }
    // With no way to write a save, YES to "corrupt" is followed by "not enough space, start anyway?".
    {
        SystemDataStore no_icon(CardFolder(root), {}, nullptr);
        SystemConfig config;
        SystemDataJob job(no_icon, config, Job::Autoload, true);
        run_until_waiting(job);
        CHECK(job.status() == SystemDataJob::kStartCorrupt);
        press(job, kNext);
        press(job, kConfirm);
        CHECK(job.status() == SystemDataJob::kStartNoSpace && job.answer() == 0);
        CHECK(SystemDataJob::message_of(job.status(), Job::Autoload) == 1070);
        press(job, kNext);
        press(job, kConfirm);
        CHECK(job.status() == SystemDataJob::kClose);
    }
    // An empty card and no way to write a save: "not enough space" straight away.
    {
        const auto empty = fresh_card("txrd2r_test_autoload_empty");
        SystemDataStore no_icon(CardFolder(empty), {}, nullptr);
        SystemConfig config;
        SystemDataJob job(no_icon, config, Job::Autoload, true);
        run_until_waiting(job);
        CHECK(job.status() == SystemDataJob::kStartNoSpace);
        std::error_code ec;
        std::filesystem::remove_all(empty, ec);
    }
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
}

TXRD2R_TEST(system_data_job_autoload_texts)
{
    const std::vector<u16> name{1, 2}, word{3};
    // 1069 / 1070: (slot, KB, name).
    const auto a = SystemDataJob::message_args(1070, name, 1, word);
    CHECK(a.size() == 3 && a[0].is_number && a[0].number == 1 && a[1].is_number && a[1].number == 170 &&
          !a[2].is_number);
    // 1071: (name, slot, the kind's word).
    const auto b = SystemDataJob::message_args(1071, name, 1, word);
    CHECK(b.size() == 3 && !b[0].is_number && b[1].number == 1 && b[2].glyphs == word);
    CHECK(SystemDataJob::message_args(1085, name, 1).size() == 1);
    CHECK(SystemDataJob::kind_of(SystemDataJob::kStartNoCard) == SystemDataJob::Kind::Question);
    CHECK(SystemDataJob::message_of(SystemDataJob::kStartCorruptNoSave, SystemDataJob::Job::Autoload) == 1085);
}

// frontend.md §9 (0x23B390): starting Conquest sets word +0 and the name at +0x0C.
TXRD2R_TEST(save_state_start_conquest)
{
    SaveState s;
    CHECK(!s.conquest_started());
    s.start_conquest("ABCDEFGHIJKL"); // longer than the field: 10 characters and the 0
    CHECK(s.conquest_started() && s.player_name() == "ABCDEFGHIJ");
    s.start_conquest("");
    CHECK(s.player_name() == "ABCDEFGHIJ"); // an empty name leaves the old one (the page never sends one)
    s.start_conquest("K_taro");
    CHECK(s.player_name() == "K_taro" && s.bytes()[SaveState::kPlayerNameOffset + 6] == 0);
}

// The list of things to tell (docs/specs/progress.md §1): a list in the save, in the order they came; a new game has the "no car
// yet" event.
TXRD2R_TEST(save_state_conquest_events)
{
    SaveState s;
    s.start_conquest("K_taro");
    CHECK(s.has_event(SaveState::kEventNoCar) && !s.message_shown(0) && !s.theater_open());
    s.add_event({SaveState::kEventMessage, 4, 2, std::nullopt});
    s.add_event({SaveState::kEventMessage, 5, 8, std::nullopt});
    const auto m = s.first_event(SaveState::kEventMessage);
    CHECK(m && m->first == 4 && m->second == 2 && !m->third && s.events().size() == 3);
    s.remove_first_event(SaveState::kEventMessage);
    CHECK(s.first_event(SaveState::kEventMessage)->first == 5);
    s.add_event({3, 0, 1, 13});
    CHECK(s.events().size() == 3 && s.events().back().third == 13);
    s.clear_events();
    CHECK(s.events().empty() && !s.has_event(SaveState::kEventNoCar));
    for (int i = 0; i < 40; ++i) s.add_event({3, i, {}, {}});
    CHECK(s.events().size() == static_cast<std::size_t>(SaveState::kEvents) && s.events().back().first == 31);
}

// frontend.md §12.2-12.3: a new game has 2,000 CP and production cars in stock; buying appends to the garage, takes
// the car out of the stock and ends the "no car yet" event.
TXRD2R_TEST(save_state_buy_first_car)
{
    SaveState s;
    s.start_conquest("K_taro");
    CHECK(s.money() == 2000 && s.garage().empty() && s.current_car() == -1);
    CHECK(!s.in_stock(1) && !s.in_stock(189)); // the event lists put the first cars on sale (§13.3)
    s.set_in_stock(1, true);
    s.spend_money(599);
    CHECK(s.buy_car(1, 0, 599, true));
    CHECK(s.money() == 1401 && s.garage() == std::vector<int>{1} && s.current_car() == 0);
    CHECK(s.in_stock(1)); // an ordinary car stays on sale
    {
        // a new car has the game's own set-up, not zeros (frontend.md §12.3a)
        const std::vector<u8> r = s.garage_record(0);
        CHECK(r[8] == 1 && r[0x40] == 0 && r[0x52] == 2 && r[0x55] == 2 && r[0x56] == 3 && r[0x57] == 7 && r[0x5C] == 0);
        CHECK(r[0x64] == 5 && r[0x65] == 5 && r[0x68] == 0 && r[0x69] == 10 && r[0x6B] == 0 && r[0x6C] == 0xFF && r[0x7B] == 0xFF);
        CHECK(r[0x7C] == 104 && r[0x7D] == 1 && r[0x80] == 0xFF && r[0xB8] == 0xFF && r[0xBC] == 0 && r[0xBD] == 10 && r[0xC2] == 10);
    }
    CHECK(!s.has_event(SaveState::kEventNoCar));
    CHECK(s.buy_car(6, 0, 1350, false) && s.garage() == (std::vector<int>{1, 6}) && s.current_car() == 0);
    s.spend_money(5000);
    CHECK(s.money() == 0);
    s.add_money(2000000000u);
    CHECK(s.money() == 999999999u);
}

// frontend.md §12.1 TRADE: a traded-in car leaves the garage (order kept, current car follows); its slot is reused.
TXRD2R_TEST(save_state_trade_in)
{
    SaveState s;
    s.start_conquest("K_taro");
    CHECK(s.buy_car(1, 0, 599, true) && s.buy_car(6, 2, 1350, false) && s.buy_car(8, 0, 1800, false));
    CHECK(s.garage_car(1).car == 6 && s.garage_car(1).colour == 2 && s.garage_car(1).paid == 1350);
    CHECK(s.remove_car(0));
    CHECK(s.garage() == (std::vector<int>{6, 8}) && s.current_car() == -1);
    CHECK(s.buy_car(30, 0, 2200, true));
    CHECK(s.garage() == (std::vector<int>{6, 8, 30}) && s.current_car() == 2);
    CHECK(s.remove_car(1) && s.garage() == (std::vector<int>{6, 30}) && s.current_car() == 1);
    CHECK(!s.remove_car(5));
}

// The used dealer's list: a car per place, in the places' order, whatever order they came in.
TXRD2R_TEST(save_state_used_stock)
{
    SaveState s;
    s.start_conquest("K_taro");
    CHECK(s.used_cars().empty() && s.used_record(0).empty());
    const auto put = [&](int place, int car) {
        std::vector<u8> r = empty_car_record();
        r.resize(SaveState::kUsedRecordBytes);
        r[8] = static_cast<u8>(car);
        r[SaveState::kUsedPlace] = static_cast<u8>(place);
        s.put_used_car(r);
    };
    for (const int place : {4, 0, 6, 2}) put(place, 10 + place);
    const auto cars = [&] {
        std::vector<int> v;
        for (const auto& u : s.used_cars()) v.push_back(u.car);
        return v;
    };
    CHECK(cars() == (std::vector<int>{10, 12, 14, 16}));
    put(2, 99); // takes over the place
    CHECK(cars() == (std::vector<int>{10, 99, 14, 16}));
    CHECK(s.take_used_car(1) && cars() == (std::vector<int>{10, 14, 16}));
    CHECK(s.take_used_car(0) && cars() == (std::vector<int>{14, 16}));
    CHECK(!s.take_used_car(9));
    put(5, 50);
    CHECK(cars() == (std::vector<int>{14, 50, 16}) && s.used_record(1)[8] == 50);
    s.clear_used_cars();
    CHECK(s.used_cars().empty());
}

// A tiny hand-built card in Sony's layout (docs/formats/ps2_card_image.md): superblock, one indirect FAT cluster, one
// FAT cluster, a root holding a folder that holds a 1,500-byte file spread over two clusters. With and without the
// 16 spare bytes after each 512-byte page.
TXRD2R_TEST(ps2_card_image_read)
{
    constexpr u32 kClusters = 64, kAlloc = 8, kCluster = 1024;
    std::vector<u8> flat(kClusters * kCluster, 0);
    auto put32 = [&](u32 at, u32 v) { for (int i = 0; i < 4; ++i) flat[at + i] = static_cast<u8>(v >> (8 * i)); };
    auto put16 = [&](u32 at, u16 v) { flat[at] = static_cast<u8>(v); flat[at + 1] = static_cast<u8>(v >> 8); };
    std::memcpy(flat.data(), "Sony PS2 Memory Card Format 1.2.0.0", 35);
    put16(0x28, 512);
    put16(0x2A, 2);
    put16(0x2C, 16);
    put32(0x30, kClusters);
    put32(0x34, kAlloc);
    put32(0x3C, 0);          // root: relative cluster 0
    put32(0x50, 1);          // indirect cluster list: cluster 1
    put32(1 * kCluster, 2);  // the indirect cluster names FAT cluster 2
    const u32 fat = 2 * kCluster;
    const u32 next[6] = {0x80000001u, 0xFFFFFFFFu, 0x80000003u, 0xFFFFFFFFu, 0x80000005u, 0xFFFFFFFFu};
    for (u32 i = 0; i < 6; ++i) put32(fat + 4 * i, next[i]);
    auto entry = [&](u32 rel, u32 index, u16 mode, u32 size, u32 first, const char* name) {
        const u32 at = (kAlloc + rel) * kCluster + index * 512;
        put16(at, mode);
        put32(at + 4, size);
        put32(at + 0x10, first);
        std::memcpy(&flat[at + 0x40], name, std::strlen(name));
    };
    entry(0, 0, 0x8427, 3, 0, ".");          // root: 3 entries over relative clusters 0-1
    entry(0, 1, 0x8427, 0, 0, "..");
    entry(1, 0, 0x8427, 3, 2, "BASLUS-21394-SYS.00");
    entry(2, 0, 0x8427, 3, 2, ".");
    entry(2, 1, 0x8427, 0, 0, "..");
    entry(3, 0, 0x8497, 1500, 4, "BASLUS-21394-SYS.00");
    for (u32 i = 0; i < 1500; ++i) flat[(kAlloc + 4) * kCluster + i] = static_cast<u8>(i * 7);
    std::vector<u8> ecc;
    for (u32 p = 0; p < kClusters * 2; ++p) {
        ecc.insert(ecc.end(), flat.begin() + p * 512, flat.begin() + (p + 1) * 512);
        ecc.insert(ecc.end(), 16, 0xFF);
    }
    for (auto* image : {&flat, &ecc}) {
        std::string error;
        auto card = Ps2CardImage::open(*image, &error);
        CHECK(card.has_value());
        if (!card) continue;
        const auto root = card->list("/", &error);
        CHECK(root && root->size() == 1 && (*root)[0].directory && (*root)[0].name == "BASLUS-21394-SYS.00");
        const auto file = card->read("/BASLUS-21394-SYS.00/BASLUS-21394-SYS.00", &error);
        CHECK(file && file->size() == 1500);
        bool same = file && file->size() == 1500;
        for (u32 i = 0; same && i < 1500; ++i) same = (*file)[i] == static_cast<u8>(i * 7);
        CHECK(same);
        CHECK(!card->read("/NOPE/x", &error));
    }
    CHECK(!Ps2CardImage::open(std::vector<u8>(4096, 0), nullptr));
}

TXRD2R_TEST(save_state_open_courses)
{
    // frontend.md §21.3: the first two courses are always open, the save's bits add the others
    SaveState s;
    CHECK(s.unlocked_courses() == 0x3u);
    std::vector<u8> bytes = s.bytes();
    bytes[SaveState::kUnlockedCourses + 1] = 0x08;
    CHECK(s.assign(bytes));
    CHECK(s.unlocked_courses() == 0x803u);
}

TXRD2R_TEST(save_state_course_selection)
{
    // frontend.md §23.3: a bit per long course whose movie has been shown; night and weather bytes
    SaveState s;
    CHECK(!s.course_shown(4));
    CHECK(!s.night());
    CHECK(s.weather() == 0);
    s.set_course_shown(4);
    CHECK(s.course_shown(4));
    CHECK(!s.course_shown(3));
    CHECK(s.bytes()[SaveState::kShownCourses] == 0x10);
}

// ---- Autosave (docs/dev/APP.md) ----

namespace {

struct AutosaveCard {
    std::filesystem::path base;
    explicit AutosaveCard(const char* name) : base(std::filesystem::temp_directory_path() / name) { std::filesystem::remove_all(base); }
    ~AutosaveCard() { std::filesystem::remove_all(base); }
    SystemDataStore store() const { return {CardFolder(base / "card1"), std::vector<u8>(64, 7), nullptr}; }
    std::vector<u8> on_card() const
    {
        std::vector<u8> data;
        store().read(&data);
        return data;
    }
    std::size_t backups() const
    {
        std::error_code ec;
        std::size_t n = 0;
        for ([[maybe_unused]] const auto& e : std::filesystem::directory_iterator(base / "backups", ec)) ++n;
        return n;
    }
    void put(const SystemDataStore& s) const // as another program would
    {
        CHECK(replace_whole_file(CardFolder(base / "card1").file_path(SaveKind::System, 0, kFileData), pack_data_file(const_cast<SystemDataStore&>(s).state().bytes(), 0), nullptr));
    }
};

using Auto = SystemDataStore::Auto;

} // namespace

TXRD2R_TEST(prizes_and_totals)
{
    std::vector<u8> bytes(kSaveStateSize, 0);
    const auto word = [&](u32 at, u32 v) {
        for (u32 i = 0; i < 4; ++i) bytes[at + i] = static_cast<u8>(v >> 8 * i);
    };
    word(SaveState::kPrizesWon, 1u << 2);
    word(SaveState::kPrizesWon + 4, 1u << 7);
    bytes[SaveState::kPrizeRecords + 24] = 1;
    word(SaveState::kPrizeRecords + 28, 5);
    word(SaveState::kPrizeRecords + 32, 40);
    word(SaveState::kPrizeRecords + 12 * 39 + 4, 220);
    word(0xC80, 0x43480000u); // 200
    word(0xC7C, 12);
    word(SaveState::kPlayTime, 216000);
    SaveState s;
    CHECK(s.assign(bytes));
    CHECK(s.prizes_won() == 2 && !s.prize(0) && !s.prize(40) && !s.prize(-1));
    CHECK(s.prize(2) && s.prize(2)->from_race && s.prize(2)->from == 5 && s.prize(2)->day == 40);
    CHECK(s.prize(39) && !s.prize(39)->from_race && s.prize(39)->from == 220);
    s.count_frame();
    CHECK(s.totals().play_frames == 216001 && s.totals().top_speed == 200.0f && s.totals().spent == 12);
    CHECK(s.garage_limit() == SaveState::kGarageSlots);
}

TXRD2R_TEST(autosave_new_player_and_next_run)
{
    const AutosaveCard card("txrd2r_autosave_new");
    SystemConfig config;
    std::string error;
    {
        SystemDataStore s = card.store();
        config.bgm_volume = 4;
        CHECK(s.autosave(config, &error) == Auto::Nothing); // no game yet
        CHECK(s.slot_state() == 1);
        s.forget_save();
        s.state().start_conquest("AKI");
        CHECK(s.autosave(config, &error) == Auto::Saved);
        CHECK(s.slot_state() == 4 && card.on_card() == s.state().bytes());
        CHECK(s.autosave(config, &error) == Auto::Nothing);
        s.state().count_frame(); // time alone is no reason
        CHECK(s.state().totals().play_frames == 1 && s.autosave(config, &error) == Auto::Nothing);
        s.state().add_money(500);
        CHECK(s.autosave(config, &error) == Auto::Saved && card.on_card() == s.state().bytes());
        CHECK(card.backups() == 0); // it was this run's own save
    }
    SystemDataStore s = card.store();
    SystemConfig back;
    CHECK(s.load(back) == LoadStatus::Ok && back.bgm_volume == 4);
    CHECK(s.autosave(back, &error) == Auto::Nothing);
    const auto before = card.on_card();
    s.state().add_money(1);
    CHECK(s.autosave(back, &error) == Auto::Saved && card.backups() == 1);
    s.state().add_money(1);
    CHECK(s.autosave(back, &error) == Auto::Saved && card.backups() == 1); // one a run
    SystemDataStore copy(CardFolder(std::filesystem::directory_iterator(s.backups_dir())->path()), std::vector<u8>(64, 7), nullptr);
    std::vector<u8> kept;
    CHECK(copy.slot_state() == 4 && copy.read(&kept) == LoadStatus::Ok && kept == before);
}

TXRD2R_TEST(autosave_never_replaces_another_game)
{
    const AutosaveCard card("txrd2r_autosave_other");
    SystemConfig config;
    std::string error;
    SystemDataStore old = card.store();
    old.state().start_conquest("OLD");
    old.state().add_money(12345);
    CHECK(old.save(config, &error));
    const auto precious = card.on_card();

    SystemDataStore s = card.store(); // loaded, then NEW GAME
    CHECK(s.load(config) == LoadStatus::Ok && s.goes_on());
    s.forget_save();
    s.state().start_conquest("NEW");
    CHECK(s.autosave(config, &error) == Auto::Waiting && card.on_card() == precious);
    CHECK(s.save(config, &error)); // the player's own save replaces it, and leaves a copy
    CHECK(card.on_card() == s.state().bytes() && card.backups() == 1);
    s.state().add_money(1);
    CHECK(s.autosave(config, &error) == Auto::Saved);

    s.state().add_money(1);
    card.put(old); // the file changed under it
    CHECK(s.autosave(config, &error) == Auto::Waiting && card.on_card() == precious);

    // a damaged save wasn't loaded: it stays as it is
    const auto file = CardFolder(card.base / "card1").file_path(SaveKind::System, 0, kFileData);
    std::filesystem::resize_file(file, 1000);
    SystemDataStore third = card.store();
    CHECK(third.load(config) != LoadStatus::Ok);
    CHECK(third.autosave(config, &error) == Auto::Nothing);
    third.state().start_conquest("NEW");
    CHECK(third.autosave(config, &error) == Auto::Waiting && std::filesystem::file_size(file) == 1000);
}

TXRD2R_TEST(autosave_failure_keeps_the_save)
{
    const AutosaveCard card("txrd2r_autosave_full");
    SystemConfig config;
    std::string error;
    SystemDataStore s = card.store();
    s.state().start_conquest("AKI");
    CHECK(s.save(config, &error));
    const auto before = card.on_card();
    auto tmp = CardFolder(card.base / "card1").file_path(SaveKind::System, 0, kFileData);
    tmp += ".tmp";
    std::filesystem::create_directory(tmp); // nothing can be written there
    s.state().add_money(9);
    CHECK(s.autosave(config, &error) == Auto::Failed && !error.empty() && card.on_card() == before);
    std::filesystem::remove(tmp);
    CHECK(s.autosave(config, &error) == Auto::Saved && card.on_card() == s.state().bytes());
}

TXRD2R_TEST(autosave_backups_are_limited)
{
    const AutosaveCard card("txrd2r_autosave_backups");
    SystemConfig config;
    std::string error;
    std::filesystem::create_directories(card.base / "backups" / "mine");
    for (std::size_t i = 0; i < SystemDataStore::kBackups + 5; ++i) {
        SystemDataStore s = card.store();
        if (i == 0) s.state().start_conquest("AKI");
        else CHECK(s.load(config) == LoadStatus::Ok);
        s.state().add_money(1);
        CHECK(s.autosave(config, &error) == Auto::Saved);
    }
    CHECK(card.backups() == SystemDataStore::kBackups + 1);
    CHECK(std::filesystem::exists(card.base / "backups" / "mine"));
}

TXRD2R_TEST(autosave_waits_for_a_quiet_moment)
{
    const AutosaveCard card("txrd2r_autosave_ticks");
    SystemConfig config;
    SystemDataStore s = card.store();
    Autosave a(s);
    const auto run = [&](int ticks, bool settled) {
        for (int i = 0; i < ticks; ++i) {
            s.state().count_frame(); // as every frame of the game does
            a.tick(config, settled);
        }
    };
    s.state().start_conquest("AKI");
    run(100, false); // a car that isn't paid for yet
    a.flush(config, false);
    CHECK(!s.has_save());
    run(3 * Autosave::kEach, true);
    CHECK(s.has_save() && a.keeps_up() && a.take_notice() == Autosave::Notice::Saved && !a.take_notice());
    config.se_volume = 3; // a setting counts too
    a.flush(config, true);
    CHECK(card.on_card() == s.state().bytes() && !a.take_notice()); // too soon to tell again
    s.forget_save();
    s.state().start_conquest("NEW");
    run(3 * Autosave::kEach, true);
    CHECK(!a.keeps_up() && a.take_notice() == Autosave::Notice::Waiting);
    run(1000, true);
    CHECK(!a.take_notice());
    std::string error;
    CHECK(s.save(config, &error));
    run(Autosave::kAfterTrouble + 1, true);
    CHECK(a.keeps_up());
}

#if !defined(_WIN32)
// The program is killed at any moment while it saves, over and over: what is on the card is always one whole save.
TXRD2R_TEST(autosave_killed_while_saving)
{
    const AutosaveCard card("txrd2r_autosave_killed");
    SystemConfig config;
    std::string error;
    int kills = 0;
    for (int i = 0; i < 150; ++i) {
        if (i % 30 == 0) std::filesystem::remove_all(card.base); // first saves too
        const pid_t child = fork();
        if (child == 0) {
            SystemDataStore s = card.store();
            if (s.load(config) != LoadStatus::Ok) s.state().start_conquest("AKI");
            for (;;) {
                s.state().add_money(1);
                s.autosave(config, nullptr);
            }
        }
        usleep(static_cast<useconds_t>(200 + 137 * i % 9000));
        kill(child, SIGKILL);
        waitpid(child, nullptr, 0);
        ++kills;
        const SystemDataStore s = card.store();
        CHECK(s.slot_state() == 1 || s.slot_state() == 4);
        if (s.slot_state() == 4) CHECK(s.read(nullptr) == LoadStatus::Ok);
    }
    CHECK(kills == 150);
}
#endif
