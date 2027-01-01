// =============================================================================
// EH3D-NODE-PNP-FEEDER - core/feeder_machine.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The machine part of the firmware, without the chip: which pin does what (settings, none named at the start), and the loops that join the logic of core/ to the pins of a board.
// The board is one of two things: the node at the head of the chain (it takes the orders of the network and talks to the feeders) or one feeder of the chain (it moves its motor
// and reads its sensors). The board gives a BoardPort (main/machine_board.cpp on the ESP32-S3, core/feeder_twin.hpp on a computer). The conservative rules:
//   - the machine part is off until a person switches it on, and a settings text with any problem drives nothing at all;
//   - a pin that the board or the chip uses, a boot or strapping pin, or a pin named twice is refused;
//   - a feeder is not started without its motor and its sensors: a sensor that is not wired is never taken as good;
//   - the chain runs on RS-485, CAN or I2C. On I2C the node is the master and drives both lines open drain over two pins (the lines need their own pull-up resistors); a feeder
//     is a slave with its address in its settings, on the I2C controller of the chip;
//   - a servo gets no pulse at power-up, moves only during an advance, gets no pulse again when the move ends or is stopped, and cannot retract.
// Nothing here has run on a board.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "board.hpp"
#include "feeder_firmware.hpp"
#include "feeder_servo.hpp"
#include "motor_uart.hpp"

