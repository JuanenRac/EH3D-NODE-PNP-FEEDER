// =============================================================================
// EH3D-NODE-PNP-FEEDER - core/feeder_twin.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// A board on a computer for core/feeder_machine.hpp: the pins are values in memory, the steps are counted, and the wire of the chain ends in feeders of core/ (when the board is
// the node) or in bytes that a test writes and reads (when the board is a feeder). Nothing here says anything about real hardware.
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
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

    std::uint32_t now_ms() const override { return static_cast<std::uint32_t>(clock_us_ / 1000u); }
    void sleep_ms(std::uint32_t ms) override {
        clock_us_ += static_cast<std::uint64_t>(ms) * 1000u;
        for (Unit& u : feeders) u.tick(now_ms(), ms, Sensors());
    }
    void wait_us(std::uint32_t us) override { clock_us_ += us; }
    void setup_output(int pin, bool level_high) override { outputs[pin] = level_high; }
    void setup_input(int pin, bool pull_up) override { inputs.emplace(pin, pull_up); }
    void write_digital(int pin, bool level_high) override { outputs[pin] = level_high; }
    bool read_digital(int pin) override {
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
    void serve(const std::function<std::string(const std::string&, std::uint32_t)>& answer) override {
        while (!requests.empty()) {
            const std::string raw = requests.front();
            requests.erase(requests.begin());
            answers.push_back(answer(raw, source));
        }
    }

private:
    std::uint64_t clock_us_ = 0;
    Decoder to_feeders_;
};

}  // namespace pnp_feeder
