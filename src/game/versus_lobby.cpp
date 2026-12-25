#include "game/versus_lobby.hpp"

#include "base/checksum.hpp"
#include "base/log.hpp"
#include "disc/exe_image.hpp"
#include "formats/car_db.hpp"
#include "net/room_code.hpp"
#include "net/udp_socket.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <cstdlib>
#include <random>
#include <thread>

namespace txrd2r {

namespace {

constexpr u64 kLastWordsEvery = 3; // frames
constexpr std::size_t kMostAgreed = 8;

u64 new_luck()
{
    std::random_device d;
    return u64{d()} << 32 | d();
}

// Letters the game's fonts have, and no more of them than its own names.
std::string plain_name(const std::string& name)
{
    std::string out;
    for (const char c : name)
        if (c > ' ' && c < 0x7F && out.size() < VersusPlayer::kMostName) out += c;
    return out;
}

u8 kinds_of_weather(int course) // the ones a course can have, a bit each
{
    if (course >= VersusSettings::kLongCourses) return 0x1;
    return course == 8 || course == 9 ? 0x2D : 0x1B; // snow or rain, and storm (0x22AFC0)
}

} // namespace

const BattleMode& battle_mode(int mode)
{
    static const std::array<BattleMode, kBattleModes> kModes{{
        {2, 0, 10284, 10287, nullptr, nullptr, true},
        {1, 1, 10285, 10288, nullptr, nullptr, true},
        {0, 2, 10286, 10289, nullptr, nullptr, false},
        {5, 0, 0, 0, "TAC Mode", "Reach the goal first. Walls and hits drain your SP.", true},
        {6, 1, 0, 0, "CAT Mode", "Be first, and make the CA points each bend asks for.", true},
        {3, 2, 0, 0, "FL Mode", "1PLAYER leads, wins 200 m ahead; 2PLAYER 100 m.", true},
        {4, 2, 0, 0, "LF Mode", "2PLAYER leads, wins 150 m ahead; 1PLAYER 100 m.", true},
    }};
    return kModes[static_cast<std::size_t>(std::clamp(mode, 0, kBattleModes - 1))];
}

bool VersusSettings::fits() const
{
    return course < kCourses && direction < 2 && weather < 6 && (kinds_of_weather(course) >> weather & 1) != 0 && night < 2
           && (night == 0 || course < kLongCourses) && mode < kBattleModes && contact < 2 && (contact == 1 || battle_mode(mode).asks_contact);
}

u32 VersusLobby::disc_mark(const ExeImage& exe, const Vfs& vfs)
{
    constexpr u32 kFirst = 0x100000, kEnd = 0x500000, kPiece = 0x1000;
    constexpr std::size_t kCars = 2870; // the archive's car database
    u32 sum = 0;
    std::array<u8, kPiece> piece{};
    for (u32 at = kFirst; at < kEnd; at += kPiece)
        if (exe.read(at, piece.data(), piece.size())) sum = crc32(piece, sum);
    std::string error;
    if (const auto cars = vfs.load(kCars, &error)) sum = crc32(*cars, sum);
    return sum;
}

std::shared_ptr<VersusLobby> VersusLobby::host(u16 port, u32 disc, std::string* error)
{
    auto socket = net::UdpSocket::open(port, error);
    if (!socket) { // another program, or the game itself, has it: any other makes a longer code
        TXRD2R_LOG_INFO("versus: %s; taking another", error->c_str());
        socket = net::UdpSocket::open(0, error);
    }
    if (!socket) return nullptr;
    port = socket->port();
    auto lobby = std::make_shared<VersusLobby>(std::move(socket), true, disc, new_luck());
    for (const u32 host : net::own_addresses()) lobby->addresses_.push_back({host, port});
    return lobby;
}

std::shared_ptr<VersusLobby> VersusLobby::join(const std::string& where, u32 disc, std::string* error)
{
    auto socket = net::UdpSocket::open(0, error);
    if (!socket) return nullptr;
    auto lobby = std::make_shared<VersusLobby>(std::move(socket), false, disc, new_luck());
    auto to = net::address_from_code(where);
    if (!to) to = net::address_from_text(where, net::kDefaultPort);
    if (to) {
        lobby->link_.call(*to);
        return lobby;
    }
    std::string name = where;
    lobby->port_ = net::kDefaultPort;
    if (const auto colon = name.rfind(':'); colon != std::string::npos) {
        const long port = std::strtol(name.c_str() + colon + 1, nullptr, 10);
        if (port < 1 || port > 65535) {
            *error = "no such port";
            return nullptr;
        }
        lobby->port_ = static_cast<u16>(port);
        name.resize(colon);
    }
    lobby->search_ = std::make_shared<Search>();
    std::thread([search = lobby->search_, name] {
        search->found = net::look_up(name);
        search->done = true;
    }).detach();
    return lobby;
}

VersusLobby::VersusLobby(std::unique_ptr<net::Wire> wire, bool hosting, u32 disc, u64 luck)
    : link_(std::move(wire), kBuild, disc, luck), hosting_(hosting)
{
    if (hosting_) link_.listen();
}

VersusLobby::~VersusLobby() { link_.leave(); }

void VersusLobby::introduce(const std::string& name) { me().name = plain_name(name); }

void VersusLobby::choose_car(std::vector<u8> record, bool automatic)
{
    if (record == me().record && automatic == me().automatic) return;
    me().record = std::move(record);
    me().automatic = automatic;
    me().ready_for = 0;
    if (hosting_) ++plan_;
}

void VersusLobby::choose(const VersusSettings& s)
{
    if (!hosting_ || s == settings_ || !s.fits()) return;
    settings_ = s;
    ++plan_;
}

void VersusLobby::set_ready(bool ready)
{
    if (ready && !can_be_ready()) return;
    me().ready_for = ready ? plan_ : u16{0};
    if (!ready || hosting_) return;
    agreed_.push_back(me());
    if (agreed_.size() > kMostAgreed) agreed_.erase(agreed_.begin());
}

std::optional<u8> VersusLobby::race_due() const { return race_ != begun_ ? std::optional(race_) : std::nullopt; }

void VersusLobby::begin_race()
{
    begun_ = race_;
    me().ready_for = 0;
    outcome_.reset();
    static_cast<void>(link_.take_race());
}

void VersusLobby::loaded() { me().loaded = race_; }

void VersusLobby::end_race(const VersusOutcome& outcome)
{
    me().done = race_;
    outcome_ = outcome;
    if (!outcome.broken_off && (outcome.winner == 1 || outcome.winner == 2)) ++wins_[static_cast<std::size_t>(outcome.winner - 1)];
}

void VersusLobby::send_race(ByteSpan packet)
{
    net::Writer w;
    w.byte(race_).raw(packet);
    link_.send_race(w.take());
}

std::vector<net::Bytes> VersusLobby::take_race()
{
    std::vector<net::Bytes> out = link_.take_race();
    std::erase_if(out, [&](const net::Bytes& b) { return b.empty() || b.front() != race_; });
    for (net::Bytes& b : out) b.erase(b.begin());
    return out;
}

// Reading the figures of a car another machine sent mustn't lead anywhere they don't exist.
bool VersusLobby::record_fits(const std::vector<u8>& record, const CarDatabase* db)
{
    return record.size() == VersusPlayer::kRecordSize && db && db->car(read_le16(record.data() + 8));
}

u32 VersusLobby::mark(const VersusPlayer& p) { return crc32(p.record, p.automatic ? 1 : 0); }

void VersusLobby::tell()
{
    const VersusPlayer& p = me();
    net::Writer w;
    w.text(p.name).block(p.record).byte(p.automatic).half(p.ready_for).byte(p.loaded).byte(p.done);
    if (hosting_) {
        const VersusSettings& s = settings_;
        w.half(plan_).byte(race_).byte(s.course).byte(s.direction).byte(s.weather).byte(s.night).byte(s.mode).byte(s.contact);
        w.word(mark(racers_[1]));
    }
    link_.set_status(w.take());
}

void VersusLobby::listen_to(const net::Bytes& status)
{
    net::Reader r(status);
    VersusPlayer p;
    p.name = plain_name(r.text());
    p.record = r.block();
    p.automatic = r.byte() != 0;
    p.ready_for = r.half();
    p.loaded = r.byte();
    p.done = r.byte();
    if (!r.ok() || (!p.record.empty() && !record_fits(p.record, db_.get()))) return;
    VersusPlayer& them = players_[1 - own()];
    const bool other_car = p.record != them.record || p.automatic != them.automatic;
    if (hosting_) {
        them = std::move(p);
        met_ = true;
        if (other_car) ++plan_;
        return;
    }
    const u16 plan = r.half();
    const u8 race = r.byte();
    VersusSettings s;
    s.course = r.byte();
    s.direction = r.byte();
    s.weather = r.byte();
    s.night = r.byte();
    s.mode = r.byte();
    s.contact = r.byte();
    const u32 with = r.word();
    if (!r.ok() || !s.fits()) return;
    them = std::move(p);
    settings_ = s;
    plan_ = plan;
    if (!met_) begun_ = race; // those before this one came
    met_ = true;
    if (race != race_ && race != begun_) {
        const auto agreed = std::find_if(agreed_.rbegin(), agreed_.rend(), [&](const VersusPlayer& a) { return mark(a) == with; });
        if (agreed == agreed_.rend()) {
            TXRD2R_LOG_ERROR("versus: a race with a car that was never agreed to");
            return;
        }
        racers_ = {them, *agreed};
        race_settings_ = s;
    }
    race_ = race;
}

void VersusLobby::start_over()
{
    players_[1 - own()] = {};
    met_ = false;
    heard_.clear();
    me().ready_for = me().loaded = me().done = 0;
    race_ = begun_ = 0;
    wins_ = {};
    ++plan_;
    if (plan_ == 0) plan_ = 1;
}

void VersusLobby::tick(u64 now)
{
    if (search_ && search_->done) {
        if (search_->found) link_.call({*search_->found, port_});
        else name_unknown_ = true;
        search_.reset();
    }
    tell();
    link_.tick(now);
    if (link_.connected()) {
        if (const net::Bytes& s = link_.peer_status(); s != heard_) {
            heard_ = s;
            if (!s.empty()) listen_to(s);
            else start_over(); // another one has come
        }
    } else if (hosting_ && (link_.state() == net::PeerLink::State::Lost || link_.state() == net::PeerLink::State::Left)) {
        start_over();
        link_.listen(); // the room stays open
    }
    if (plan_ == 0) plan_ = 1;
    if (hosting_ && link_.connected() && ready(0) && ready(1)) {
        racers_ = players_;
        race_settings_ = settings_;
        if (++race_ == 0) race_ = 1;
        ++plan_;
    }
    if (last_words_for_ > 0 && --last_words_for_ % static_cast<int>(kLastWordsEvery) == 0) send_race(last_words_);
}

} // namespace txrd2r
