#include "net/udp_socket.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>

#ifdef _WIN32
#include <winsock2.h>
// after winsock2.h
#include <iphlpapi.h>
#include <ws2tcpip.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace txrd2r::net {

namespace {

#ifdef _WIN32
using Handle = SOCKET;
using Length = int;
void begin()
{
    static const int started = [] {
        WSADATA data;
        return WSAStartup(MAKEWORD(2, 2), &data);
    }();
    static_cast<void>(started);
}
void shut(Handle s) { closesocket(s); }
bool never_wait(Handle s)
{
    u_long on = 1;
    // A machine that doesn't listen answers, and Windows would hand that to the next receive.
    BOOL off = FALSE;
    DWORD got = 0;
    WSAIoctl(s, _WSAIOW(IOC_VENDOR, 12), &off, sizeof off, nullptr, 0, &got, nullptr, nullptr);
    return ioctlsocket(s, FIONBIO, &on) == 0;
}
std::string trouble() { return "error " + std::to_string(WSAGetLastError()); }
#else
using Handle = int;
using Length = socklen_t;
void begin() {}
void shut(Handle s) { close(s); }
bool never_wait(Handle s) { return fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK) == 0; }
std::string trouble() { return std::strerror(errno); }
#endif

sockaddr_in system_address(const Address& a)
{
    sockaddr_in s{};
    s.sin_family = AF_INET;
    s.sin_port = htons(a.port);
    s.sin_addr.s_addr = htonl(a.host);
    return s;
}

bool in(u32 host, u32 network, int bits) { return (host ^ network) >> (32 - bits) == 0; }

// 0 for what others reach over the internet, then the home network, then the rest
int rank(u32 host)
{
    if (in(host, 0x64400000, 10)) return 0; // 100.64.0.0/10
    if (in(host, 0xC0A80000, 16)) return 1;
    if (in(host, 0x0A000000, 8) || in(host, 0xAC100000, 12)) return 2;
    return 3;
}

} // namespace

std::unique_ptr<UdpSocket> UdpSocket::open(u16 port, std::string* error)
{
    begin();
    const Handle s = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    const auto made = static_cast<std::intptr_t>(s);
    if (made == -1) {
        *error = "no socket: " + trouble();
        return nullptr;
    }
    std::unique_ptr<UdpSocket> out(new UdpSocket(made));
    const sockaddr_in here = system_address({INADDR_ANY, port});
    if (::bind(s, reinterpret_cast<const sockaddr*>(&here), sizeof here) != 0) {
        *error = "port " + std::to_string(port) + ": " + trouble();
        return nullptr;
    }
    if (!never_wait(s)) {
        *error = "socket: " + trouble();
        return nullptr;
    }
    return out;
}

UdpSocket::~UdpSocket() { shut(static_cast<Handle>(handle_)); }

void UdpSocket::send(const Address& to, ByteSpan bytes)
{
    const sockaddr_in there = system_address(to);
    // A packet that can't be sent is a packet lost.
    static_cast<void>(::sendto(static_cast<Handle>(handle_), reinterpret_cast<const char*>(bytes.data()), static_cast<Length>(bytes.size()), 0,
                               reinterpret_cast<const sockaddr*>(&there), sizeof there));
}

std::optional<Datagram> UdpSocket::receive()
{
    std::array<char, 2048> room;
    // An error of an earlier send comes out here too, once; it says nothing about the packets behind it.
    for (int tries = 0; tries < 4; ++tries) {
        sockaddr_in from{};
        Length size = sizeof from;
        const auto got = ::recvfrom(static_cast<Handle>(handle_), room.data(), room.size(), 0, reinterpret_cast<sockaddr*>(&from), &size);
        if (got < 0) continue;
        const auto* first = reinterpret_cast<const u8*>(room.data());
        return Datagram{{ntohl(from.sin_addr.s_addr), ntohs(from.sin_port)}, {first, first + got}};
    }
    return std::nullopt;
}

u16 UdpSocket::port() const
{
    sockaddr_in here{};
    Length size = sizeof here;
    if (::getsockname(static_cast<Handle>(handle_), reinterpret_cast<sockaddr*>(&here), &size) != 0) return 0;
    return ntohs(here.sin_port);
}

std::vector<u32> own_addresses()
{
    begin();
    std::vector<u32> out;
#ifdef _WIN32
    ULONG size = 32768;
    std::vector<u8> room(size);
    auto* list = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(room.data());
    if (GetAdaptersAddresses(AF_INET, 0, nullptr, list, &size) == NO_ERROR)
        for (const auto* a = list; a; a = a->Next)
            for (const auto* u = a->OperStatus == IfOperStatusUp ? a->FirstUnicastAddress : nullptr; u; u = u->Next)
                out.push_back(ntohl(reinterpret_cast<const sockaddr_in*>(u->Address.lpSockaddr)->sin_addr.s_addr));
#else
    ifaddrs* list = nullptr;
    if (getifaddrs(&list) == 0) {
        for (const ifaddrs* a = list; a; a = a->ifa_next)
            if (a->ifa_addr && a->ifa_addr->sa_family == AF_INET && (a->ifa_flags & IFF_UP))
                out.push_back(ntohl(reinterpret_cast<const sockaddr_in*>(a->ifa_addr)->sin_addr.s_addr));
        freeifaddrs(list);
    }
#endif
    std::erase_if(out, [](u32 a) { return in(a, 0x7F000000, 8) || in(a, 0xA9FE0000, 16) || a == 0; }); // itself; 169.254: no network
    std::stable_sort(out.begin(), out.end(), [](u32 a, u32 b) { return rank(a) < rank(b); });
    return out;
}

std::optional<u32> look_up(const std::string& name)
{
    begin();
    addrinfo wanted{};
    wanted.ai_family = AF_INET;
    wanted.ai_socktype = SOCK_DGRAM;
    addrinfo* list = nullptr;
    if (getaddrinfo(name.c_str(), nullptr, &wanted, &list) != 0 || !list) return std::nullopt;
    const u32 host = ntohl(reinterpret_cast<const sockaddr_in*>(list->ai_addr)->sin_addr.s_addr);
    freeaddrinfo(list);
    return host;
}

std::string to_text(const Address& a)
{
    return std::to_string(a.host >> 24) + "." + std::to_string(a.host >> 16 & 0xFF) + "." + std::to_string(a.host >> 8 & 0xFF) + "."
           + std::to_string(a.host & 0xFF) + ":" + std::to_string(a.port);
}

std::optional<Address> address_from_text(const std::string& text, u16 default_port)
{
    std::array<unsigned, 4> n{};
    unsigned port = default_port;
    int used = 0;
    if (std::sscanf(text.c_str(), "%3u.%3u.%3u.%3u%n", &n[0], &n[1], &n[2], &n[3], &used) != 4) return std::nullopt;
    const std::string rest = text.substr(static_cast<std::size_t>(used));
    if (!rest.empty()) {
        int more = 0;
        if (std::sscanf(rest.c_str(), ":%5u%n", &port, &more) != 1 || static_cast<std::size_t>(more) != rest.size()) return std::nullopt;
    }
    if (std::any_of(n.begin(), n.end(), [](unsigned v) { return v > 255; }) || port == 0 || port > 65535) return std::nullopt;
    return Address{n[0] << 24 | n[1] << 16 | n[2] << 8 | n[3], static_cast<u16>(port)};
}

} // namespace txrd2r::net
