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
                            "pin_uart_tx = 38\nmotor_uart_addr = 0\nmotor_stall_threshold = 80\n";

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
        if (setup.feeder.actuator == Actuator::Stepper) {
            board.tape_pocket_pin = 18;
            board.tape_step_pin = 7;
            board.tape_steps_per_mm = setup.feeder.steps_per_mm;
        } else {
            board.tape_pocket_pin = 18;
            board.tape_servo_pin = 7;
        }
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
    CHECK(refused(kWire + "port = 80\n", "port"));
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
    CHECK((r.board.driver.size()) == (static_cast<std::size_t>(40)));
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

TEST(the_motor_keeps_its_current_through_a_whole_advance_and_loses_it_when_stopped) {
    FeederRig r(kFeeder);
    r.run(2);
    r.order(kCmdAdvance, {8});  // 32 mm: about a second, sent in many pieces
    r.run(10);
    CHECK(r.machine.unit().state() == State::Advancing);
    CHECK(!r.board.outputs[15]);  // active low: still enabled between two pieces
    r.order(kCmdStop);
    r.run(3);
    CHECK(r.board.outputs[15]);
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
                "pin_step = 7\npin_dir = 8\npin_motor_enable = 15\npin_motor_diag = 16\npin_tension = 1\npin_tape = 17\npin_pocket = 18\npin_film = 21\n");
    CHECK(r.setup.ok());
    Frame f;
    f.addr = 3; f.cmd = kCmdPing; f.seq = 9;
    r.board.can_arriving = can_fragment(can_id_to(r.setup.feeder, 3), encode(f));
    r.run(1);
    CHECK(!r.board.can_sent.empty());
    CHECK(r.board.can_sent[0].id == can_id_from(r.setup.feeder, 3));
}

const std::string kI2cNode = "bus = i2c\npin_i2c_sda = 4\npin_i2c_scl = 5\n";
const std::string kSensors = "pin_tension = 1\npin_tape = 17\npin_pocket = 18\npin_film = 21\n";
const std::string kServo = "role = feeder\nfeeder_address = 1\nslots = 1\nactuator = servo\npin_servo = 7\n" + kWire + kSensors;

TEST(i2c_and_a_servo_need_their_pins_and_refuse_what_they_cannot_do) {
    CHECK(load_machine(kI2cNode, kToken).ok());
    CHECK(refused("bus = i2c\n", "pin_i2c_sda"));
    CHECK(refused("bus = i2c\n", "pin_i2c_scl"));
    CHECK(refused("bus = i2c\npin_i2c_sda = 4\npin_i2c_scl = 4\n", "pin_i2c_scl"));
    CHECK(refused(kI2cNode + "role = feeder\nslots = 2\nfeeder_address = 3\n", "feeder_address"));
    CHECK(load_machine(kServo, "").ok());
    CHECK(refused("role = feeder\nactuator = servo\n" + kWire, "pin_servo"));
    CHECK(refused(kServo + "retract_enabled = 1\n", "retract_enabled"));
    CHECK(refused(kServo + "servo_pulse_min_us = 2000\nservo_pulse_max_us = 2000\n", "servo_pulse_min_us"));
    CHECK(refused(kServo + "pin_tape = 7\n", "pin_tape"));
}

TEST(the_node_asks_its_feeders_over_the_two_lines_of_i2c) {
    TwinBoard board;
    board.i2c_sda_pin = 4;
    board.i2c_scl_pin = 5;
    const MachineSetup setup = load_machine(kI2cNode + "slots = 2\n", kToken);
    CHECK(setup.ok());
    board.feeders.emplace_back(UnitConfig::from(setup.feeder), static_cast<std::uint8_t>(1));
    CHECK(begin_chain(board, setup));
    NodeMachine machine(board, setup);
    machine.begin();
    CHECK(machine.node().controller().slot(1).online);
    CHECK(!machine.node().controller().slot(2).online);
    board.requests.push_back(post("POST /api/feeder/advance?slot=1"));
    machine.run_once();
    CHECK(board.answers[0].find("200 OK") != std::string::npos);
    CHECK((board.feeders[0].advances_done()) == (1ul));
    CHECK(board.outputs[4] && board.outputs[5]);  // both lines released
    CHECK(!board.i2c_writes.empty());
    CHECK((board.i2c_writes[0].first) == (0));  // the node says stop to all before anything else
    bool asked_its_feeder = false;
    for (const auto& write : board.i2c_writes) asked_its_feeder = asked_its_feeder || write.first == 16;
    CHECK(asked_its_feeder);
}