namespace pnp_feeder {

constexpr std::uint16_t kDefaultMachinePort = 8080;  // the panel of the node owns 80 and 443
constexpr std::size_t kMaxMachineText = 4096;
constexpr std::uint32_t kMaxTickMs = 10;             // a feeder never moves more than this much time of tape in one turn of its loop: less than the node waits for an answer

enum class Role { Node, Feeder };

struct MachinePins {
    int rs485_tx = -1, rs485_rx = -1, rs485_de = -1;
    int can_tx = -1, can_rx = -1;
    int i2c_sda = -1, i2c_scl = -1;
    // a feeder only
    int servo = -1;                         // the signal of a servo (actuator = servo)
    int servo_pulse_min_us = 1000;          // the pulse at 0 degrees
    int servo_pulse_max_us = 2000;          // the pulse at 180 degrees
    int servo_settle_ms = 300;              // the time given to the horn to reach each end of a stroke
    int step = -1, dir = -1, motor_enable = -1, motor_diag = -1, uart_tx = -1;
    int tension = -1, pocket = -1, tape = -1, film = -1, led = -1, chain_in = -1, chain_out = -1;
    int motor_uart_addr = -1;  // 0..3: the address of the driver on its serial line; -1: the driver is not set over it
    bool motor_enable_active_low = true;
    bool dir_invert = false;
    bool pocket_active_low = false, tape_active_low = false, film_active_low = false;
    int motor_uart_baud = 115200;
    int motor_current_pct = 30;
    int motor_microsteps = 16;
    int motor_stall_threshold = 0;
    int feeder_address = 0;  // 1..32 (0: none; with auto_address the node gives it)
};

struct MachineSetup {
    Role role = Role::Node;
    Settings feeder;
    MachinePins pins;
    std::vector<Problem> problems;
    bool ok() const { return problems.empty(); }
};

namespace detail {

/// Reads one key of the machine part. False when the key is not one of them.
inline bool machine_key(const std::string& key, const std::string& v, MachineSetup& m) {
    std::vector<Problem>& out = m.problems;
    MachinePins& p = m.pins;
    const std::pair<const char*, int*> pins[] = {
        {"pin_rs485_tx", &p.rs485_tx}, {"pin_rs485_rx", &p.rs485_rx}, {"pin_rs485_de", &p.rs485_de}, {"pin_can_tx", &p.can_tx}, {"pin_can_rx", &p.can_rx},
        {"pin_i2c_sda", &p.i2c_sda}, {"pin_i2c_scl", &p.i2c_scl}, {"pin_servo", &p.servo},
        {"pin_step", &p.step}, {"pin_dir", &p.dir}, {"pin_motor_enable", &p.motor_enable}, {"pin_motor_diag", &p.motor_diag}, {"pin_uart_tx", &p.uart_tx},
        {"pin_tension", &p.tension}, {"pin_pocket", &p.pocket}, {"pin_tape", &p.tape}, {"pin_film", &p.film}, {"pin_led", &p.led},
        {"pin_chain_in", &p.chain_in}, {"pin_chain_out", &p.chain_out}};
    for (const std::pair<const char*, int*>& pin : pins) {
        if (key != pin.first) continue;
        long long n = 0;
        if (cfg::parse_int(v, -1, kMaxPin, n)) *pin.second = static_cast<int>(n); else out.push_back({key, "out_of_range"});
        return true;
    }
    if (key == "role") {
        if (v == "node") m.role = Role::Node; else if (v == "feeder") m.role = Role::Feeder; else out.push_back({key, "bad_value"});
    } else if (key == "motor_enable_active_low") set_bool(key, v, p.motor_enable_active_low, out);
    else if (key == "dir_invert") set_bool(key, v, p.dir_invert, out);
    else if (key == "pocket_active_low") set_bool(key, v, p.pocket_active_low, out);
    else if (key == "tape_active_low") set_bool(key, v, p.tape_active_low, out);
    else if (key == "film_active_low") set_bool(key, v, p.film_active_low, out);
    else if (key == "motor_uart_addr") { long long n = 0; if (cfg::parse_int(v, -1, motor_uart::kMaxAddress, n)) p.motor_uart_addr = static_cast<int>(n); else out.push_back({key, "out_of_range"}); }
    else if (key == "motor_uart_baud") set_int(key, v, 9600, 500000, p.motor_uart_baud, out);
    else if (key == "motor_current_pct") set_int(key, v, 1, 80, p.motor_current_pct, out);
    else if (key == "motor_microsteps") { long long n = 0; if (cfg::parse_int(v, 1, 256, n) && motor_uart::mres_code(static_cast<int>(n)) >= 0) p.motor_microsteps = static_cast<int>(n); else out.push_back({key, "bad_value"}); }
    else if (key == "motor_stall_threshold") set_int(key, v, 0, 255, p.motor_stall_threshold, out);
    else if (key == "feeder_address") set_int(key, v, 0, 32, p.feeder_address, out);
    else if (key == "servo_pulse_min_us") set_int(key, v, 500, 2500, p.servo_pulse_min_us, out);
    else if (key == "servo_pulse_max_us") set_int(key, v, 500, 2500, p.servo_pulse_max_us, out);
    else if (key == "servo_settle_ms") set_int(key, v, 50, 2000, p.servo_settle_ms, out);
    else return false;
    return true;
}

}  // namespace detail

/// Every pin that the settings name for the role, with the key that names it.
inline std::vector<std::pair<std::string, int>> named_pins(const MachineSetup& m) {
    const MachinePins& p = m.pins;
    std::vector<std::pair<std::string, int>> out;
    auto add = [&](const char* key, int pin) { if (pin >= 0) out.emplace_back(key, pin); };
    if (m.feeder.bus == BusKind::Can) {
        add("pin_can_tx", p.can_tx);
        add("pin_can_rx", p.can_rx);
    } else if (m.feeder.bus == BusKind::I2c) {
        add("pin_i2c_sda", p.i2c_sda);
        add("pin_i2c_scl", p.i2c_scl);
    } else {
        add("pin_rs485_tx", p.rs485_tx);
        add("pin_rs485_rx", p.rs485_rx);
        add("pin_rs485_de", p.rs485_de);
    }
    if (m.role == Role::Node) {
        if (m.feeder.stop_input == StopMode::Nc) add("stop_pin", m.feeder.stop_pin);
        return out;
    }
    if (m.feeder.actuator == Actuator::Servo) {
        add("pin_servo", p.servo);
    } else {
        add("pin_step", p.step);
        add("pin_dir", p.dir);
        add("pin_motor_enable", p.motor_enable);
        add("pin_motor_diag", p.motor_diag);
        add("pin_uart_tx", p.uart_tx);
    }
    add("pin_tension", p.tension);
    add("pin_pocket", p.pocket);
    add("pin_tape", p.tape);
    add("pin_film", p.film);
    add("pin_led", p.led);
    add("pin_chain_in", p.chain_in);
    add("pin_chain_out", p.chain_out);
    return out;
}

/// A pin that the machine may be given on this board: not one of the flash, the PSRAM, the USB or the Ethernet, and not a boot or strapping pin.
inline bool machine_pin_allowed(int pin) {
    const eh3d::board::PinInfo info = eh3d::board::pin_info(pin);
    const std::string note = info.note;
    return info.use != eh3d::board::PinUse::kReserved && note != "boot" && note != "strapping";
}

/// Reads the text of the machine settings (the lines of feeder.cfg plus the pins) and the token, which is kept apart. Any problem means that nothing may be driven.
inline MachineSetup load_machine(const std::string& text, const std::string& token) {
    MachineSetup m;
    m.feeder.port = kDefaultMachinePort;
    if (text.size() > kMaxMachineText) { m.problems.push_back({"config", "out_of_range"}); return m; }
    std::string rest;
    std::size_t pos = 0;
    while (pos <= text.size()) {
        std::size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        const std::string line = text.substr(pos, end - pos);
        std::string key, v;
        if (!cfg::split_line(line, key, v)) {
            const std::size_t first = line.find_first_not_of(" \t\r");
            if (first != std::string::npos && line[first] != '#') m.problems.push_back({"config", "bad_value"});  // neither a setting nor a comment
        } else if (key == "token") {
            m.problems.push_back({"token", "bad_value"});  // the token has its own write-only field
        } else if (!detail::machine_key(key, v, m)) {
            rest += line + "\n";
        }
        pos = end + 1;
    }
    for (const Problem& p : parse_settings(rest, m.feeder)) m.problems.push_back(p);
    const MachinePins& p = m.pins;
    auto need = [&](const char* key, int pin) { if (pin < 0) m.problems.push_back({key, "bad_value"}); };
    if (m.feeder.bus == BusKind::I2c) { need("pin_i2c_sda", p.i2c_sda); need("pin_i2c_scl", p.i2c_scl); }
    else if (m.feeder.bus == BusKind::Can) { need("pin_can_tx", p.can_tx); need("pin_can_rx", p.can_rx); }
    else { need("pin_rs485_tx", p.rs485_tx); need("pin_rs485_rx", p.rs485_rx); need("pin_rs485_de", p.rs485_de); }
    if (m.role == Role::Node) {
        if (token.size() < kMinTokenLength || token.size() > 64) m.problems.push_back({"token", "out_of_range"});
        else m.feeder.token = token;
        if (m.feeder.port == 80 || m.feeder.port == 443) m.problems.push_back({"port", "out_of_range"});
    } else {
        if (m.feeder.actuator == Actuator::Servo) {
            need("pin_servo", p.servo);
            if (m.feeder.retract_enabled) m.problems.push_back({"retract_enabled", "bad_value"});  // a servo stroke only advances
            if (p.servo_pulse_min_us >= p.servo_pulse_max_us) m.problems.push_back({"servo_pulse_min_us", "out_of_range"});
        } else {
            need("pin_step", p.step);
            need("pin_dir", p.dir);
            need("pin_motor_enable", p.motor_enable);
            need("pin_motor_diag", p.motor_diag);  // without the stall line a held motor would count as an advance
            if (p.motor_uart_addr >= 0 && p.uart_tx < 0) m.problems.push_back({"motor_uart_addr", "out_of_range"});
            if (p.motor_uart_addr >= 0 && p.motor_stall_threshold == 0) m.problems.push_back({"motor_stall_threshold", "out_of_range"});  // 0 never signals a stall
        }
        need("pin_tension", p.tension);
        need("pin_tape", p.tape);
        if (m.feeder.pocket_check) need("pin_pocket", p.pocket);
        if (m.feeder.film_check) need("pin_film", p.film);
        if (p.tension >= 0 && (p.tension < 1 || p.tension > 10)) m.problems.push_back({"pin_tension", "bad_value"});  // the first converter only
        if (m.feeder.bus == BusKind::I2c && p.feeder_address > m.feeder.slots) m.problems.push_back({"feeder_address", "out_of_range"});  // no I2C address above the slots
        if (m.feeder.auto_address) { need("pin_chain_in", p.chain_in); need("pin_chain_out", p.chain_out); }
        else if (p.feeder_address < 1) m.problems.push_back({"feeder_address", "out_of_range"});
    }
    std::vector<std::pair<std::string, int>> seen;
    for (const std::pair<std::string, int>& pin : named_pins(m)) {
        if (!machine_pin_allowed(pin.second)) m.problems.push_back({pin.first, "bad_value"});
        for (const std::pair<std::string, int>& other : seen)
            if (other.second == pin.second) { m.problems.push_back({pin.first, "out_of_range"}); break; }
        seen.push_back(pin);
    }
    return m;
}

// ----------------------------------------------------------------------------- the pins of a board

/// What the machine needs from the chip. Every pin number here has been checked by load_machine.
class BoardPort {
public:
    virtual ~BoardPort() = default;
    virtual std::uint32_t now_ms() const = 0;
    virtual void sleep_ms(std::uint32_t ms) = 0;
    virtual void wait_us(std::uint32_t us) = 0;
    virtual void setup_output(int pin, bool level_high) = 0;  // the level is set before the pin drives
    virtual void setup_input(int pin, bool pull_up) = 0;
    virtual void write_digital(int pin, bool level_high) = 0;
    virtual bool read_digital(int pin) = 0;
    virtual int read_analog(int pin) = 0;  // 0..4095, -1 when it cannot be read
    virtual void pulse(int step_pin, std::uint32_t period_us) = 0;  // one step, which takes the period
    virtual void serial_begin(int tx_pin, int rx_pin, int baud) = 0;
    virtual void serial_flush_input() = 0;
    virtual void serial_write(const std::uint8_t* data, std::size_t length) = 0;  // queued: it does not wait for the last bit
    virtual std::vector<std::uint8_t> serial_read(std::uint32_t wait_ms) = 0;
    virtual void driver_line_begin(int tx_pin, int baud) = 0;
    virtual void driver_line_write(const std::uint8_t* data, std::size_t length) = 0;
    virtual bool can_begin(int tx_pin, int rx_pin, int bitrate) = 0;
    virtual bool can_transmit(const CanFrame& frame) = 0;
    virtual bool can_receive(CanFrame& frame, std::uint32_t wait_ms) = 0;
    virtual bool can_bus_off() = 0;  // true whenever the controller is not running
    virtual void can_recover() = 0;  // one step of the way back: start the recovery, or start the controller once it is over
    /// A pin that only pulls its line low: write_digital(pin, true) releases the line, read_digital gives the level of the line.
    virtual void setup_open_drain(int pin) = 0;
    /// The I2C controller as a slave on a 7-bit address, also hearing the general call when asked.
    virtual bool i2c_slave_begin(int sda_pin, int scl_pin, int address, bool general_call) = 0;
    /// What the master wrote; waits up to `wait_ms` when there is nothing.
    virtual std::vector<std::uint8_t> i2c_slave_take(std::uint32_t wait_ms) = 0;
    /// The bytes the master will read next.
    virtual void i2c_slave_give(const std::vector<std::uint8_t>& bytes) = 0;
    virtual bool servo_begin(int pin) = 0;                        // 50 Hz, no pulse
    virtual void servo_pulse(int pin, std::uint32_t pulse_us) = 0;  // 0: no pulse
    /// Hands each request that has arrived on the machine port to `answer` (the raw bytes and the source address) and sends back what it gives.
    virtual void serve(const std::function<std::string(const std::string&, std::uint32_t)>& answer) = 0;
};

/// The transceiver of RS-485 and the controller of CAN of a board, as the drivers of core/ see them.
class ChainPorts : public SerialPort, public CanPort {
public:
    ChainPorts(BoardPort& board, int de_pin) : board_(board), de_(de_pin) {}
    void set_transmit(bool on) override { board_.write_digital(de_, on); }
    void write(const std::vector<std::uint8_t>& bytes) override { board_.serial_write(bytes.data(), bytes.size()); }
    void wait_us(std::uint32_t us) override { board_.wait_us(us); }
    bool transmit(const CanFrame& frame) override { return board_.can_transmit(frame); }
    bool bus_off() override { return board_.can_bus_off(); }
    bool receive(CanFrame& frame) override { return board_.can_receive(frame, 0); }

private:
    BoardPort& board_;
    int de_;
};

/// The I2C master of core/ over two open-drain pins, clocked by hand. A slave may hold the clock low up to `stretch_limit_us`; past that the transfer is given up.
class PinI2c : public I2cPort {
public:
    PinI2c(BoardPort& board, int sda_pin, int scl_pin, int clock_hz, int stretch_limit_us)
        : board_(board), sda_(sda_pin), scl_(scl_pin), half_us_(clock_hz >= 400000 ? 2u : 5u), limit_us_(static_cast<std::uint32_t>(stretch_limit_us)) {}

