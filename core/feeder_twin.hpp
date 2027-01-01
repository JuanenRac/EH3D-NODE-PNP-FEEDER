// =============================================================================
// EH3D-NODE-PNP-FEEDER - core/feeder_twin.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// A board on a computer for core/feeder_machine.hpp: the pins are values in memory, the steps are counted, and the wire of the chain ends in feeders of core/ (when the board is
// the node) or in bytes that a test writes and reads (when the board is a feeder). Nothing here says anything about real hardware.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "feeder_machine.hpp"

namespace pnp_feeder {

class TwinBoard : public BoardPort {
public:
    std::map<int, bool> outputs;        // pins set up as outputs and their level
    std::map<int, bool> inputs;         // the level a test puts on an input
    std::map<int, long> pulses;         // the steps sent on each step pin
    std::map<int, int> analog;          // 0..4095
    std::vector<std::uint8_t> driver;   // bytes to the drivers
    std::vector<std::uint8_t> sent;     // bytes on the RS-485 line
    std::vector<std::uint8_t> arriving; // bytes waiting on the RS-485 line
    std::vector<CanFrame> can_sent, can_arriving;
    std::vector<Unit> feeders;          // the far end when the board is the node
    std::vector<std::string> requests, answers;
    std::uint32_t source = 0xC0A80001;
    bool can_off = false;
    bool can_recovers = true;  // whether asking the controller to come back is enough
    int can_recoveries = 0;
    // I2C: as the node, the test names the two pins and the feeders sit at i2c_base + address - 1; as a feeder, the test writes i2c_arriving and reads i2c_given
    int i2c_sda_pin = -1, i2c_scl_pin = -1, i2c_base = 16;
    bool i2c_hold_clock = false;  // somebody holds SCL low
    std::map<int, std::vector<std::uint8_t>> i2c_answers;                       // waiting in each feeder to be read
    std::vector<std::pair<int, std::vector<std::uint8_t>>> i2c_writes;          // address and bytes of every write that was stopped
    std::vector<std::uint8_t> i2c_arriving;
    std::vector<std::vector<std::uint8_t>> i2c_given;
    int slave_address = -1;
    bool slave_general_call = false;
    bool servo_works = true;
    // the tape under the pocket sensor, moved by the pulses of the step pin (off while tape_pocket_pin is -1): a hole every pitch, seen within the window
    int tape_pocket_pin = -1, tape_step_pin = -1;
    double tape_steps_per_mm = 80.0, tape_pitch_mm = 4.0, tape_window_mm = 0.4;
    long tape_held_at = -1;  // the pulse at which the tape stops following the motor (-1: it follows)
    int tape_servo_pin = -1;  // for a tape pushed by a servo instead of a motor: no hole is seen while the horn is away from its low end
    std::map<int, std::vector<std::uint32_t>> servo_pulses;                     // every pulse width set on each pin (0: none)

    std::uint32_t now_ms() const override { return static_cast<std::uint32_t>(clock_us_ / 1000u); }
    void sleep_ms(std::uint32_t ms) override {
        clock_us_ += static_cast<std::uint64_t>(ms) * 1000u;
        for (Unit& u : feeders) u.tick(now_ms(), ms, Sensors());
    }
    void wait_us(std::uint32_t us) override { clock_us_ += us; }
    void setup_output(int pin, bool level_high) override { outputs[pin] = level_high; }
    void setup_input(int pin, bool pull_up) override { inputs.emplace(pin, pull_up); }
    void write_digital(int pin, bool level_high) override {
        const bool sda_before = line(i2c_sda_pin), scl_before = line(i2c_scl_pin);
        outputs[pin] = level_high;
        if (i2c_sda_pin < 0 || (pin != i2c_sda_pin && pin != i2c_scl_pin)) return;
        const bool sda = line(i2c_sda_pin), scl = line(i2c_scl_pin);
        if (scl_before && scl && sda_before && !sda) { wire_ = Wire::Address; bits_ = 0; byte_ = 0; written_.clear(); }   // start
        else if (scl_before && scl && !sda_before && sda) wire_stop();
        else if (!scl_before && scl) wire_rise();
        else if (scl_before && !scl) wire_fall();
    }
    bool read_digital(int pin) override {
        if (pin >= 0 && (pin == i2c_sda_pin || pin == i2c_scl_pin)) return line(pin);
        if (pin >= 0 && pin == tape_pocket_pin) {
            if (tape_servo_pin >= 0) {
                const std::vector<std::uint32_t>& widths = servo_pulses[tape_servo_pin];
                return widths.empty() || widths.back() <= 1000u;  // 1000 us: the low end of the default settings, 0: no pulse
            }
            long n = pulses.count(tape_step_pin) != 0 ? pulses[tape_step_pin] : 0;
            if (tape_held_at >= 0 && n > tape_held_at) n = tape_held_at;
            const double at = std::fmod(static_cast<double>(n) / tape_steps_per_mm, tape_pitch_mm);
            return std::min(at, tape_pitch_mm - at) <= tape_window_mm;
        }
        const auto in = inputs.find(pin);
        if (in != inputs.end()) return in->second;
        return outputs[pin];
    }
    int read_analog(int pin) override { return analog.count(pin) != 0 ? analog[pin] : -1; }
    void pulse(int step_pin, std::uint32_t period_us) override { ++pulses[step_pin]; clock_us_ += period_us; }
    void serial_begin(int, int, int) override {}
    void serial_flush_input() override { arriving.clear(); }
    void serial_write(const std::uint8_t* data, std::size_t length) override {
        sent.insert(sent.end(), data, data + length);
        to_feeders_.push(data, length);
        Frame request;
        while (to_feeders_.next(request)) {
            for (Unit& u : feeders) {
                Frame reply;
                if (!u.handle(request, now_ms(), reply)) continue;
                const std::vector<std::uint8_t> bytes = encode(reply);
                arriving.insert(arriving.end(), bytes.begin(), bytes.end());
            }
        }
    }
    std::vector<std::uint8_t> serial_read(std::uint32_t wait_ms) override {
        std::vector<std::uint8_t> out;
        out.swap(arriving);
        if (out.empty()) sleep_ms(wait_ms);
        return out;
    }
    void driver_line_begin(int, int) override {}
    void driver_line_write(const std::uint8_t* data, std::size_t length) override { driver.insert(driver.end(), data, data + length); }
    bool can_begin(int, int, int) override { return true; }
    bool can_transmit(const CanFrame& frame) override { can_sent.push_back(frame); return !can_off; }
    bool can_receive(CanFrame& frame, std::uint32_t) override {
        if (can_arriving.empty()) return false;
        frame = can_arriving.front();
        can_arriving.erase(can_arriving.begin());
        return true;
    }
    bool can_bus_off() override { return can_off; }
    void can_recover() override {
        ++can_recoveries;
        if (can_recovers) can_off = false;
    }
    void setup_open_drain(int pin) override { outputs[pin] = true; }
    bool i2c_slave_begin(int, int, int address, bool general_call) override {
        slave_address = address;
        slave_general_call = general_call;
        return true;
    }
    std::vector<std::uint8_t> i2c_slave_take(std::uint32_t wait_ms) override {
        std::vector<std::uint8_t> out;
        out.swap(i2c_arriving);
        if (out.empty() && wait_ms > 0) sleep_ms(wait_ms);
        return out;
    }
    void i2c_slave_give(const std::vector<std::uint8_t>& bytes) override { i2c_given.push_back(bytes); }
    bool servo_begin(int pin) override { servo_pulses[pin]; return servo_works; }
    void servo_pulse(int pin, std::uint32_t pulse_us) override { servo_pulses[pin].push_back(pulse_us); }
    void serve(const std::function<std::string(const std::string&, std::uint32_t)>& answer) override {
        while (!requests.empty()) {
            const std::string raw = requests.front();
            requests.erase(requests.begin());
            answers.push_back(answer(raw, source));
        }
    }

private:
    // ------------------------------------------------------------------------- the two lines of I2C, bit by bit, with the feeders of the chain at the other end
    enum class Wire { Idle, Address, Write, Read };

