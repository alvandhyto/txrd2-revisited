#include "game/rival_challenge.hpp"

#include "base/log.hpp"
#include "formats/anim.hpp"
#include "formats/text.hpp"
#include "game/parts.hpp"
#include "menu/hud_header.hpp"
#include "menu/text_draw.hpp"
#include "save/save_state.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <array>

namespace txrd2r {

namespace {

constexpr std::array<u32, 3> kEntries{19708, 19649, 19664};
constexpr std::array<u32, 3> kComing{833, 571, 698};
constexpr u32 kBackdropLoop = 834, kQuestion = 3792, kSpeechWords = 5046, kDriverName = 1087, kNickname = 1728, kCarName = 22;
constexpr std::size_t kEnterSlot = 0, kLoopSlot = 1;
constexpr i32 kPictureProperty = 0;
constexpr int kTeam = 2, kTeamsRace = 4;
constexpr int kPart = 1, kCar = 2, kOtherCar = 3;

} // namespace

int race_picture(int race_kind)
{
    constexpr std::array<int, 8> kPictures{8, 4, 9, 6, 7, 10, 5, 11};
    return kPictures[race_kind >= 0 && race_kind < static_cast<int>(kPictures.size()) ? static_cast<std::size_t>(race_kind) : 0];
}

std::vector<u16> stake_text(const TextBank& bank, const PaintTable* paints, const Career::Stake& s)
{
    if (s.kind == kPart) {
        std::vector<u16> words = part_name(bank, s.value);
        words.push_back(kTextNewLine);
        const std::vector<u16> value = part_value(bank, paints, s.value);
        words.insert(words.end(), value.begin(), value.end());
        return words;
    }
    if (s.kind == kCar || s.kind == kOtherCar) return bank.string(kCarName + static_cast<u32>(s.value));
    return cp_text(bank, static_cast<u32>(std::max(s.loss, 0)), 0, 0);
}

bool RivalChallenge::open(const Vfs& vfs, const AnimBank* anims, const SaveState& save, int place)
{
    driver_ = -1;
    const auto who = save.meeting(place);
    if (!who || *who < 0) return false;
    std::string error;
    std::vector<ScreenView> loaded;
    for (const u32 entry : kEntries) {
        auto v = ScreenView::load(vfs, entry, &error);
        if (!v) {
            TXRD2R_LOG_ERROR("a rival's challenge: screen %u: %s", entry, error.c_str());
            return false;
        }
        loaded.push_back(std::move(*v));
    }
    tables_ = RaceTables::load(vfs, &error);
    if (tables_) team_ = SponsorTeam::load(vfs, &error);
    if (!team_ || static_cast<std::size_t>(*who) >= tables_->drivers.size() || !question_.load(vfs, Dialog::Kind::YesNo)) {
        TXRD2R_LOG_ERROR("a rival's challenge: %s", error.c_str());
        return false;
    }
    paints_ = PaintTable::load(vfs, &error);
    screens_ = std::move(loaded);
    anims_ = anims;
    place_ = place;
    driver_ = *who;
    answer_ = 0;
    asking_ = false;
    opening_ = true;
    for (std::size_t i = 0; i < screens_.size(); ++i) screens_[i].play(kEnterSlot, anims_ ? anims_->get(kComing[i]) : nullptr, false);
    screens_[kBackdrop].play(kLoopSlot, anims_ ? anims_->get(kBackdropLoop) : nullptr, true);
    return true;
}

void RivalChallenge::ask()
{
    asking_ = true;
    question_.open(anims_);
}

void RivalChallenge::settle(SaveState& save)
{
    if (answer_ == 0) {
        if (Career::driver_class(driver_) == kTeam) SponsorTeam::accept(save);
        else save.add_event({SaveState::kEventChallenge, tables_->drivers[static_cast<std::size_t>(driver_)].course, save.night() ? 1 : 0, driver_});
    }
    save.drop_meeting(place_);
}

bool RivalChallenge::closing()
{
    if (question_.close()) return true;
    driver_ = -1;
    asking_ = false;
    return false;
}

void RivalChallenge::tick(TextRenderer* text, const SaveState& save)
{
    if (!shown()) return;
    if (opening_) {
        opening_ = false;
        for (ScreenView& v : screens_) opening_ |= v.advance(kEnterSlot);
    }
    screens_[kBackdrop].advance(kLoopSlot);
    if (const TextBank* bank = text ? text->bank() : nullptr) fill(*bank, save);
    if (question_.shown()) question_.frame(text, answer_, static_cast<int>(kQuestion));
}

void RivalChallenge::fill(const TextBank& bank, const SaveState& save)
{
    const auto put = [&](ScreenIndex s, i32 id, std::vector<u16> glyphs) { screens_[s].set_text(screens_[s].item_by_id(id), std::move(glyphs)); };
    const auto picture = [&](ScreenIndex s, i32 id, int n) { screens_[s].set_property(screens_[s].item_by_id(id), kPictureProperty, static_cast<float>(n)); };
    if (place_ != SaveState::kMetAtGoPass) {
        const int first = place_ == SaveState::kMetAtParts ? 6 : 4;
        picture(kBackdrop, 4, first);
        picture(kBackdrop, 5, first + 1);
    } else {
        picture(kBackdrop, 4, 8);
        picture(kBackdrop, 5, 9);
    }
    const DriverEntry& d = tables_->drivers[static_cast<std::size_t>(driver_)];
    const bool team = Career::driver_class(driver_) == kTeam;
    for (const i32 id : {12, 13, 24}) screens_[kPanel].set_visible(screens_[kPanel].item_by_id(id), false);
    picture(kSpeech, 2, d.portrait + 1);
    picture(kPanel, 14, race_picture(team ? kTeamsRace : d.race_kind));
    // the words come once everything stands
    if (opening_) return;
    const u32 n = static_cast<u32>(driver_);
    const PaintTable* paints = paints_ ? &*paints_ : nullptr;
    put(kPanel, 2, bank.string(kDriverName + n));
    if (team) {
        put(kSpeech, 0, team_->words(bank, save, SponsorTeam::kChallenge));
        put(kPanel, 4, stake_text(bank, paints, {kPart, 0, 0, SponsorTeam::part(save)}));
    } else {
        put(kSpeech, 0, bank.string(kSpeechWords + n));
        put(kPanel, 3, bank.string(kNickname + n));
        put(kPanel, 4, stake_text(bank, paints, {d.stake_kind, d.stake, d.stake, d.stake}));
    }
}

void RivalChallenge::draw(Renderer2D& r, TextRenderer* text) const
{
    if (!shown()) return;
    constexpr i32 kFaceLayer = 10, kLastLayer = 15;
    screens_[kBackdrop].draw(r, text);
    screens_[kSpeech].draw_layers(r, kFaceLayer, kLastLayer);
    screens_[kPanel].draw(r, text);
    screens_[kSpeech].draw_layers(r, 0, kFaceLayer - 1, text);
    if (question_.shown()) question_.draw(r, text);
}

} // namespace txrd2r
