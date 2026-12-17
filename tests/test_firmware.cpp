// =============================================================================
// EH3D-NODE-PNP-FEEDER - tests/test_firmware.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-PNP-FEEDER - tests/test_firmware.cpp: the layer between the pins and the rules of the node, run on simulated pins: the stepper driver counts its steps and stops on a stall,
// the sensors are read through a filter, the direction line of RS-485 is raised before the first byte and always released, and the bytes of an HTTP request reach the node.
#include <cmath>
#include <string>
#include <vector>

#include "../core/feeder_firmware.hpp"
#include "../core/feeder_sim.hpp"
#include "check.hpp"

using namespace pnp_feeder;

namespace {

struct SimStep : StepPort {
    bool enabled = false;
    bool forward = true;
    long pulses = 0;
    long jam_after = -1;  // the motor is held by the tape after this many pulses
    std::uint32_t last_period = 0;
    int enable_changes = 0;
    void set_enable(bool on) override { enabled = on; ++enable_changes; }
    void set_direction(bool f) override { forward = f; }
    void step(std::uint32_t period_us) override { ++pulses; last_period = period_us; }
    bool stalled() const override { return jam_after >= 0 && pulses >= jam_after; }
};

struct SimSensors : SensorPort {
    std::vector<int> tension;  // the samples that come, in turn
    std::size_t at = 0;
    std::vector<bool> stall;
    std::size_t sat = 0;
    bool pocket = true, tape = true, film = true;
    int tension_raw() override { const int v = tension.empty() ? 500 : tension[at % tension.size()]; ++at; return v; }
    bool pocket_raw() override { return pocket; }
    bool tape_raw() override { return tape; }
    bool film_raw() override { return film; }
    bool stall_raw() override { const bool v = stall.empty() ? false : static_cast<bool>(stall[sat % stall.size()]); ++sat; return v; }
};

struct SimSerial : SerialPort {
    std::vector<std::string> log;
    bool transmit = false;
    bool de_when_written = false;
    unsigned long waited_us = 0;
    void set_transmit(bool on) override { transmit = on; log.push_back(on ? "de_high" : "de_low"); }
    void write(const std::vector<std::uint8_t>& bytes) override { de_when_written = transmit; log.push_back("write" + std::to_string(bytes.size())); }
    void wait_us(std::uint32_t us) override { waited_us += us; log.push_back("wait"); }
};

bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }

}  // namespace

TEST(the_stepper_counts_the_steps_and_leaves_the_motor_free) {
    Settings s;  // 80 steps per mm, 20 mm a second
    SimStep port;
    StepperDriver d(port, s);
    const MoveResult r = d.move(4.0, true);
    CHECK(r.ok && r.steps == 320 && port.pulses == 320 && near(r.mm, 4.0));
    CHECK(port.forward && !port.enabled);          // it was turned on for the move and off after it
    CHECK(port.last_period == 625u);                // 1e6 / (20 mm/s * 80 steps/mm)
    CHECK(r.time_us == 320ul * 625ul);
    SimStep back;
    StepperDriver e(back, s);
    CHECK(e.move(1.0, false).ok && !back.forward);
}

TEST(a_distance_that_is_not_a_positive_number_or_is_too_long_sends_no_step) {
    Settings s;
    SimStep port;
    StepperDriver d(port, s);
    CHECK(std::string(d.move(0.0, true).why) == "bad_distance");
    CHECK(std::string(d.move(-1.0, true).why) == "bad_distance");
    CHECK(std::string(d.move(std::nan(""), true).why) == "bad_distance");
    CHECK(std::string(d.move(1e9, true).why) == "too_long");
    CHECK(port.pulses == 0 && port.enable_changes == 0);
}

TEST(a_stall_stops_the_move_and_says_how_far_the_tape_really_went) {
    Settings s;
    SimStep port;
    port.jam_after = 100;
    StepperDriver d(port, s);
    const MoveResult r = d.move(4.0, true);
    CHECK(!r.ok && r.stalled && std::string(r.why) == "stalled");
    CHECK(r.steps == 100 && near(r.mm, 100.0 / 80.0) && !port.enabled);
}

TEST(the_step_period_never_goes_below_the_fastest_the_drivers_take) {
    Settings s;
    s.steps_per_mm = 2000;
    s.motion_mm_per_s = 200;  // 400000 steps a second asked for
    SimStep port;
    StepperDriver d(port, s);
    CHECK(d.period_us() == kMinStepPeriodUs);
}

TEST(the_tension_is_the_median_and_a_noisy_reading_keeps_the_last_good_one) {
    SimSensors port;
    port.tension = {510, 600, 500, 505, 495};  // one spike among five
    SensorReader r(port, 5);
    CHECK(r.read().tension == 505 && !r.noisy());
    port.tension = {100, 900, 100, 900, 500};  // the samples are far apart: noise
    const Sensors s = r.read();
    CHECK(r.noisy() && s.tension == 505);
}

TEST(a_sample_out_of_range_is_thrown_away_and_counted) {
    SimSensors port;
    port.tension = {-1, 4000, 500, 502, 498};
    SensorReader r(port, 5);
    CHECK(r.read().tension == 500 && !r.noisy() && r.bad_samples() == 2);
    port.tension = {-1, -1, -1, 400, 400};  // most samples are bad: the last good one stays
    CHECK(r.read().tension == 500 && r.noisy());
}

TEST(the_switches_follow_the_majority_and_a_stall_needs_two_samples) {
    SimSensors port;
    port.stall = {true, false, false, false, false};  // one sample of five: not a stall
    SensorReader r(port, 5);
    CHECK(!r.read().stalled);
    port.sat = 0;
    port.stall = {true, true, false, false, false};
    CHECK(r.read().stalled);
    port.pocket = false;
    port.film = false;
    port.tape = false;
    const Sensors s = r.read();
    CHECK(!s.pocket_found && !s.film_clear && !s.tape_present);
}

