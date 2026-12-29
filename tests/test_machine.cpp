// =============================================================================
// EH3D-NODE-PNP-FEEDER - tests/test_machine.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The machine part of the firmware on the twin of the board (evidence = simulator).
#include <cstdint>
#include <string>
#include <vector>

#include "../core/feeder_twin.hpp"
#include "../core/node_config.hpp"
#include "check.hpp"

using namespace pnp_feeder;

namespace {

const char* const kToken = "machine-token-1";
const std::string kWire = "pin_rs485_tx = 4\npin_rs485_rx = 5\npin_rs485_de = 6\n";
const std::string kFeeder = "role = feeder\nfeeder_address = 1\nslots = 1\n" + kWire +
                            "pin_step = 7\npin_dir = 8\npin_motor_enable = 15\npin_motor_diag = 16\npin_tension = 1\npin_tape = 17\npin_pocket = 18\npin_film = 21\n"
                            "pin_uart_tx = 38\nmotor_uart_addr = 0\n";

bool refused(const std::string& text, const std::string& key) {
    for (const Problem& p : load_machine(text, kToken).problems)
        if (p.key == key) return true;
    return false;
}

std::string post(const std::string& line, bool with_token = true) {
    return line + " HTTP/1.1\r\n" + (with_token ? std::string("Authorization: Bearer ") + kToken + "\r\n" : std::string()) + "\r\n";
}

/// A feeder of the chain over the twin, with its tape in order.
struct FeederRig {
    TwinBoard board;
    MachineSetup setup;
    FeederMachine machine;
    explicit FeederRig(const std::string& text) : setup(load_machine(text, "")), machine(board, setup) {
        board.analog[1] = 2000;
        board.inputs[16] = false;
        board.inputs[17] = true;
        board.inputs[18] = true;
        board.inputs[21] = true;
        begin_chain(board, setup);
        machine.begin();
    }
    void order(std::uint8_t cmd, const std::vector<std::uint8_t>& payload = {}, std::uint8_t addr = 1) {
        Frame f;
        f.addr = addr; f.cmd = cmd; f.seq = ++seq; f.payload = payload;
        const std::vector<std::uint8_t> bytes = encode(f);
        board.arriving.insert(board.arriving.end(), bytes.begin(), bytes.end());
    }
    void run(int turns) {
        for (int i = 0; i < turns; ++i) machine.run_once();
    }
    std::uint8_t seq = 0;
};

}  // namespace

TEST(with_no_pin_named_the_machine_part_is_not_started) {
    CHECK(!load_machine("", kToken).ok());
    CHECK(refused("", "pin_rs485_tx"));
    CHECK(refused("role = feeder\n" + kWire, "pin_step"));
    CHECK(refused("role = feeder\n" + kWire, "pin_tape"));
}

TEST(a_complete_text_of_each_role_is_accepted) {
    CHECK(load_machine(kWire, kToken).ok());
    CHECK(load_machine(kFeeder, "").ok());
    CHECK((static_cast<int>(load_machine(kWire, kToken).feeder.port)) == (static_cast<int>(kDefaultMachinePort)));
}

TEST(a_reserved_pin_a_pin_named_twice_and_a_wrong_line_are_refused) {
    CHECK(refused("pin_rs485_tx = 19\npin_rs485_rx = 5\npin_rs485_de = 6\n", "pin_rs485_tx"));
    CHECK(refused("pin_rs485_tx = 4\npin_rs485_rx = 4\npin_rs485_de = 6\n", "pin_rs485_rx"));
    CHECK(refused(kWire + "nonsense\n", "config"));
    CHECK(refused(kWire + "bus = i2c\n", "bus"));
    CHECK(refused(kWire + "port = 80\n", "port"));
    CHECK(refused(kFeeder + "actuator = servo\n", "actuator"));
    CHECK(!load_machine(kWire, "short").ok());
}

TEST(the_node_asks_its_feeders_and_answers_the_network) {
    TwinBoard board;
    const MachineSetup setup = load_machine(kWire + "slots = 2\n", kToken);
    CHECK(setup.ok());
    board.feeders.emplace_back(UnitConfig::from(setup.feeder), static_cast<std::uint8_t>(1));
    CHECK(begin_chain(board, setup));
    CHECK(board.outputs.count(6) == 1 && !board.outputs[6]);
    NodeMachine machine(board, setup);
    machine.begin();
    CHECK(machine.node().controller().slot(1).online);
    CHECK(!machine.node().controller().slot(2).online);
    board.requests.push_back(post("POST /api/feeder/advance?slot=1"));
    machine.run_once();
    CHECK((board.answers.size()) == (static_cast<std::size_t>(1)));
    CHECK(board.answers[0].find("200 OK") != std::string::npos);
    CHECK((board.feeders[0].advances_done()) == (1ul));
    CHECK(!board.outputs[6]);  // the line is released after every frame
}

TEST(an_order_without_the_token_moves_nothing) {
    TwinBoard board;
    const MachineSetup setup = load_machine(kWire + "slots = 1\n", kToken);
    board.feeders.emplace_back(UnitConfig::from(setup.feeder), static_cast<std::uint8_t>(1));
    begin_chain(board, setup);
    NodeMachine machine(board, setup);
    machine.begin();
    board.requests.push_back(post("POST /api/feeder/advance?slot=1", false));
    machine.run_once();
    CHECK(board.answers[0].find("401") != std::string::npos);
    CHECK((board.feeders[0].advances_done()) == (0ul));
}