TEST(an_old_answer_that_waits_in_a_feeder_is_read_away) {
    TwinBoard board;
    board.i2c_sda_pin = 4;
    board.i2c_scl_pin = 5;
    const MachineSetup setup = load_machine(kI2cNode + "slots = 1\n", kToken);
    board.feeders.emplace_back(UnitConfig::from(setup.feeder), static_cast<std::uint8_t>(1));
    Frame old;
    old.addr = kAddrNode; old.cmd = kCmdPing | kReplyFlag; old.seq = 200; old.payload = {0, 0, 0, 0, 0, 4};
    board.i2c_answers[16] = encode(old);
    begin_chain(board, setup);
    NodeMachine machine(board, setup);
    machine.begin();
    CHECK(machine.node().controller().slot(1).online);
    CHECK(board.i2c_answers[16].empty());
}

TEST(a_clock_held_low_on_i2c_is_given_up_and_writes_nothing) {
    TwinBoard board;
    board.i2c_sda_pin = 4;
    board.i2c_scl_pin = 5;
    board.i2c_hold_clock = true;
    const MachineSetup setup = load_machine(kI2cNode + "slots = 1\n", kToken);
    board.feeders.emplace_back(UnitConfig::from(setup.feeder), static_cast<std::uint8_t>(1));
    begin_chain(board, setup);
    NodeMachine machine(board, setup);
    machine.begin();
    CHECK(!machine.node().controller().slot(1).online);
    CHECK(board.i2c_writes.empty());
}

TEST(a_feeder_on_i2c_takes_its_address_and_gives_its_answer_to_be_read) {
    FeederRig r("role = feeder\nbus = i2c\nfeeder_address = 3\nslots = 3\npin_i2c_sda = 4\npin_i2c_scl = 5\npin_step = 7\npin_dir = 8\npin_motor_enable = 15\npin_motor_diag = 16\n" + kSensors);
    CHECK(r.setup.ok());
    CHECK((r.board.slave_address) == (18));
    CHECK(r.board.slave_general_call);
    Frame f;
    f.addr = 3; f.cmd = kCmdPing; f.seq = 9;
    r.board.i2c_arriving = encode(f);
    r.run(1);
    CHECK((r.board.i2c_given.size()) == (static_cast<std::size_t>(1)));
    CHECK((static_cast<int>(r.board.i2c_given[0][4])) == (9));
    f.addr = kAddrAll; f.cmd = kCmdStop; f.seq = 10;
    r.board.i2c_arriving = encode(f);
    r.run(1);
    CHECK((r.board.i2c_given.size()) == (static_cast<std::size_t>(1)));  // an order to all is not answered
}

TEST(a_servo_gets_no_pulse_until_an_advance_and_none_after_it) {
    FeederRig r(kServo);
    r.run(5);
    CHECK(r.board.servo_pulses[7].empty());
    CHECK(r.board.pulses.empty());
    r.order(kCmdAdvance, {1});  // 4 mm at 9 degrees a mm: one stroke of 36 degrees
    r.run(5);
    CHECK((r.board.servo_pulses[7].size()) == (static_cast<std::size_t>(1)));
    CHECK((r.machine.unit().advances_done()) == (0ul));  // not counted while the horn is on its way
    r.run(1000);
    const std::vector<std::uint32_t> want = {1000, 1200, 1000, 0};
    CHECK(r.board.servo_pulses[7] == want);
    CHECK((r.machine.unit().advances_done()) == (1ul));
    CHECK(r.machine.unit().state() == State::Idle);
}