    bool line(int pin) const {
        const auto out = outputs.find(pin);
        const bool master = out == outputs.end() || out->second;
        if (pin == i2c_scl_pin) return master && !i2c_hold_clock;
        return master && slave_sda_;
    }
    bool present(int address) const {
        for (const Unit& u : feeders)
            if (i2c_base + u.address() - 1 == address) return true;
        return false;
    }
    void wire_rise() {
        if (wire_ == Wire::Idle) return;
        if (wire_ == Wire::Read) {
            if (++bits_ == 9) acked_ = !line(i2c_sda_pin);
        } else if (bits_ < 8) {
            byte_ = static_cast<std::uint8_t>((byte_ << 1) | (line(i2c_sda_pin) ? 1 : 0));
            ++bits_;
        }
    }
    void drive_bit() { slave_sda_ = ((byte_ >> (7 - bits_)) & 1) != 0; }
    void next_byte() {
        std::vector<std::uint8_t>& waiting = i2c_answers[target_];
        byte_ = waiting.empty() ? 0xFF : waiting.front();
        if (!waiting.empty()) waiting.erase(waiting.begin());
        bits_ = 0;
        drive_bit();
    }
    void wire_fall() {
        if (wire_ == Wire::Idle) return;
        if (wire_ == Wire::Read) {
            if (bits_ < 8) drive_bit();
            else if (bits_ == 8) slave_sda_ = true;
            else if (acked_) next_byte();
            else wire_ = Wire::Idle;
            return;
        }
        if (bits_ == 8) {  // the ninth clock: acknowledge
            if (wire_ == Wire::Address) {
                target_ = byte_ >> 1;
                reading_ = (byte_ & 1) != 0;
                heard_ = target_ == 0 || present(target_);
            } else {
                written_.push_back(byte_);
            }
            slave_sda_ = !heard_;
            bits_ = 9;
        } else if (bits_ == 9) {
            slave_sda_ = true;
            bits_ = 0;
            byte_ = 0;
            if (wire_ == Wire::Address) {
                if (!heard_) wire_ = Wire::Idle;
                else if (reading_) { wire_ = Wire::Read; next_byte(); }
                else wire_ = Wire::Write;
            }
        }
    }
    void wire_stop() {
        if (wire_ == Wire::Write && !written_.empty()) {
            i2c_writes.push_back({target_, written_});
            Decoder d;
            d.push(written_);
            Frame request;
            while (d.next(request)) {
                for (Unit& u : feeders) {
                    const int address = i2c_base + u.address() - 1;
                    Frame reply;
                    if ((target_ != 0 && target_ != address) || !u.handle(request, now_ms(), reply)) continue;
                    const std::vector<std::uint8_t> bytes = encode(reply);
                    i2c_answers[address].insert(i2c_answers[address].end(), bytes.begin(), bytes.end());
                }
            }
        }
        wire_ = Wire::Idle;
        slave_sda_ = true;
    }

    Wire wire_ = Wire::Idle;
    int bits_ = 0, target_ = 0;
    std::uint8_t byte_ = 0;
    bool slave_sda_ = true, reading_ = false, heard_ = false, acked_ = false;
    std::vector<std::uint8_t> written_;
    std::uint64_t clock_us_ = 0;
    Decoder to_feeders_;
};

}  // namespace pnp_feeder
