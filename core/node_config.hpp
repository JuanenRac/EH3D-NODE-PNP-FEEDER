// =============================================================================
// EH3D-NODE-PNP-FEEDER - core/node_config.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The settings of the panel firmware: what every node has (identity, the way in, the access point, the clock, the language), as core/node_settings.hpp reads, checks and writes it. The settings of
// the machine part of this node (core/*_config.hpp) are the text of `machine.config`, read by core/feeder_machine.hpp, off until `machine.enabled` says so. The name is the one that the files of the shared firmware base include.
#pragma once
#include <string>
#include <string_view>

#include "board.hpp"
#include "config_common.hpp"
#include "feeder_machine.hpp"
#include "json.hpp"
#include "node_settings.hpp"
#include "stored_load.hpp"

namespace eh3d::config {

struct MachineConfig {
  bool enabled = false;
  std::string config;  // the settings of the machine part
  std::string token;   // the token of the machine port; never given back to the panel
};

struct Settings : NodeSettings {
  MachineConfig machine;
};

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
  if (const json::Value* machine = document.get("machine"); machine != nullptr && machine->is_object()) {
    detail::read_bool(*machine, "enabled", s.machine.enabled, "machine.enabled", problems);
    detail::read_text(*machine, "config", s.machine.config, pnp_feeder::kMaxMachineText, "machine.config", problems);
    detail::read_secret(*machine, "token", s.machine.token, "machine.token", problems);
  }
}

inline Problems validate(const Settings& s) {
  Problems problems;
  node_validate(s, problems);
  const MachineConfig& m = s.machine;
  if (!m.token.empty() && m.token.size() < pnp_feeder::kMinTokenLength) detail::bad(problems, "machine.token", "range");
  if (m.enabled && m.token.empty()) detail::bad(problems, "machine.enabled", "required");
  if (!m.config.empty()) {
    // the token is judged above: a stand-in lets the text be judged by itself
    for (const pnp_feeder::Problem& p : pnp_feeder::load_machine(m.config, "stand-in-token").problems) detail::bad(problems, "machine.config." + p.key, "invalid");
  }
  return problems;
}

// `secrets`: true writes the passwords (for flash storage); false replaces them with `_set` flags (for the panel).
inline std::string to_json(const Settings& s, bool secrets) {
  json::Writer w;
  w.begin_object();
  node_write_head(w, s, secrets);
  node_write_tail(w, s);
  w.key("machine").begin_object().field("enabled", s.machine.enabled).field("config", s.machine.config);
  if (secrets) w.field("token", s.machine.token);
  else w.field("token_set", !s.machine.token.empty());
  w.end_object();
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