TEST(a_long_advance_is_made_in_several_strokes_and_the_pocket_is_looked_at_after_them) {
    FeederRig r(kServo);
    r.board.tape_pocket_pin = -1;
    r.board.inputs[18] = false;  // no pocket
    r.order(kCmdAdvance, {8});   // 32 mm: 288 degrees, four strokes of 72
    r.run(2500);                 // the four strokes are on their way: nothing has been judged yet
    CHECK(r.machine.unit().state() == State::Advancing);
    for (int i = 0; i < 4; ++i) {  // the node goes on asking while it waits, as it does on a real chain
        r.order(kCmdStatus);
        r.run(1000);
    }
    CHECK(r.machine.unit().fault() == Fault::NoPocket);
    CHECK((r.board.servo_pulses[7][1]) == (1400u));
    CHECK((r.board.servo_pulses[7].back()) == (0u));
}

TEST(a_servo_advance_whose_tape_does_not_move_is_not_counted) {
    FeederRig r(kServo);
    r.board.tape_pocket_pin = -1;  // the sensor goes on seeing the hole it was on
    r.order(kCmdSetCount, {0, 100});
    r.run(2);
    r.order(kCmdAdvance, {1});
    for (int i = 0; i < 8; ++i) {
        r.order(kCmdStatus);
        r.run(1000);
    }
    CHECK((r.machine.unit().advances_done()) == (0ul));
    CHECK((r.machine.unit().remaining()) == (100));
    CHECK(r.machine.unit().fault() == Fault::NoPocket);
}

TEST(a_stop_takes_the_pulse_off_the_servo) {
    FeederRig r(kServo);
    r.order(kCmdAdvance, {1});
    r.run(3);
    r.order(kCmdStop);
    r.run(3);
    CHECK((r.board.servo_pulses[7].back()) == (0u));
    CHECK((r.machine.unit().advances_done()) == (0ul));
}

TEST(a_servo_that_could_not_be_started_never_counts_an_advance) {
    TwinBoard board;
    board.servo_works = false;
    board.analog[1] = 2000;
    board.inputs[17] = board.inputs[18] = board.inputs[21] = true;
    const MachineSetup setup = load_machine(kServo, "");
    FeederMachine machine(board, setup);
    begin_chain(board, setup);
    machine.begin();
    Frame f;
    f.addr = 1; f.cmd = kCmdAdvance; f.seq = 1; f.payload = {1};
    board.arriving = encode(f);
    for (int i = 0; i < 1000; ++i) machine.run_once();
    CHECK((machine.unit().advances_done()) == (0ul));
    CHECK(board.servo_pulses[7].empty());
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
    CHECK(again.machine.config == "pin_rs485_tx = 4\npin_rs485_rx = 5\npin_rs485_de = 6" &&again.machine.token == "a-test-token");
}

TEST(a_stepper_feeder_without_the_stall_line_is_refused) {
    std::string text = kFeeder;
    text.erase(text.find("pin_motor_diag = 16\n"), std::string("pin_motor_diag = 16\n").size());
    CHECK(refused(text, "pin_motor_diag"));
    CHECK(refused(kFeeder + "motor_stall_threshold = 0\n", "motor_stall_threshold"));
}

TEST(the_driver_is_told_to_signal_a_stall_and_told_again_before_a_move) {
    bool threshold_of_speed = false;
    for (const motor_uart::Datagram& d : motor_uart::driver_setup(0, 16, 30, 80))
        if (d[2] == (0x14 | 0x80) && (d[3] | d[4] | d[5] | d[6]) != 0) threshold_of_speed = true;
    CHECK(threshold_of_speed);
    FeederRig r(kFeeder);
    r.run(2);
    const std::size_t at_start = r.board.driver.size();
    r.order(kCmdAdvance, {1});
    r.run(100);
    CHECK((r.board.driver.size()) == (2 * at_start));
}