    bool line_held() override {
        sda(true);
        scl(true);
        board_.wait_us(half_us_);
        return !board_.read_digital(sda_) || !board_.read_digital(scl_);
    }

    bool start(std::uint8_t address, bool read) override {
        timed_out_ = false;
        sda(true);
        if (!rise()) return false;
        sda(false);
        board_.wait_us(half_us_);
        scl(false);
        return write_byte(static_cast<std::uint8_t>((address << 1) | (read ? 1 : 0)));
    }

    bool write_byte(std::uint8_t b) override {
        for (int i = 7; i >= 0; --i) {
            sda(((b >> i) & 1) != 0);
            if (!clock()) return false;
        }
        sda(true);
        board_.wait_us(half_us_);
        if (!rise()) return false;
        const bool acknowledged = !board_.read_digital(sda_);
        scl(false);
        return acknowledged;
    }

    std::uint8_t read_byte(bool acknowledge) override {
        if (timed_out_) return 0xFF;
        sda(true);
        unsigned v = 0;
        for (int i = 0; i < 8; ++i) {
            board_.wait_us(half_us_);
            if (!rise()) return 0xFF;
            v = (v << 1) | (board_.read_digital(sda_) ? 1u : 0u);
            scl(false);
        }
        sda(!acknowledge);
        clock();
        sda(true);
        return static_cast<std::uint8_t>(v);
    }