TEST(a_stop_button_on_its_pin_holds_the_node) {
    TwinBoard board;
    const MachineSetup setup = load_machine(kWire + "stop_input = nc\nstop_pin = 9\n", kToken);
    CHECK(setup.ok() == !eh3d::board::kHasEthernet);  // 9 is a pin of the cable chip on s3-eth
    board.inputs[9] = true;
    NodeMachine machine(board, setup);
    machine.begin();
    CHECK(machine.node().safe());
}

TEST(a_feeder_starts_with_its_motor_off_and_sets_its_driver) {
    FeederRig r(kFeeder);
    CHECK(r.board.outputs[15]);  // active low: disabled
    CHECK((r.board.driver.size()) == (static_cast<std::size_t>(32)));
    r.run(20);
    CHECK((r.board.pulses[7]) == (0l));
}

TEST(an_advance_over_the_wire_sends_the_steps_of_one_pitch) {
    FeederRig r(kFeeder);
    r.run(2);
    r.order(kCmdAdvance, {1});
    r.run(100);
    CHECK((r.board.pulses[7]) == (320l));  // 4 mm at 80 steps a mm
    CHECK(r.machine.unit().state() == State::Idle);
    CHECK(r.board.outputs[15]);
    Decoder d;
    d.push(r.board.sent);
    Frame reply;
    CHECK(d.next(reply));
    CHECK((static_cast<int>(reply.addr)) == (static_cast<int>(kAddrNode)));
}

TEST(a_stall_of_the_motor_holds_a_fault) {
    FeederRig r(kFeeder);
    r.run(2);
    r.board.inputs[16] = true;
    r.order(kCmdAdvance, {2});
    r.run(20);
    CHECK((r.board.pulses[7]) == (0l));
    CHECK(r.machine.unit().fault() == Fault::Stall);
}

TEST(a_silent_node_stops_a_feeder) {
    FeederRig r(kFeeder);
    r.order(kCmdPing);
    r.run(2);
    r.board.sleep_ms(4000);
    r.run(2);
    CHECK(r.machine.unit().state() == State::Safe);
}

TEST(a_feeder_on_can_answers_on_its_own_identifier) {
    FeederRig r("role = feeder\nbus = can\nfeeder_address = 3\nslots = 3\npin_can_tx = 4\npin_can_rx = 5\n"
                "pin_step = 7\npin_dir = 8\npin_motor_enable = 15\npin_tension = 1\npin_tape = 17\npin_pocket = 18\npin_film = 21\n");
    CHECK(r.setup.ok());
    Frame f;
    f.addr = 3; f.cmd = kCmdPing; f.seq = 9;
    r.board.can_arriving = can_fragment(can_id_to(r.setup.feeder, 3), encode(f));
    r.run(1);
    CHECK(!r.board.can_sent.empty());
    CHECK((static_cast<int>(r.board.can_sent[0].id), static_cast<int>(can_id_from(r.setup.feeder) == (3))));
}

TEST(the_bytes_for_the_driver_of_a_feeder_carry_their_check) {
    const motor_uart::Datagram d = motor_uart::write_datagram(1, motor_uart::kRegChopconf, 0x01020304u);
    CHECK((static_cast<int>(d[0])) == (0x05));
    CHECK((static_cast<int>(d[2])) == (0x6C | 0x80));
    CHECK(d[7] == motor_uart::crc8(d.data(), 7));
}

TEST(the_settings_of_the_panel_keep_the_machine_off_and_never_give_its_token_back) {
    namespace config = eh3d::config;
    config::Settings s = config::default_settings("a1b2c3");
    CHECK(!s.machine.enabled);
    // a new node on Wi-Fi has no way in yet, and load() refuses any document until it has one
    s.sta.enabled = true;
    s.sta.ssid = "workshop";
    s.sta.password = "sample-passphrase";
    config::Settings out;
    config::Problems problems;
    CHECK(!config::load("{\"machine\":{\"enabled\":true}}", s, out, problems));
    CHECK(!config::load("{\"machine\":{\"config\":\"pin_rs485_tx = 19\"}}", s, out, problems));
    problems.clear();   // load() adds to the list, so each call that is expected to work starts with an empty one
    CHECK(config::load("{\"machine\":{\"enabled\":true,\"token\":\"a-test-token\",\"config\":\"pin_rs485_tx = 4\\npin_rs485_rx = 5\\npin_rs485_de = 6\"}}", s, out, problems));
    CHECK(out.machine.enabled);
    CHECK(config::to_json(out, false).find("a-test-token") == std::string::npos);
    CHECK(config::to_json(out, false).find("\"token_set\":true") != std::string::npos);
    config::Settings again;
    CHECK(config::load(config::to_json(out, true), s, again, problems));
    CHECK(again.machine.config == "pin_rs485_tx = 4\\npin_rs485_rx = 5\\npin_rs485_de = 6" && again.machine.token == "a-test-token");
}

int main() { return check::run_all("machine"); }