TEST(a_tape_that_does_not_move_is_not_counted_as_advanced) {
    FeederRig r(kFeeder);
    r.board.tape_pocket_pin = -1;  // the sensor goes on seeing the hole it was on
    r.order(kCmdSetCount, {0, 100});
    r.run(2);
    r.order(kCmdAdvance, {4});
    r.run(400);
    CHECK((r.machine.unit().advances_done()) == (0ul));
    CHECK((r.machine.unit().remaining()) == (100));
    CHECK(r.machine.unit().fault() == Fault::NoPocket);
}

TEST(the_pocket_is_looked_at_after_the_last_step_at_every_speed) {
    for (int speed : {20, 30, 50, 100, 200}) {
        FeederRig r(kFeeder + "motion_mm_per_s = " + std::to_string(speed) + "\nmax_retries = 0\n");
        r.run(2);
        for (int i = 0; i < 20; ++i) {
            r.order(kCmdAdvance, {1});
            r.run(60);
        }
        CHECK((r.machine.unit().advances_done()) == (20ul));
        CHECK((r.board.pulses[7]) == (6400l));
        CHECK(r.machine.unit().fault() == Fault::None);
    }
}

TEST(a_stall_on_any_of_the_last_steps_holds_a_fault_and_keeps_the_count) {
    struct Jam : TwinBoard {
        long at = 0;
        void pulse(int pin, std::uint32_t period_us) override {
            TwinBoard::pulse(pin, period_us);
            if (pulses[pin] == at) inputs[16] = true;
        }
    };
    for (long at = 1251; at < 1280; at += 4) {
        Jam board;
        board.at = at;
        const MachineSetup setup = load_machine(kFeeder, "");
        board.analog[1] = 2000;
        board.inputs[16] = false;
        board.inputs[17] = board.inputs[18] = board.inputs[21] = true;
        board.tape_pocket_pin = 18;
        board.tape_step_pin = 7;
        begin_chain(board, setup);
        FeederMachine machine(board, setup);
        machine.begin();
        machine.run_once();
        Frame f;
        f.addr = 1; f.cmd = kCmdSetCount; f.seq = 1; f.payload = {0, 100};
        board.arriving = encode(f);
        machine.run_once();
        f.cmd = kCmdAdvance; f.seq = 2; f.payload = {4};
        board.arriving = encode(f);
        for (int i = 0; i < 100; ++i) machine.run_once();
        CHECK(machine.unit().fault() == Fault::Stall);
        CHECK((machine.unit().remaining()) == (100));
    }
}

TEST(a_tension_sensor_that_cannot_be_read_stops_the_feeder) {
    FeederRig r(kFeeder);
    r.board.analog.erase(1);  // the converter answers nothing from the start
    r.run(4);
    r.order(kCmdAdvance, {1});
    r.run(40);
    CHECK((r.board.pulses[7]) == (0l));
    CHECK(r.machine.unit().fault() == Fault::TensionUnreadable);

    FeederRig later(kFeeder);
    later.run(4);
    later.board.analog.erase(1);
    later.run(4);
    later.order(kCmdAdvance, {1});
    later.run(40);
    CHECK((later.board.pulses[7]) == (0l));
    CHECK(later.machine.unit().fault() == Fault::TensionUnreadable);
}

TEST(the_left_over_part_of_a_step_is_kept_for_the_next_advance) {
    FeederRig r(kFeeder + "steps_per_mm = 53.33\npocket_check = 0\n");
    r.run(2);
    for (int i = 0; i < 100; ++i) {
        r.order(kCmdAdvance, {1});
        r.run(60);
    }
    CHECK((r.machine.unit().advances_done()) == (100ul));
    CHECK(r.board.pulses[7] >= 21331 && r.board.pulses[7] <= 21332);  // 400 mm at 53.33 steps a mm
}