    void stop() override {
        sda(false);
        board_.wait_us(half_us_);
        rise();
        sda(true);
        board_.wait_us(half_us_);
    }

private:
    void sda(bool release) { board_.write_digital(sda_, release); }
    void scl(bool release) { board_.write_digital(scl_, release); }
    /// Releases the clock and waits for it to go up (the slave may be holding it).
    bool rise() {
        scl(true);
        for (std::uint32_t waited = 0; !board_.read_digital(scl_); ++waited) {
            if (waited >= limit_us_) { timed_out_ = true; return false; }
            board_.wait_us(1);
        }
        board_.wait_us(half_us_);
        return true;
    }
    bool clock() {
        board_.wait_us(half_us_);
        if (!rise()) return false;
        scl(false);
        return true;
    }

    BoardPort& board_;
    int sda_, scl_;
    std::uint32_t half_us_, limit_us_;
    bool timed_out_ = false;
};

/// Sets up the chain of the role. False when the controller of CAN or of I2C could not be started.
inline bool begin_chain(BoardPort& board, const MachineSetup& m) {
    if (m.feeder.bus == BusKind::I2c) {
        if (m.role == Role::Feeder)
            return board.i2c_slave_begin(m.pins.i2c_sda, m.pins.i2c_scl, i2c_address_of(m.feeder, static_cast<std::uint8_t>(m.pins.feeder_address)), true);
        board.setup_open_drain(m.pins.i2c_sda);
        board.setup_open_drain(m.pins.i2c_scl);
        return true;
    }
    if (m.feeder.bus == BusKind::Can) return board.can_begin(m.pins.can_tx, m.pins.can_rx, m.feeder.can_bitrate);
    board.setup_output(m.pins.rs485_de, false);  // listening before the line is opened
    board.serial_begin(m.pins.rs485_tx, m.pins.rs485_rx, m.feeder.rs485_baud);
    return true;
}

/// Brings the controller of CAN back after a bus-off, waiting twice as long after each try that was not enough (100 ms up to 10 s).
class CanRecovery {
public:
    /// True in the turn in which the bus is found running again.
    bool turn(BoardPort& board) {
        const std::uint32_t now = board.now_ms();
        if (!board.can_bus_off()) {
            const bool back = off_;
            off_ = false;
            if (now - last_ > 10000u) wait_ms_ = 0;  // it has held: the next loss starts short again
            return back;
        }
        off_ = true;
        if (now - last_ < wait_ms_) return false;
        last_ = now;
        ++count_;
        wait_ms_ = wait_ms_ == 0 ? 100u : std::min<std::uint32_t>(wait_ms_ * 2u, 10000u);
        board.can_recover();
        return false;
    }
    unsigned long count() const { return count_; }

private:
    bool off_ = false;
    std::uint32_t last_ = 0, wait_ms_ = 0;
    unsigned long count_ = 0;
};

// ----------------------------------------------------------------------------- the node at the head of the chain

/// The node of core/ over the pins of a board. Make it only from a MachineSetup that is ok() and after begin_chain.
class NodeMachine : public Bus {
public:
    NodeMachine(BoardPort& board, const MachineSetup& setup)
        : board_(board), setup_(setup), ports_(board, setup.pins.rs485_de), rs485_(ports_, setup_.feeder), can_(ports_, setup_.feeder),
          i2c_pins_(board, setup.pins.i2c_sda, setup.pins.i2c_scl, setup.feeder.i2c_clock_hz, setup.feeder.i2c_stretch_limit_us), i2c_(i2c_pins_, setup_.feeder), node_(setup_.feeder, *this) {}

