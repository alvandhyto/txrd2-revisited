// An address as a few letters and digits that can be read out, and typed on the game's own keyboard.
#pragma once

#include "net/wire.hpp"

namespace txrd2r::net {

inline constexpr u16 kDefaultPort = 47624;

// Seven characters, or ten with a port of its own. Three bits (two) check the rest, so that most slips are noticed.
std::string room_code(const Address& a);
// Small letters count as capitals, O as 0, I and L as 1; spaces and dashes are passed over.
std::optional<Address> address_from_code(const std::string& code);

} // namespace txrd2r::net
