// =============================================================================
// EH3D-NODE-PNP-FEEDER - tests/test_panel.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// What the panel firmware decides without a board: the settings document of the panel, the network it plans (the set-up access point), the Improv packets of the USB cable and who may use the panel.
#include <string>
#include <vector>

#include "../core/improv.hpp"
#include "../core/netplan.hpp"
#include "../core/node_config.hpp"
#include "../core/own_network.hpp"
#include "../core/web_policy.hpp"
#include "check.hpp"

namespace config = eh3d::config;
namespace improv = eh3d::improv;

namespace {
std::vector<std::uint8_t> wifi_rpc(const std::string& ssid, const std::string& password) {
    std::vector<std::uint8_t> data{0x01, static_cast<std::uint8_t>(ssid.size() + password.size() + 2), static_cast<std::uint8_t>(ssid.size())};
    data.insert(data.end(), ssid.begin(), ssid.end());
    data.push_back(static_cast<std::uint8_t>(password.size()));
    data.insert(data.end(), password.begin(), password.end());
    return data;
}
}  // namespace

TEST(a_new_node_has_an_identity_of_its_own_and_valid_settings_for_the_way_in) {
    const config::Settings s = config::default_settings("a1b2c3");
    CHECK(s.node_id == "pnp-feeder-a1b2c3");
    CHECK(s.web == config::WebMode::kBoth);
    config::Settings station = s;
    station.sta.enabled = true;
    station.sta.ssid = "workshop";
    station.sta.password = "not-a-real-one";
    CHECK(config::validate(station).empty());
}

TEST(a_saved_document_never_gives_a_password_to_the_panel_and_keeps_it_when_none_is_sent) {
    config::Settings s = config::default_settings("a1b2c3");
    config::Settings out;
    config::Problems problems;
    CHECK(config::load("{\"sta\":{\"enabled\":true,\"ssid\":\"workshop\",\"password\":\"sample-passphrase\"}}", s, out, problems));
    CHECK(config::to_json(out, false).find("sample-passphrase") == std::string::npos);
    CHECK(config::to_json(out, false).find("\"password_set\":true") != std::string::npos);
    CHECK(config::to_json(out, true).find("sample-passphrase") != std::string::npos);
    config::Settings again;
    CHECK(config::load("{\"sta\":{\"enabled\":true,\"ssid\":\"workshop\",\"password\":\"\"}}", out, again, problems));
    CHECK(again.sta.password == "sample-passphrase");
}

TEST(a_bad_document_is_refused_and_a_stored_one_loses_only_the_bad_member) {
    const config::Settings s = config::default_settings("a1b2c3");
    config::Settings out;
    config::Problems problems;
    CHECK(!config::load("{\"sta\":{\"enabled\":true,\"ssid\":\"w\",\"password\":\"short\"}}", s, out, problems));
    CHECK(!problems.empty());
    CHECK(!config::load("not json", s, out, problems));
    config::Problems dropped;
    CHECK(config::load_stored("{\"node\":{\"name\":\"bench\"},\"ui\":{\"language\":\"xx\"},\"sta\":{\"enabled\":true,\"ssid\":\"w\"}}", s, out, dropped));
    CHECK(out.node_name == "bench");
    CHECK(out.language == "en");
}

TEST(a_node_with_no_user_opens_the_set_up_access_point_with_the_code_of_the_console) {
    const config::Settings s = config::default_settings("a1b2c3");
    const eh3d::netplan::Plan plan = eh3d::netplan::plan_network(s, true, "ABCD2345", "a1b2c3", 7);
    CHECK(plan.ap.enabled);
    CHECK(plan.ap.setup);
    CHECK(plan.ap.ssid == "EH3D-SETUP-A1B2C3");
    CHECK(plan.ap.password == "ABCD2345");
    CHECK(!plan.station);
}

TEST(the_own_network_of_a_node_is_never_keyed_with_the_set_up_code) {
    std::uint8_t random[eh3d::ownnet::kMadeKey];
    for (std::size_t i = 0; i < sizeof random; ++i) random[i] = static_cast<std::uint8_t>(i * 7);
    std::string key;
    CHECK(eh3d::ownnet::choose_key("", "ABCD2345", random, key));
    CHECK(key.size() == eh3d::ownnet::kMadeKey);
    CHECK(eh3d::ownnet::choose_key("sample-passphrase", "ABCD2345", random, key));
    CHECK(key == "sample-passphrase");
    CHECK(!eh3d::ownnet::choose_key("ABCD2345", "ABCD2345", random, key));
    CHECK(!eh3d::ownnet::choose_key("elevenchars", "ABCD2345", random, key));
    CHECK(!eh3d::ownnet::choose_key("abcdefgh2345", "ABCDEFGH2345", random, key));
    CHECK(!eh3d::ownnet::choose_key(std::string(64, 'a'), "ABCD2345", random, key));
    CHECK(key == "sample-passphrase");
}