    Node& node() { return node_; }

    /// Stops the chain before the board restarts (a restart must never leave a tape moving).
    void make_safe() { node_.stop_all(); }

    void begin() {
        if (setup_.feeder.stop_input == StopMode::Nc) board_.setup_input(setup_.feeder.stop_pin, true);
        node_.start();
    }

    /// One turn of the loop of the firmware: what arrived is answered, the watches run, then 10 ms pass.
    void run_once() {
        if (setup_.feeder.bus == BusKind::Can && recovery_.turn(board_)) node_.bus_back();
        serve_pending();
        node_.tick();
        board_.sleep_ms(10);
    }

    std::vector<std::uint8_t> exchange(const std::vector<std::uint8_t>& request, std::uint32_t timeout_ms) override {
        std::vector<std::uint8_t> back;
        if (request.size() < 6) return back;
        const std::uint8_t target = request[2];
        const std::uint32_t start = board_.now_ms();
        const bool can = setup_.feeder.bus == BusKind::Can;
        if (setup_.feeder.bus == BusKind::I2c) return exchange_i2c(request, start, timeout_ms);
        if (can) {
            CanFrame stale;
            for (int i = 0; i < 64 && board_.can_receive(stale, 0); ++i) {}
            if (!can_.send(can_id_to(setup_.feeder, target), request).ok) return back;
        } else {
            board_.serial_flush_input();
            if (!rs485_.send(request).ok) return back;
        }
        if (target == kAddrAll) return back;  // never answered
        Decoder decoder;
        while (static_cast<std::uint32_t>(board_.now_ms() - start) <= timeout_ms) {
            if (can) {
                const CanReceive got = can_.receive(can_id_from(setup_.feeder, target));
                if (got.ok) return got.frame;
                board_.sleep_ms(1);
            } else {
                const std::vector<std::uint8_t> bytes = board_.serial_read(1);
                if (bytes.empty()) continue;
                back.insert(back.end(), bytes.begin(), bytes.end());
                decoder.push(bytes);
                Frame frame;
                if (decoder.next(frame)) return back;
            }
        }
        return back;
    }
    void wait(std::uint32_t ms) override { board_.sleep_ms(ms); }
    std::uint32_t now_ms() const override { return board_.now_ms(); }
    void listen() override { serve_pending(); }
    bool read_stop_level(int pin) override { return board_.read_digital(pin); }
    LinkStats link_stats() const override {
        LinkStats stats;
        stats.recoveries = recovery_.count();
        return stats;
    }

private:
    std::vector<std::uint8_t> exchange_i2c(const std::vector<std::uint8_t>& request, std::uint32_t start, std::uint32_t timeout_ms) {
        const std::uint8_t address = i2c_address_of(setup_.feeder, request[2]);
        if (address == 0xFF || !i2c_.write(address, request).ok || request[2] == kAddrAll) return {};  // the general call is never answered
        while (static_cast<std::uint32_t>(board_.now_ms() - start) <= timeout_ms) {
            const I2cReceive got = i2c_.read(address);
            if (got.ok && got.frame[4] == request[4]) return got.frame;
            // the answer to an order that was given up earlier may still be waiting in the feeder: it is read away and the next one is asked for at once
            if (!got.ok) board_.sleep_ms(1);
        }
        return {};
    }