TEST(the_direction_line_is_raised_before_the_first_byte_and_released_after_the_last_bit) {
    Settings s;
    SimSerial port;
    Rs485Driver d(port, s);  // 115200 baud, 100 us turnaround
    const std::vector<std::uint8_t> frame(10, 0x55);
    const SendResult r = d.send(frame);
    CHECK(r.ok && port.de_when_written);
    const std::vector<std::string> want = {"de_high", "wait", "write10", "wait", "de_low"};
    CHECK(port.log == want);
    CHECK(!port.transmit);
    CHECK(r.time_us == 100ul + d.frame_time_us(10) && d.frame_time_us(10) == 869ul);  // 100 bits at 115200 baud, rounded up
}

TEST(a_refused_frame_leaves_the_line_down_and_writes_nothing) {
    Settings s;
    SimSerial port;
    Rs485Driver d(port, s);
    CHECK(std::string(d.send({}).why) == "empty_frame");
    CHECK(std::string(d.send(std::vector<std::uint8_t>(static_cast<std::size_t>(kMaxFrameBytes) + 1, 0)).why) == "frame_too_long");
    CHECK(!port.transmit && !port.de_when_written);
    for (const std::string& e : port.log) CHECK(e == "de_low");
}

namespace {

struct NodeRig {
    Settings s;
    SimChain chain;
    Node node;
    NodeRig() : s(make()), chain(s, 3), node(s, chain) { node.start(); }
    static Settings make() { Settings x; x.slots = 3; x.token = "tok"; return x; }
};

}  // namespace

TEST(the_bytes_of_a_request_reach_the_node_and_its_answer_is_whole_http) {
    NodeRig r;
    const std::string out = serve_http(r.node, "GET /api/status HTTP/1.1\r\nHost: node\r\n\r\n");
    CHECK(out.rfind("HTTP/1.1 200 OK\r\n", 0) == 0);
    const std::size_t split = out.find("\r\n\r\n");
    CHECK(split != std::string::npos);
    const std::string body = out.substr(split + 4);
    CHECK(out.find("Content-Length: " + std::to_string(body.size()) + "\r\n") != std::string::npos);
    CHECK(body.find("\"slots\"") != std::string::npos);
    CHECK(body.find("tok") == std::string::npos);  // the token is never in an answer
}

TEST(the_token_is_taken_only_from_the_authorization_header) {
    NodeRig r;
    CHECK(serve_http(r.node, "GET /api/feeder?slot=1 HTTP/1.1\r\n\r\n").rfind("HTTP/1.1 401", 0) == 0);
    CHECK(serve_http(r.node, "GET /api/feeder?slot=1 HTTP/1.1\r\nAuthorization: Bearer tok\r\n\r\n").rfind("HTTP/1.1 200", 0) == 0);
    CHECK(serve_http(r.node, "GET /api/feeder?slot=1 HTTP/1.1\r\nauthorization:   bearer tok\r\n\r\n").rfind("HTTP/1.1 200", 0) == 0);  // the name and the word are not case-sensitive
    CHECK(serve_http(r.node, "GET /api/feeder?slot=1 HTTP/1.1\r\nAuthorization: Bearer tokk\r\n\r\n").rfind("HTTP/1.1 401", 0) == 0);
    CHECK(serve_http(r.node, "GET /api/feeder?slot=1 HTTP/1.1\r\nAuthorization: Basic tok\r\n\r\n").rfind("HTTP/1.1 401", 0) == 0);
    CHECK(serve_http(r.node, "GET /api/feeder?slot=1&token=tok HTTP/1.1\r\n\r\n").rfind("HTTP/1.1 401", 0) == 0);
}

TEST(a_request_that_is_too_long_cut_short_or_with_a_body_is_refused_with_its_status) {
    NodeRig r;
    CHECK(serve_http(r.node, std::string(kMaxRequestBytes + 1, 'a')).rfind("HTTP/1.1 413", 0) == 0);
    CHECK(serve_http(r.node, "GET /api/status HTTP/1.1\r\nHost: node").rfind("HTTP/1.1 400", 0) == 0);                     // no empty line yet
    CHECK(serve_http(r.node, "POST /api/feeder/stop HTTP/1.1\r\nContent-Length: 2\r\n\r\n{}").rfind("HTTP/1.1 400", 0) == 0);  // a body
    CHECK(serve_http(r.node, "GET /api/nothing HTTP/1.1\r\n\r\n").rfind("HTTP/1.1 404", 0) == 0);
    CHECK(serve_http(r.node, "POST /api/status HTTP/1.1\r\n\r\n").rfind("HTTP/1.1 405", 0) == 0);
}

TEST(the_settings_in_storage_are_read_and_a_text_that_cannot_be_read_gives_the_defaults) {
    const LoadedSettings none = load_settings("");
    CHECK(none.from_defaults && none.problems.empty());
    const LoadedSettings big = load_settings(std::string(9000, 'x'));
    CHECK(big.from_defaults);
    const LoadedSettings ok = load_settings("slots = 5\npitch_mm = 8\n");
    CHECK(!ok.from_defaults && ok.problems.empty() && ok.settings.slots == 5 && ok.settings.pitch_mm == 8);
    const LoadedSettings bad = load_settings("slots = 5\npitch_mm = 7\nnobody = 1\n");
    CHECK(!bad.from_defaults && bad.problems.size() == 2 && bad.settings.slots == 5);
    Settings s;
    s.token = "secret";
    CHECK(settings_text(s).find("secret") == std::string::npos);
}

int main() { return check::run_all("firmware"); }
