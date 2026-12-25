#include "formats/race_table.hpp"

#include "vfs/vfs.hpp"

#include <bit>

namespace txrd2r {

namespace {

constexpr std::size_t kRaceSize = 88, kGymkhanaSize = 44, kDriftSize = 48, kSponsorSize = 40, kDriverSize = 388;
constexpr int kSponsors = 40, kLeads = 2;

int word(const u8* p, std::size_t at) { return static_cast<i32>(read_le32(p + at)); }
int half(const u8* p, std::size_t at) { return static_cast<i16>(static_cast<u16>(p[at] | p[at + 1] << 8)); }

void words(const u8* p, std::size_t at, std::array<int, 5>& to)
{
    for (std::size_t i = 0; i < to.size(); ++i) to[i] = word(p, at + 4 * i);
}

} // namespace

std::optional<RaceTables> RaceTables::decode(ByteSpan races, ByteSpan gymkhanas, ByteSpan drift_trials, ByteSpan sponsors,
                                             ByteSpan drivers, std::string* error)
{
    constexpr std::size_t kAllTrials = kTrialLevels * kTrials;
    if (races.size() < kRaces * kRaceSize || gymkhanas.size() < kAllTrials * kGymkhanaSize ||
        drift_trials.size() < kAllTrials * kDriftSize || sponsors.size() < kSponsors * kSponsorSize ||
        drivers.size() < kDrivers * kDriverSize) {
        if (error) *error = "race tables: a file is too short";
        return std::nullopt;
    }
    RaceTables t;
    for (std::size_t i = 0; i < static_cast<std::size_t>(kRaces); ++i) {
        const u8* p = races.data() + i * kRaceSize;
        RaceEntry r;
        r.always = word(p, 0x00) != 0;
        r.days = read_le32(p + 0x04);
        r.level = word(p, 0x08);
        r.both = word(p, 0x0C) != 0;
        r.conditions = {{{p[0x10], p[0x11]}, {p[0x12], p[0x13]}}};
        r.course = p[0x14];
        r.start_gate = half(p, 0x18);
        r.goal_gate = half(p, 0x1A);
        r.rival = half(p, 0x1C);
        r.kind = p[0x1E];
        r.frames = word(p, 0x20);
        words(p, 0x24, r.goals);
        words(p, 0x38, r.prizes);
        r.points = word(p, 0x4C);
        r.reward = half(p, 0x50);
        r.reward_kind = p[0x52];
        r.rank = p[0x54];
        t.races.push_back(r);
    }
    for (std::size_t i = 0; i < kAllTrials; ++i) {
        const u8* p = gymkhanas.data() + i * kGymkhanaSize; // the first goal is the limit too
        TrialEntry g;
        g.frames = word(p, 0);
        words(p, 0x00, g.goals);
        words(p, 0x14, g.prizes);
        g.points = word(p, 0x28);
        t.gymkhanas.push_back(g);
        p = drift_trials.data() + i * kDriftSize;
        g.frames = word(p, 0);
        words(p, 0x04, g.goals);
        words(p, 0x18, g.prizes);
        g.points = word(p, 0x2C);
        t.drift_trials.push_back(g);
    }
    for (std::size_t i = 0; i < static_cast<std::size_t>(kSponsors); ++i) {
        const u8* p = sponsors.data() + i * kSponsorSize;
        Sponsor s;
        s.funds = word(p, 0x04);
        for (std::size_t k = 0; k < s.pay.size(); ++k) s.pay[k] = word(p, 0x08 + 4 * k);
        s.car = half(p, 0x20);
        s.driver = half(p, 0x22);
        s.sticker = half(p, 0x24);
        t.sponsors.push_back(s);
    }
    for (std::size_t i = 0; i < drivers.size() / kDriverSize; ++i) {
        const u8* p = drivers.data() + i * kDriverSize;
        DriverEntry d;
        d.stake = word(p, 0x00);
        d.money = word(p, 0x04);
        d.sticker = word(p, 0x08);
        d.stake_kind = p[0x0C];
        d.pace = std::bit_cast<float>(read_le32(p + 0x10));
        d.wet_pace = std::bit_cast<float>(read_le32(p + 0x14));
        d.limit = word(p, 0x18);
        d.easy_limit = word(p, 0x1C);
        d.score = word(p, 0x20);
        d.easy_score = word(p, 0x24);
        d.start_gate = half(p, 0x2C);
        d.goal_gate = half(p, 0x2E);
        d.race_kind = p[0x30];
        d.days = read_le32(p + 0x34);
        d.ways = read_le32(p + 0x38);
        d.standing = half(p, 0x3C);
        for (std::size_t k = 0; k < d.for_cars.size(); ++k) d.for_cars[k] = half(p, 0x3E + 2 * k);
        d.course = p[0x48];
        d.team = half(p, 0x174);
        d.group = word(p, 0x178);
        d.portrait = p[0x17C];
        d.kind = p[0x17D];
        d.traits = read_le32(p + 0x180);
        t.drivers.push_back(d);
    }
    return t;
}

std::optional<RaceTables> RaceTables::load(const Vfs& vfs, std::string* error)
{
    std::array<std::vector<u8>, 5> files;
    constexpr std::array<u32, 5> kEntries{3102, 3103, 3104, 3126, 3101};
    for (std::size_t i = 0; i < files.size(); ++i) {
        auto file = vfs.load(kEntries[i], error);
        if (!file) return std::nullopt;
        files[i] = std::move(*file);
    }
    return decode(files[0], files[1], files[2], files[3], files[4], error);
}

namespace {
constexpr std::array<int, 4> kFirstRace{0, RaceTables::kRankTwo, RaceTables::kRankThree, RaceTables::kRaces};
}

int RaceTables::races_of(int rank)
{
    if (rank < 0 || rank > 2) return 0;
    const std::size_t r = static_cast<std::size_t>(rank);
    return kFirstRace[r + 1] - kFirstRace[r];
}

const RaceEntry* RaceTables::race(int rank, int index) const
{
    if (index < 0 || index >= races_of(rank)) return nullptr;
    return &races[static_cast<std::size_t>(kFirstRace[static_cast<std::size_t>(rank)] + index)];
}

const TrialEntry* RaceTables::trial(int kind, int level, int index) const
{
    if ((kind != 7 && kind != 8) || level < 0 || level >= kTrialLevels || index < 0 || index >= kTrials) return nullptr;
    return &(kind == 7 ? gymkhanas : drift_trials)[static_cast<std::size_t>(index * kTrialLevels + level)];
}

int RaceTables::leader(int team) const
{
    for (int i = 0; i < kDrivers; ++i) {
        const DriverEntry& d = drivers[static_cast<std::size_t>(i)];
        if (d.team == team && d.kind == kLeads) return i;
    }
    return -1;
}

} // namespace txrd2r