    void serve_pending() {
        board_.serve([this](const std::string& raw, std::uint32_t source) { return serve_http(node_, raw, source); });
    }

    BoardPort& board_;
    MachineSetup setup_;
    ChainPorts ports_;
    Rs485Driver rs485_;
    CanDriver can_;
    PinI2c i2c_pins_;
    I2cDriver i2c_;
    CanRecovery recovery_;
    Node node_;
};

// ----------------------------------------------------------------------------- one feeder of the chain

/// The feeder of core/ over the pins of a board. Make it only from a MachineSetup that is ok() and after begin_chain.
class FeederMachine : public StepPort, public SensorPort {
public:
    FeederMachine(BoardPort& board, const MachineSetup& setup)
        : board_(board), setup_(setup), ports_(board, setup.pins.rs485_de), rs485_(ports_, setup_.feeder), can_(ports_, setup_.feeder), motor_(*this, setup_.feeder), reader_(*this),
          unit_(unit_config(setup_.feeder), setup_.feeder.auto_address ? kAddrUnassigned : static_cast<std::uint8_t>(setup_.pins.feeder_address)) {}

    Unit& unit() { return unit_; }

    void begin() {
        const MachinePins& p = setup_.pins;
        if (servo()) {
            servo_ready_ = board_.servo_begin(p.servo);  // no pulse: the horn stays where it is
        } else {
            board_.setup_output(p.motor_enable, p.motor_enable_active_low);  // disabled
            board_.setup_output(p.step, false);
            board_.setup_output(p.dir, false);
        }
        if (p.led >= 0) board_.setup_output(p.led, false);
        if (p.chain_out >= 0) board_.setup_output(p.chain_out, false);
        if (p.chain_in >= 0) board_.setup_input(p.chain_in, false);
        if (!servo() && p.motor_diag >= 0) board_.setup_input(p.motor_diag, false);
        board_.setup_input(p.tape, p.tape_active_low);
        if (p.pocket >= 0) board_.setup_input(p.pocket, p.pocket_active_low);
        if (p.film >= 0) board_.setup_input(p.film, p.film_active_low);
        if (!servo() && p.motor_uart_addr >= 0) {
            board_.driver_line_begin(p.uart_tx, p.motor_uart_baud);
            set_up_driver();
        }
        last_ = board_.now_ms();
    }

    /// One turn of the loop of the firmware: the frames that arrived are answered, the sensors are read, the tape moves as far as the time that passed allows.
    void run_once() {
        const MachinePins& p = setup_.pins;
        if (p.chain_in >= 0) unit_.set_chain_in(board_.read_digital(p.chain_in));
        if (setup_.feeder.bus == BusKind::Can) recovery_.turn(board_);
        hear();
        const std::uint32_t now = board_.now_ms();
        const std::uint32_t passed = std::min<std::uint32_t>(now - last_, kMaxTickMs);
        last_ = now;
        watch_move();
        Sensors sensors = reader_.read();
        if (stall_seen_) { sensors.stalled = true; stall_seen_ = false; }
        if (!sensors.pocket_found) pocket_left_ = true;
        sensors.pocket_never_left = !pocket_left_;
        if (servo()) {
            unit_.tick(now, stroke(now, passed), sensors);
        } else {
            unit_.tick(now, passed, sensors);
            move();
        }
        if (p.chain_out >= 0) board_.write_digital(p.chain_out, unit_.chain_out());
        if (p.led >= 0) board_.write_digital(p.led, static_cast<std::int32_t>(unit_.identify_until_ms() - now) > 0);
        // on I2C the turn ends as soon as a frame arrives: the master is holding the clock for the answer
        if (setup_.feeder.bus == BusKind::I2c) decoder_.push(board_.i2c_slave_take(1));
        else board_.sleep_ms(1);
    }