TEST(the_rescue_network_takes_the_key_of_the_own_network_when_there_is_one) {
    config::Settings s = config::default_settings("a1b2c3");
    s.ap.password.clear();
    eh3d::netplan::Plan rescue = eh3d::netplan::plan_network(s, true, "ABCD2345", "a1b2c3", 7);
    eh3d::ownnet::use_own_key(rescue, s);
    CHECK(rescue.ap.password == "ABCD2345");
    s.ap.password = "sample-passphrase";
    eh3d::ownnet::use_own_key(rescue, s);
    CHECK(rescue.ap.password == "sample-passphrase");
}

TEST(a_password_hash_keeps_its_rounds_and_one_of_an_earlier_version_still_opens) {
    using namespace eh3d::auth;
    unsigned used = 0;   // the rounds the last hash was asked for
    const auto hasher = [&used](std::string_view password, std::string_view salt, auto... rounds) {
        used = (0u + ... + rounds);
        return std::string(password) + "/" + std::string(salt) + "/" + std::to_string(used);
    };
    UserStore store;
    CHECK(store.add("boss", "sample-passphrase", Role::kAdmin, "aa", hasher) == Result::kOk);
    CHECK(used == 20000);
    CHECK(store.to_json().find("\"rounds\":20000") != std::string::npos);

    // what an earlier version stored says no rounds: it is checked with the 10000 it was made with
    UserStore old;
    CHECK(old.from_json(R"({"users":[{"name":"boss","role":"admin","salt":"aa","hash":"sample-passphrase/aa/10000"}]})"));
    Role role = Role::kViewer;
    CHECK(old.verify("boss", "sample-passphrase", hasher, role));
    CHECK(role == Role::kAdmin);
    used = 0;
    CHECK(!old.verify("nobody", "sample-passphrase", hasher, role));
    CHECK(used == 10000);   // an unknown name costs what a known one does
    CHECK(old.set_password("boss", "sample-passphrase", "bb", hasher) == Result::kOk);
    CHECK(used == 20000);
    UserStore again;
    CHECK(again.from_json(old.to_json()));
    used = 0;
    CHECK(again.verify("boss", "sample-passphrase", hasher, role));
    CHECK(used == 20000);

    // a number of rounds that is weaker, endless or not a whole number is a damaged list
    for (const char* rounds : {"9999", "100001", "20000.5", "\"20000\"", "-1"}) {
        UserStore bad;
        CHECK(!bad.from_json(std::string(R"({"users":[{"name":"boss","role":"admin","salt":"aa","hash":"bb","rounds":)") + rounds + "}]}"));
    }
}

TEST(a_packet_from_the_usb_cable_gives_the_network_only_when_it_is_whole_and_right) {
    const std::vector<std::uint8_t> bytes = improv::packet(improv::Type::kRpc, wifi_rpc("workshop", "sample-passphrase"));
    improv::Parser parser;
    std::optional<improv::Packet> got;
    for (const char c : std::string("a log line IMPRO then ")) CHECK(!parser.feed(static_cast<std::uint8_t>(c)));
    for (const std::uint8_t b : bytes) if (auto p = parser.feed(b)) got = p;
    CHECK(got.has_value());
    improv::Rpc rpc;
    CHECK(improv::parse_rpc(got->data, rpc) == improv::Error::kNone);
    CHECK(rpc.command == improv::Command::kWifiSettings);
    CHECK(rpc.ssid == "workshop");
    CHECK(rpc.password == "sample-passphrase");
    std::vector<std::uint8_t> broken = bytes;
    broken[broken.size() - 2] ^= 0x55;
    improv::Parser second;
    for (const std::uint8_t b : broken) CHECK(!second.feed(b));
    CHECK(second.rejected() == 1);
}

TEST(a_network_that_is_too_long_or_cut_is_refused) {
    improv::Rpc rpc;
    CHECK(improv::parse_rpc(wifi_rpc(std::string(33, 'a'), "sample-passphrase"), rpc) == improv::Error::kInvalidRpc);
    CHECK(improv::parse_rpc({0x01, 0x05, 0x04, 'a'}, rpc) == improv::Error::kInvalidRpc);
    CHECK(improv::parse_rpc({0x09, 0x00}, rpc) == improv::Error::kUnknownRpc);
}

TEST(the_cable_changes_the_network_only_while_the_node_has_no_user) {
    CHECK(improv::wifi_rpc_allowed(true, false));
    CHECK(!improv::wifi_rpc_allowed(false, false));
    CHECK(!improv::wifi_rpc_allowed(true, true));
}

TEST(the_panel_is_for_the_private_networks_unless_the_settings_say_more) {
    CHECK(eh3d::adminsrc::allowed(0xC0A80105u, ""));   // 192.168.1.5
    CHECK(!eh3d::adminsrc::allowed(0x08080808u, ""));  // 8.8.8.8
    CHECK(!eh3d::adminsrc::allowed(0, ""));
}

TEST(the_session_cookie_is_out_of_reach_of_scripts_and_secure_over_tls) {
    CHECK(eh3d::webpolicy::cookie_attributes(false, 60).find("HttpOnly") != std::string::npos);
    CHECK(eh3d::webpolicy::cookie_attributes(true, 60).find("Secure") != std::string::npos);
    CHECK(eh3d::webpolicy::cookie_attributes(false, 60).find("Secure") == std::string::npos);
}

int main() { return check::run_all("panel"); }
