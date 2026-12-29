// =============================================================================
// EH3D-NODE-PNP-FEEDER - core/own_network.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-PNP-FEEDER - the key of the node's own Wi-Fi network. It is not the set-up code: whoever saw the code when the node was set up does not keep a way into its network.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "auth.hpp"
#include "netplan.hpp"

namespace eh3d::ownnet {

constexpr std::size_t kMadeKey = 16;   // the length of a key the node makes: 16 of 31 symbols, about 79 bits
constexpr std::size_t kShortestKey = 12, kLongestKey = 63;

// A key a person gives: 12 to 63 printable ASCII characters, and not the set-up code in any case of letters.
inline bool key_is_accepted(std::string_view key, std::string_view setup_code) {
  if (key.size() < kShortestKey || key.size() > kLongestKey) return false;
  for (const char c : key) if (c < 0x20 || c > 0x7e) return false;
  return netplan::upper(key) != netplan::upper(setup_code);
}

// The key to store: the one asked for, or with none asked one made from `random`. False (and `key` untouched) when the one asked for is weak.
inline bool choose_key(std::string_view asked, std::string_view setup_code, const std::uint8_t (&random)[kMadeKey], std::string& key) {
  if (asked.empty()) { key = auth::setup_code_from(random, kMadeKey); return true; }
  if (!key_is_accepted(asked, setup_code)) return false;
  key = std::string(asked);
  return true;
}

// The rescue network is keyed like the node's own network when the settings keep a key for it, and with the set-up code only when they keep none.
inline void use_own_key(netplan::Plan& rescue, const config::Settings& s) {
  if (s.ap.password.size() >= 8 && s.ap.password.size() <= kLongestKey) rescue.ap.password = s.ap.password;
}

}  // namespace eh3d::ownnet