    /// Stops the tape and leaves the motor without current or pulses: what the board does before it restarts.
    void make_safe() {
        Frame f;
        f.addr = kAddrAll; f.cmd = kCmdStop;
        Frame reply;
        unit_.handle(f, board_.now_ms(), reply);
        pending_mm_ = 0;
        motor_held_ = false;
        if (servo()) board_.servo_pulse(setup_.pins.servo, 0); else set_enable(false);
    }
    bool moving() const { return unit_.state() == State::Advancing || unit_.state() == State::Retracting; }

    /// While the motor turns the pocket sensor is looked at every quarter of a millimetre, so that an advance that never left its hole is told from one that reached the next.
    void stepped() override {
        if (++steps_since_look_ < std::max(1, static_cast<int>(setup_.feeder.steps_per_mm / 4))) return;
        steps_since_look_ = 0;
        if (!pocket_raw()) pocket_left_ = true;
    }

    // the motor
    void set_enable(bool on) override { board_.write_digital(setup_.pins.motor_enable, on != setup_.pins.motor_enable_active_low); }
    void set_direction(bool forward) override { board_.write_digital(setup_.pins.dir, forward != setup_.pins.dir_invert); }
    void step(std::uint32_t period_us) override { board_.pulse(setup_.pins.step, period_us); }
    bool stalled() const override { return !servo() && setup_.pins.motor_diag >= 0 && board_.read_digital(setup_.pins.motor_diag); }

    // the sensors
    int tension_raw() override { const int raw = board_.read_analog(setup_.pins.tension); return raw < 0 ? -1 : raw / 4; }
    bool pocket_raw() override { return level(setup_.pins.pocket, setup_.pins.pocket_active_low); }
    bool tape_raw() override { return level(setup_.pins.tape, setup_.pins.tape_active_low); }
    bool film_raw() override { return level(setup_.pins.film, setup_.pins.film_active_low); }
    bool stall_raw() override { return stalled(); }

private:
    static UnitConfig unit_config(const Settings& s) {
        UnitConfig c = UnitConfig::from(s);
        c.judge_after_move = s.actuator == Actuator::Stepper;  // the steps are sent after tick(): look at the tape only once they are all out
        return c;
    }

    void set_up_driver() {
        const MachinePins& p = setup_.pins;
        for (const motor_uart::Datagram& d : motor_uart::driver_setup(static_cast<std::uint8_t>(p.motor_uart_addr), p.motor_microsteps, p.motor_current_pct, p.motor_stall_threshold))
            board_.driver_line_write(d.data(), d.size());
    }

    /// A new move starts: the driver is told its set-up again (one that lost its supply is back at its own values) and the watch of the pocket starts over.
    void watch_move() {
        if (watched_move_ == unit_.moves_started()) return;
        watched_move_ = unit_.moves_started();
        pocket_left_ = false;
        steps_since_look_ = 0;
        if (!servo() && setup_.pins.motor_uart_addr >= 0) set_up_driver();
    }

    /// A sensor with no pin is one whose check is off (load_machine asks for every other one).
    bool level(int pin, bool active_low) { return pin < 0 || board_.read_digital(pin) != active_low; }

    void answer(const Frame& request) {
        Frame reply;
        if (!unit_.handle(request, board_.now_ms(), reply)) return;
        const std::vector<std::uint8_t> bytes = encode(reply);
        if (setup_.feeder.bus == BusKind::Can) can_.send(can_id_from(setup_.feeder, unit_.address()), bytes);
        else if (setup_.feeder.bus == BusKind::I2c) board_.i2c_slave_give(bytes);
        else { board_.wait_us(static_cast<std::uint32_t>(setup_.feeder.rs485_turnaround_us)); rs485_.send(bytes); }
    }

    bool mine(std::uint16_t id) const {
        return id == can_id_to(setup_.feeder, kAddrAll) || id == can_id_to(setup_.feeder, unit_.address()) || (setup_.feeder.auto_address && id == can_id_to(setup_.feeder, kAddrUnassigned));
    }

