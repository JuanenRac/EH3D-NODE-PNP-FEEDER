// =============================================================================
// EH3D-NODE-PNP-FEEDER - tests/test_stop.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-PNP-FEEDER - tests/test_stop.cpp: the physical stop button on the simulator: off by default, pressed, broken wire, bounce, the latch and the reset.
#include <string>

#include "../core/feeder_node.hpp"
#include "../core/feeder_sim.hpp"
#include "check.hpp"

using namespace pnp_feeder;

namespace {

struct Rig {
    Settings s;
    SimChain chain;
    Node node;
    explicit Rig(Settings in) : s(in), chain(s, 3), node(s, chain) { node.start(); }
    void run_for(std::uint32_t ms) {
        for (std::uint32_t t = 0; t < ms; t += 10) { chain.wait(10); node.tick(); }
    }
    Response get(const std::string& target) { return node.handle("GET " + target + " HTTP/1.1", "secret-token"); }
    Response post(const std::string& target) { return node.handle("POST " + target + " HTTP/1.1", "secret-token"); }
    bool says(const std::string& piece) { return get("/api/status").body.find(piece) != std::string::npos; }
};

Settings wired() {
    Settings s;
    s.slots = 3;
    s.token = "secret-token";
    s.stop_input = StopMode::Nc;
    s.stop_pin = 7;
    s.server_lost_ms = 600000;
    return s;
}

/// A chain that presses the button at a given time, in the middle of an advance.
struct PressLater : SimChain {
    std::uint32_t press_at = 0;
    using SimChain::SimChain;
    void wait(std::uint32_t ms) override {
        SimChain::wait(ms);
        if (press_at != 0 && now_ms() >= press_at) stop_button_pressed = true;
    }
};

}  // namespace

TEST(the_stop_input_is_off_by_default_and_an_open_pin_does_not_stop_the_chain) {
    Settings s;
    s.slots = 3;
    s.token = "secret-token";
    Rig r(s);
    r.chain.stop_wire_broken = true;
    r.run_for(100);
    CHECK(!r.node.safe() && !r.node.stop_latched());
    CHECK(r.says("\"stop_input\":\"off\"") && r.says("\"stop_pin\":-1") && r.says("\"stop_latched\":false"));
    CHECK(r.post("/api/feeder/advance?slot=1").status == 200);
}

TEST(a_closed_loop_lets_the_chain_advance) {
    Rig r(wired());
    r.run_for(200);
    CHECK(!r.node.safe() && !r.node.stop_open());
    CHECK(r.post("/api/feeder/advance?slot=1").status == 200);
}

TEST(a_pressed_button_stops_the_chain_and_stays_until_a_reset) {
    Rig r(wired());
    r.chain.stop_button_pressed = true;
    r.run_for(20);
    CHECK(r.node.safe() && r.node.stop_latched());
    CHECK(r.says("\"safe_reason\":\"stop_input\"") && r.says("\"stop_open\":true"));
    const double before = r.chain.unit(1).tape.pos_mm;
    CHECK(r.post("/api/feeder/advance?slot=1").status == 409);
    CHECK(r.post("/api/feeder/retract?slot=1").status == 409);
    CHECK(r.post("/api/feeder/identify?slot=1").status == 409);
    CHECK(r.chain.unit(1).tape.pos_mm == before);
    CHECK(r.post("/api/feeder/ack").body.find("stop_pressed") != std::string::npos);
    r.chain.stop_button_pressed = false;
    r.run_for(200);
    CHECK(r.node.safe() && r.node.stop_latched() && !r.node.stop_open());   // releasing the button resets nothing
    CHECK(r.says("\"stop_latched\":true"));
    CHECK(r.post("/api/feeder/ack").status == 200);
    CHECK(!r.node.safe() && !r.node.stop_latched());
}

TEST(a_broken_wire_stops_the_chain_like_a_press) {
    Rig r(wired());
    r.run_for(100);
    r.chain.stop_wire_broken = true;
    r.run_for(20);
    CHECK(r.node.safe() && r.node.stop_latched());
    CHECK(r.post("/api/feeder/ack").status == 409);
}

TEST(a_wire_broken_at_power_up_holds_the_chain_from_the_start) {
    Settings s = wired();
    SimChain chain(s, 3);
    Node node(s, chain);
    chain.stop_wire_broken = true;
    node.start();
    CHECK(node.safe() && node.stop_latched());
}

TEST(a_press_in_the_middle_of_an_advance_stops_the_tape) {
    Settings s = wired();
    s.pitch_mm = 16;
    s.motion_mm_per_s = 10.0;
    PressLater chain(s, 3);
    Node node(s, chain);
    node.start();
    chain.press_at = chain.now_ms() + 300;
    const Response a = node.handle("POST /api/feeder/advance?slot=1&count=4 HTTP/1.1", "secret-token");
    CHECK(a.status == 409 && a.body.find("safe_state") != std::string::npos);
    CHECK(node.safe() && node.stop_latched());
    const double where = chain.unit(1).tape.pos_mm;
    CHECK(where > 0.0 && where < 64.0);
    chain.wait(500);
    CHECK(chain.unit(1).tape.pos_mm == where);
}

TEST(a_bouncing_press_stops_once_and_a_bouncing_release_is_not_taken_early) {
    Settings s = wired();
    s.stop_release_ms = 50;
    Rig r(s);
    r.chain.stop_bounce_ms = 30;
    r.chain.stop_button_pressed = true;
    r.run_for(100);
    CHECK(r.node.stop_latched() && r.node.stop_open());
    r.chain.stop_button_pressed = false;
    r.run_for(30);
    CHECK(r.node.stop_open());
    CHECK(r.post("/api/feeder/ack").status == 409);
    r.run_for(200);
    CHECK(!r.node.stop_open() && r.node.stop_latched());
    CHECK(r.post("/api/feeder/ack").status == 200);
}

TEST(nc_with_no_pin_holds_the_chain_stopped) {
    Settings s;
    s.slots = 3;
    s.token = "secret-token";
    s.stop_input = StopMode::Nc;
    Rig r(s);
    CHECK(r.node.safe() && r.node.stop_latched());
    CHECK(r.post("/api/feeder/ack").status == 409);
}

TEST(the_settings_of_the_stop_input_are_read_written_and_bounded) {
    Settings s;
    CHECK(s.stop_input == StopMode::Off && s.stop_pin == -1 && s.stop_release_ms == 50);
    CHECK(parse_settings("stop_input = nc\nstop_pin = 7\nstop_release_ms = 20\n", s).empty());
    CHECK(s.stop_input == StopMode::Nc && s.stop_pin == 7 && s.stop_release_ms == 20);
    Settings back;
    CHECK(parse_settings(settings_text(s), back).empty());
    CHECK(back.stop_input == StopMode::Nc && back.stop_pin == 7 && back.stop_release_ms == 20);
    Settings no_pin;
    CHECK(parse_settings("stop_input = nc\nstop_pin = 99\n", no_pin).size() == 2);
    CHECK(no_pin.stop_input == StopMode::Nc && no_pin.stop_pin == -1);
    Settings typo;
    CHECK(parse_settings("stop_input = n\nstop_pin = 7\n", typo).size() == 1);
    CHECK(typo.stop_input == StopMode::Nc);
}

int main() { return check::run_all("stop"); }
