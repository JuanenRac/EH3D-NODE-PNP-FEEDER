// =============================================================================
// EH3D-NODE-PNP-FEEDER - tests/test_addressing.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-PNP-FEEDER - tests/test_addressing.cpp: the automatic addressing of the chain (the feeders get their address from the order of the chain) and the servo actuator on
// paper (millimetres to degrees, the limits and the strokes). Everything runs on the simulator with a fixed seed; no feeder, bus or servo exists yet.
#include <cmath>
#include <set>
#include <string>
#include <vector>

#include "../core/feeder_chain.hpp"
#include "../core/feeder_servo.hpp"
#include "../core/feeder_sim.hpp"
#include "check.hpp"

using namespace pnp_feeder;

namespace {

Settings auto_chain(int slots = 4) {
    Settings s;
    s.slots = slots;
    s.auto_address = true;
    return s;
}

struct Rig {
    Settings s;
    SimChain chain;
    Controller ctrl;
    explicit Rig(Settings in, std::uint32_t seed = 1) : s(in), chain(s, seed), ctrl(chain, s) {}
    SimUnit& u(int n) { return chain.unit(n); }
};

std::vector<std::uint8_t> one_frame(std::uint8_t addr, std::uint8_t cmd, std::uint8_t seq, std::vector<std::uint8_t> payload) {
    Frame f;
    f.addr = addr; f.cmd = cmd; f.seq = seq; f.payload = std::move(payload);
    return encode(f);
}

bool near(double a, double b) { return std::fabs(a - b) < 1e-6; }

}  // namespace

TEST(without_the_setting_the_address_of_a_feeder_is_its_slot_and_assign_and_release_do_nothing) {
    Settings s;
    s.slots = 3;
    Rig r(s);
    CHECK(!s.auto_address);
    CHECK(r.ctrl.discover() == 3);
    for (int n = 1; n <= 3; ++n) CHECK(r.u(n).unit.address() == n);
    CHECK(r.ctrl.enumerate() == 0);
    r.ctrl.broadcast(kCmdRelease);
    for (int n = 1; n <= 3; ++n) CHECK(r.u(n).unit.address() == n);
    Decoder d;
    d.push(r.chain.exchange(one_frame(kAddrUnassigned, kCmdAssign, 7, {1}), 20));
    Frame f;
    CHECK(!d.next(f));
}

TEST(the_feeders_get_their_address_in_the_order_of_the_chain) {
    Rig r(auto_chain(4));
    for (int n = 1; n <= 4; ++n) CHECK(!r.u(n).unit.assigned());
    CHECK(r.ctrl.discover() == 4);
    for (int n = 1; n <= 4; ++n) {
        CHECK(r.u(n).unit.address() == n);
        CHECK(r.ctrl.slot(n).online);
    }
    CHECK(r.ctrl.advance(3, 1).ok);
    CHECK(near(r.u(3).tape.pos_mm, 4.0) && near(r.u(2).tape.pos_mm, 0.0));
}

TEST(the_chain_stops_at_a_feeder_that_does_not_answer) {
    Rig r(auto_chain(4));
    r.u(2).silent = true;
    CHECK(r.ctrl.enumerate() == 1);
    CHECK(r.u(1).unit.address() == 1);
    CHECK(!r.u(3).unit.assigned() && !r.u(4).unit.assigned());
}

TEST(a_second_search_gives_the_same_order_again) {
    Rig r(auto_chain(5));
    CHECK(r.ctrl.discover() == 5);
    CHECK(r.ctrl.discover() == 5);
    for (int n = 1; n <= 5; ++n) CHECK(r.u(n).unit.address() == n);
}

TEST(an_address_out_of_range_is_refused_and_the_feeder_stays_without_one) {
    Rig r(auto_chain(2));
    for (std::uint8_t bad : {std::uint8_t(0), std::uint8_t(33), std::uint8_t(0xFE)}) {
        Decoder d;
        d.push(r.chain.exchange(one_frame(kAddrUnassigned, kCmdAssign, 9, {bad}), 20));
        Frame f;
        CHECK(d.next(f) && f.cmd == kCmdError && !f.payload.empty() && f.payload[0] == kErrBadArgument);
        CHECK(!r.u(1).unit.assigned());
    }
}

TEST(the_same_order_sent_again_is_answered_by_the_same_feeder_and_never_taken_by_the_next) {
    Rig r(auto_chain(3));
    for (int i = 0; i < 3; ++i) {
        Decoder d;
        d.push(r.chain.exchange(one_frame(kAddrUnassigned, kCmdAssign, 5, {1}), 20));
        Frame f;
        CHECK(d.next(f) && f.cmd == (kCmdAssign | kReplyFlag) && f.payload.size() == 1 && f.payload[0] == 1);
    }
    CHECK(r.u(1).unit.address() == 1);
    CHECK(!r.u(2).unit.assigned() && !r.u(3).unit.assigned());
}