    void hear() {
        if (setup_.feeder.bus == BusKind::Can) {
            CanFrame piece;
            std::vector<std::uint8_t> whole;
            for (int i = 0; i < 64 && board_.can_receive(piece, 0); ++i) {
                if (!mine(piece.id) || !gathered_.push(piece, whole)) continue;
                decoder_.push(whole);
            }
        } else if (setup_.feeder.bus == BusKind::I2c) {
            decoder_.push(board_.i2c_slave_take(0));
        } else {
            decoder_.push(board_.serial_read(0));
        }
        Frame request;
        while (decoder_.next(request)) answer(request);
    }

    bool servo() const { return setup_.feeder.actuator == Actuator::Servo; }

    void horn(double degrees) {
        const MachinePins& p = setup_.pins;
        const double us = p.servo_pulse_min_us + degrees / 180.0 * (p.servo_pulse_max_us - p.servo_pulse_min_us);
        board_.servo_pulse(p.servo, static_cast<std::uint32_t>(us + 0.5));
    }

    /// The strokes of a servo, one step of them in each turn. Returns the time the unit may count: none while the horn is on its way, all that is left once the strokes of the
    /// advance are made, so that the pocket and the film are looked at after the tape has moved. Every stroke starts at the low end and comes back to it.
    std::uint32_t stroke(std::uint32_t now, std::uint32_t passed) {
        if (unit_.state() != State::Advancing || unit_.left_mm() <= 1e-9) {
            if (phase_ != Phase::Rest) { board_.servo_pulse(setup_.pins.servo, 0); phase_ = Phase::Rest; }
            return passed;
        }
        if (!servo_ready_) return 0;  // never counted as moved
        const std::uint32_t settle = static_cast<std::uint32_t>(setup_.pins.servo_settle_ms);
        if (phase_ == Phase::Rest || planned_move_ != unit_.moves_started()) {
            const ServoPlan plan = servo_plan(unit_.left_mm(), setup_.feeder);
            if (!plan.ok) return passed;
            strokes_ = plan.strokes;
            end_deg_ = plan.end_deg;
            planned_move_ = unit_.moves_started();
            phase_ = Phase::ToStart;
            horn(setup_.feeder.servo_min_deg);
            since_ = now;
            return 0;
        }
        if (now - since_ < settle) return 0;
        since_ = now;
        if (phase_ == Phase::ToStart) { phase_ = Phase::Out; unit_.tape_moved(); horn(end_deg_); return 0; }
        if (phase_ == Phase::Out) { phase_ = Phase::Back; horn(setup_.feeder.servo_min_deg); return 0; }
        if (--strokes_ > 0) { phase_ = Phase::Out; horn(end_deg_); return 0; }
        board_.servo_pulse(setup_.pins.servo, 0);
        phase_ = Phase::Rest;
        return 1000000;
    }

    void move() {
        const double step = unit_.step_mm();
        const State state = unit_.state();
        // the motor holds its current from the first piece of an advance to the last one, and lets it go as soon as the unit is not moving (done, stopped, held or silent node)
        if (motor_held_ && state != State::Advancing && state != State::Retracting) { set_enable(false); motor_held_ = false; }
        // the part of a step that is left over is kept for the next advance: with 53.33 steps a millimetre, dropping it loses a millimetre every couple of hundred advances
        if (state == State::Fault || state == State::Disabled || state == State::Safe) { pending_mm_ = 0; return; }
        if (step != 0.0 && forward_ != (step > 0)) pending_mm_ = 0;
        pending_mm_ += std::fabs(step);
        if (step != 0.0) forward_ = step > 0;
        const double whole = std::floor(pending_mm_ * setup_.feeder.steps_per_mm + 1e-6);
        if (whole < 1.0) return;
        const MoveResult result = motor_.move(whole / setup_.feeder.steps_per_mm, forward_, false);
        pending_mm_ -= result.mm;
        motor_held_ = !result.stalled;
        if (result.stalled) { stall_seen_ = true; pending_mm_ = 0; }
    }

    BoardPort& board_;
    MachineSetup setup_;
    ChainPorts ports_;
    Rs485Driver rs485_;
    CanDriver can_;
    StepperDriver motor_;
    SensorReader reader_;
    Unit unit_;
    Decoder decoder_;
    CanReassembler gathered_;
    CanRecovery recovery_;
    std::uint32_t last_ = 0;
    double pending_mm_ = 0;
    bool forward_ = true;
    bool stall_seen_ = false;
    bool motor_held_ = false;  // the motor keeps its current between two pieces of one advance
    bool pocket_left_ = false;
    int steps_since_look_ = 0;
    unsigned long watched_move_ = 0;
    enum class Phase { Rest, ToStart, Out, Back };
    Phase phase_ = Phase::Rest;
    bool servo_ready_ = false;
    int strokes_ = 0;
    double end_deg_ = 0;
    std::uint32_t since_ = 0;
    unsigned long planned_move_ = 0;
};

}  // namespace pnp_feeder
