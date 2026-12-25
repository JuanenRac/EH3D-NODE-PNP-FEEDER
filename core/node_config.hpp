// =============================================================================
// EH3D-NODE-PNP-FEEDER - core/node_config.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The settings of the panel firmware: what every node has (identity, the way in, the access point, the clock, the language), as core/node_settings.hpp reads, checks and writes it. The settings of
// the machine part of this node (core/*_config.hpp) are a file of their own and are not here yet. The name is the one that the files of the shared firmware base include.
#pragma once
#include <string>
#include <string_view>

#include "board.hpp"
#include "config_common.hpp"
#include "json.hpp"
#include "node_settings.hpp"
#include "stored_load.hpp"

namespace eh3d::config {

struct Settings : NodeSettings {};

inline Settings default_settings(std::string_view mac_tail) {
  Settings s;
  node_defaults(s, mac_tail);
  s.node_id = "pnp-feeder-" + std::string(mac_tail);   // the shared defaults name another node
  s.node_name = s.node_id;
  return s;
}

inline void read_settings(const json::Value& document, Settings& s, Problems& problems) {
  if (!document.is_object()) { detail::bad(problems, "", "invalid"); return; }
  node_read(document, s, problems);
}

inline Problems validate(const Settings& s) {
  Problems problems;
  node_validate(s, problems);
  return problems;
}

// `secrets`: true writes the passwords (for flash storage); false replaces them with `_set` flags (for the panel).
inline std::string to_json(const Settings& s, bool secrets) {
  json::Writer w;
  w.begin_object();
  node_write_head(w, s, secrets);
  node_write_tail(w, s);
  w.end_object();
  return w.str();
}

// Reads a stored or received document on top of `base` and checks the result. Nothing is applied unless `problems` stays empty.
inline bool load(std::string_view text, const Settings& base, Settings& out, Problems& problems) {
  json::Value document;
  if (!json::parse(text, document)) { problems.push_back({"", "not_json"}); return false; }
  out = base;
  read_settings(document, out, problems);
  if (problems.empty()) problems = validate(out);
  return problems.empty();
}

// Blanks the settings that are applied as soon as they are saved, so that two sets that differ only in those need no restart.
inline void clear_live_settings(Settings& s) {
  s.node_name.clear();
  s.language = "en";
  s.time.zone.clear();
}

}  // namespace eh3d::config