TEST(a_release_stops_a_moving_feeder_and_leaves_it_without_an_address) {
    Rig r(auto_chain(2));
    CHECK(r.ctrl.discover() == 2);
    CHECK(r.ctrl.request(1, kCmdAdvance, {8}).ok);
    CHECK(r.u(1).unit.state() == State::Advancing);
    r.ctrl.broadcast(kCmdRelease);
    CHECK(r.u(1).unit.state() == State::Idle);
    CHECK(!r.u(1).unit.assigned() && !r.u(2).unit.assigned());
    CHECK(!r.ctrl.request(1, kCmdPing).ok);
}

TEST(a_noisy_bus_never_gives_two_feeders_the_same_address) {
    for (std::uint32_t seed = 1; seed <= 40; ++seed) {
        Rig r(auto_chain(6), seed);
        r.chain.drop_permille = 250;
        r.chain.corrupt_permille = 100;
        (void)r.ctrl.discover();
        std::set<int> seen;
        int in_a_row = 0;
        bool gap = false;
        for (int n = 1; n <= 6; ++n) {
            if (!r.u(n).unit.assigned()) { gap = true; continue; }
            CHECK(seen.insert(r.u(n).unit.address()).second);  // no address twice
            CHECK(r.u(n).unit.address() == n);                 // in the order of the chain
            CHECK(!gap);                                       // and with no feeder left without one in the middle
            ++in_a_row;
        }
        CHECK(in_a_row <= 6);
    }
}

TEST(automatic_addressing_works_on_can_and_is_refused_on_i2c) {
    Settings c = auto_chain(4);
    c.bus = BusKind::Can;
    Rig r(c);
    CHECK(r.ctrl.discover() == 4);
    for (int n = 1; n <= 4; ++n) CHECK(r.u(n).unit.address() == n);
    CHECK(can_id_to(c, kAddrUnassigned) == c.can_id_base + 33);
    CHECK(can_id_from(c, kAddrUnassigned) == c.can_id_base + 64);
    Settings s;
    CHECK(parse_settings("bus = i2c\nauto_address = 1\n", s).size() == 1);
    CHECK(!s.auto_address && s.bus == BusKind::I2c);
}

TEST(the_settings_of_the_addressing_and_the_servo_are_read_written_and_bounded) {
    Settings d;
    CHECK(!d.auto_address && d.servo_min_deg == 0.0 && d.servo_max_deg == 90.0);
    Settings s;
    CHECK(parse_settings("auto_address = 1\nservo_min_deg = 10\nservo_max_deg = 120\n", s).empty());
    CHECK(s.auto_address && s.servo_min_deg == 10.0 && s.servo_max_deg == 120.0);
    Settings back;
    CHECK(parse_settings(settings_text(s), back).empty());
    CHECK(back.auto_address && back.servo_min_deg == 10.0 && back.servo_max_deg == 120.0);
    Settings bad;
    CHECK(parse_settings("servo_min_deg = 100\nservo_max_deg = 50\n", bad).size() == 1);
    CHECK(bad.servo_min_deg == 0.0 && bad.servo_max_deg == 90.0);
    Settings far;
    CHECK(parse_settings("servo_max_deg = 200\n", far).size() == 1 && far.servo_max_deg == 90.0);
}

TEST(a_servo_feeder_moves_the_tape_by_degrees) {
    Settings s;
    s.actuator = Actuator::Servo;
    s.servo_deg_per_mm = 9.0;
    s.servo_min_deg = 0.0;
    s.servo_max_deg = 90.0;
    CHECK(near(servo_degrees_for_mm(4.0, s), 36.0));
    CHECK(near(servo_stroke_mm(s), 10.0));
    ServoPlan one = servo_plan(4.0, s);
    CHECK(one.ok && one.strokes == 1 && near(one.degrees_per_stroke, 36.0) && near(one.end_deg, 36.0));
    ServoPlan exact = servo_plan(10.0, s);
    CHECK(exact.ok && exact.strokes == 1 && near(exact.degrees_per_stroke, 90.0));
    ServoPlan many = servo_plan(32.0, s);  // eight pitches of 4 mm: four strokes of 8 mm
    CHECK(many.ok && many.strokes == 4 && near(many.degrees_per_stroke, 72.0) && many.end_deg <= s.servo_max_deg);
    CHECK(!servo_plan(0.0, s).ok && !servo_plan(-4.0, s).ok && !servo_plan(std::nan(""), s).ok);
    CHECK(near(servo_clamp(-5.0, s), 0.0) && near(servo_clamp(200.0, s), 90.0) && near(servo_clamp(45.0, s), 45.0));
    // every stroke of every advance the node can ask for stays inside the limits
    for (int pitch : {2, 4, 8, 12, 16})
        for (int count = 1; count <= 8; ++count) {
            ServoPlan p = servo_plan(static_cast<double>(pitch) * count, s);
            CHECK(p.ok && p.degrees_per_stroke <= s.servo_max_deg - s.servo_min_deg + 1e-9 && p.strokes * servo_stroke_mm(s) + 1e-9 >= pitch * count);
        }
}

int main() { return check::run_all("addressing"); }