TEST(a_stop_is_not_answered_ok_when_no_feeder_confirms_it) {
    TwinBoard board;
    const MachineSetup setup = load_machine(kWire + "slots = 1\n", kToken);
    board.feeders.emplace_back(UnitConfig::from(setup.feeder), static_cast<std::uint8_t>(1));
    begin_chain(board, setup);
    NodeMachine machine(board, setup);
    machine.begin();
    board.requests.push_back(post("POST /api/feeder/stop"));
    machine.run_once();
    CHECK(board.answers[0].find("200 OK") != std::string::npos);
    board.feeders.clear();  // the line is cut
    board.requests.push_back(post("POST /api/feeder/stop"));
    machine.run_once();
    CHECK(board.answers[1].find("503") != std::string::npos);
    CHECK(board.answers[1].find("\"unconfirmed\":[1]") != std::string::npos);
    const std::size_t silent_from = board.sent.size();
    for (int i = 0; i < 200; ++i) machine.run_once();  // 2 s, less than link_lost_ms
    CHECK((board.sent.size()) == (silent_from));       // no greeting: a feeder that missed the order stops by itself
    board.requests.push_back(post("POST /api/feeder/advance?slot=1"));
    machine.run_once();
    CHECK(board.answers[2].find("stop_unconfirmed") != std::string::npos);
    for (int i = 0; i < 300; ++i) machine.run_once();
    CHECK(board.sent.size() > silent_from);
}

TEST(a_node_that_starts_or_is_about_to_restart_stops_the_chain) {
    TwinBoard board;
    const MachineSetup setup = load_machine(kWire + "slots = 1\n", kToken);
    board.feeders.emplace_back(UnitConfig::from(setup.feeder), static_cast<std::uint8_t>(1));
    begin_chain(board, setup);
    Frame order, reply;
    order.addr = 1; order.cmd = kCmdAdvance; order.seq = 1; order.payload = {8};
    board.feeders[0].handle(order, board.now_ms(), reply);
    CHECK(board.feeders[0].state() == State::Advancing);
    NodeMachine machine(board, setup);
    machine.begin();
    CHECK(board.feeders[0].state() == State::Idle);
    order.seq = 2;
    board.feeders[0].handle(order, board.now_ms(), reply);
    CHECK(board.feeders[0].state() == State::Advancing);
    machine.make_safe();
    CHECK(board.feeders[0].state() == State::Idle);
}

TEST(a_controller_of_can_that_went_off_the_bus_is_brought_back) {
    FeederRig r("role = feeder\nbus = can\nfeeder_address = 3\nslots = 3\npin_can_tx = 4\npin_can_rx = 5\n"
                "pin_step = 7\npin_dir = 8\npin_motor_enable = 15\npin_motor_diag = 16\npin_tension = 1\npin_tape = 17\npin_pocket = 18\npin_film = 21\n");
    r.board.can_off = true;
    r.run(2);
    CHECK((r.board.can_recoveries) == (1));
    CHECK(!r.board.can_off);

    TwinBoard board;
    const MachineSetup setup = load_machine("bus = can\npin_can_tx = 4\npin_can_rx = 5\nslots = 1\n", kToken);
    CHECK(setup.ok());
    begin_chain(board, setup);
    NodeMachine machine(board, setup);
    machine.begin();
    board.can_off = true;
    board.can_recovers = false;
    for (int i = 0; i < 100; ++i) machine.run_once();  // about a second off the bus
    CHECK(board.can_recoveries >= 2 && board.can_recoveries <= 5);  // the wait grows: not once a turn
    board.can_recovers = true;
    for (int i = 0; i < 200; ++i) machine.run_once();
    CHECK(!board.can_off);
    board.requests.push_back(post("GET /api/status"));
    machine.run_once();
    CHECK(board.answers.back().find("\"bus_recoveries\":0") == std::string::npos);
    CHECK(board.answers.back().find("\"bus_recoveries\":") != std::string::npos);
}

int main() { return check::run_all("machine"); }
