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
//   - the chain runs on RS-485 or CAN; I2C is not in the firmware yet.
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
#include "motor_uart.hpp"

namespace pnp_feeder {

constexpr std::uint16_t kDefaultMachinePort = 8080;  // the panel of the node owns 80 and 443
constexpr std::size_t kMaxMachineText = 4096;
constexpr std::uint32_t kMaxTickMs = 20;             // a feeder never moves more than this much time of tape in one turn of its loop

enum class Role { Node, Feeder };

struct MachinePins {
    int rs485_tx = -1, rs485_rx = -1, rs485_de = -1;
    int can_tx = -1, can_rx = -1;
    // a feeder only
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
    } else {
        add("pin_rs485_tx", p.rs485_tx);
        add("pin_rs485_rx", p.rs485_rx);
        add("pin_rs485_de", p.rs485_de);
    }
    if (m.role == Role::Node) {
        if (m.feeder.stop_input == StopMode::Nc) add("stop_pin", m.feeder.stop_pin);
        return out;
    }
    add("pin_step", p.step);
    add("pin_dir", p.dir);
    add("pin_motor_enable", p.motor_enable);
    add("pin_motor_diag", p.motor_diag);
    add("pin_uart_tx", p.uart_tx);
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
    if (m.feeder.bus == BusKind::I2c) m.problems.push_back({"bus", "bad_value"});  // not in the firmware yet
    else if (m.feeder.bus == BusKind::Can) { need("pin_can_tx", p.can_tx); need("pin_can_rx", p.can_rx); }
    else { need("pin_rs485_tx", p.rs485_tx); need("pin_rs485_rx", p.rs485_rx); need("pin_rs485_de", p.rs485_de); }
    if (m.role == Role::Node) {
        if (token.size() < kMinTokenLength || token.size() > 64) m.problems.push_back({"token", "out_of_range"});
        else m.feeder.token = token;
        if (m.feeder.port == 80 || m.feeder.port == 443) m.problems.push_back({"port", "out_of_range"});
    } else {
        need("pin_step", p.step);
        need("pin_dir", p.dir);
        need("pin_motor_enable", p.motor_enable);
        need("pin_tension", p.tension);
        need("pin_tape", p.tape);
        if (m.feeder.pocket_check) need("pin_pocket", p.pocket);
        if (m.feeder.film_check) need("pin_film", p.film);
        if (m.feeder.actuator != Actuator::Stepper) m.problems.push_back({"actuator", "bad_value"});  // no servo driver yet
        if (p.tension >= 0 && (p.tension < 1 || p.tension > 10)) m.problems.push_back({"pin_tension", "bad_value"});  // the first converter only
        if (p.motor_uart_addr >= 0 && p.uart_tx < 0) m.problems.push_back({"motor_uart_addr", "out_of_range"});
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
    virtual bool can_bus_off() = 0;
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

/// Sets up the chain of the role. False when the controller of CAN could not be started.
inline bool begin_chain(BoardPort& board, const MachineSetup& m) {
    if (m.feeder.bus == BusKind::Can) return board.can_begin(m.pins.can_tx, m.pins.can_rx, m.feeder.can_bitrate);
    board.setup_output(m.pins.rs485_de, false);  // listening before the line is opened
    board.serial_begin(m.pins.rs485_tx, m.pins.rs485_rx, m.feeder.rs485_baud);
    return true;
}

// ----------------------------------------------------------------------------- the node at the head of the chain

/// The node of core/ over the pins of a board. Make it only from a MachineSetup that is ok() and after begin_chain.
class NodeMachine : public Bus {
public:
    NodeMachine(BoardPort& board, const MachineSetup& setup)
        : board_(board), setup_(setup), ports_(board, setup.pins.rs485_de), rs485_(ports_, setup_.feeder), can_(ports_, setup_.feeder), node_(setup_.feeder, *this) {}

    Node& node() { return node_; }

    void begin() {
        if (setup_.feeder.stop_input == StopMode::Nc) board_.setup_input(setup_.feeder.stop_pin, true);
        node_.start();
    }

    /// One turn of the loop of the firmware: what arrived is answered, the watches run, then 10 ms pass.
    void run_once() {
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

private:
    void serve_pending() {
        board_.serve([this](const std::string& raw, std::uint32_t source) { return serve_http(node_, raw, source); });
    }

    BoardPort& board_;
    MachineSetup setup_;
    ChainPorts ports_;
    Rs485Driver rs485_;
    CanDriver can_;
    Node node_;
};

// ----------------------------------------------------------------------------- one feeder of the chain

/// The feeder of core/ over the pins of a board. Make it only from a MachineSetup that is ok() and after begin_chain.
class FeederMachine : public StepPort, public SensorPort {
public:
    FeederMachine(BoardPort& board, const MachineSetup& setup)
        : board_(board), setup_(setup), ports_(board, setup.pins.rs485_de), rs485_(ports_, setup_.feeder), can_(ports_, setup_.feeder), motor_(*this, setup_.feeder), reader_(*this),
          unit_(UnitConfig::from(setup_.feeder), setup_.feeder.auto_address ? kAddrUnassigned : static_cast<std::uint8_t>(setup_.pins.feeder_address)) {}

    Unit& unit() { return unit_; }

    void begin() {
        const MachinePins& p = setup_.pins;
        board_.setup_output(p.motor_enable, p.motor_enable_active_low);  // disabled
        board_.setup_output(p.step, false);
        board_.setup_output(p.dir, false);
        if (p.led >= 0) board_.setup_output(p.led, false);
        if (p.chain_out >= 0) board_.setup_output(p.chain_out, false);
        if (p.chain_in >= 0) board_.setup_input(p.chain_in, false);
        if (p.motor_diag >= 0) board_.setup_input(p.motor_diag, false);
        board_.setup_input(p.tape, p.tape_active_low);
        if (p.pocket >= 0) board_.setup_input(p.pocket, p.pocket_active_low);
        if (p.film >= 0) board_.setup_input(p.film, p.film_active_low);
        if (p.motor_uart_addr >= 0) {
            board_.driver_line_begin(p.uart_tx, p.motor_uart_baud);
            for (const motor_uart::Datagram& d : motor_uart::driver_setup(static_cast<std::uint8_t>(p.motor_uart_addr), p.motor_microsteps, p.motor_current_pct, p.motor_stall_threshold))
                board_.driver_line_write(d.data(), d.size());
        }
        last_ = board_.now_ms();
    }

    /// One turn of the loop of the firmware: the frames that arrived are answered, the sensors are read, the tape moves as far as the time that passed allows.
    void run_once() {
        const MachinePins& p = setup_.pins;
        if (p.chain_in >= 0) unit_.set_chain_in(board_.read_digital(p.chain_in));
        hear();
        const std::uint32_t now = board_.now_ms();
        const std::uint32_t passed = std::min<std::uint32_t>(now - last_, kMaxTickMs);
        last_ = now;
        Sensors sensors = reader_.read();
        if (stall_seen_) { sensors.stalled = true; stall_seen_ = false; }
        unit_.tick(now, passed, sensors);
        move();
        if (p.chain_out >= 0) board_.write_digital(p.chain_out, unit_.chain_out());
        if (p.led >= 0) board_.write_digital(p.led, static_cast<std::int32_t>(unit_.identify_until_ms() - now) > 0);
        board_.sleep_ms(1);
    }

    // the motor
    void set_enable(bool on) override { board_.write_digital(setup_.pins.motor_enable, on != setup_.pins.motor_enable_active_low); }
    void set_direction(bool forward) override { board_.write_digital(setup_.pins.dir, forward != setup_.pins.dir_invert); }
    void step(std::uint32_t period_us) override { board_.pulse(setup_.pins.step, period_us); }
    bool stalled() const override { return setup_.pins.motor_diag >= 0 && board_.read_digital(setup_.pins.motor_diag); }

    // the sensors
    int tension_raw() override { const int raw = board_.read_analog(setup_.pins.tension); return raw < 0 ? -1 : raw / 4; }
    bool pocket_raw() override { return level(setup_.pins.pocket, setup_.pins.pocket_active_low); }
    bool tape_raw() override { return level(setup_.pins.tape, setup_.pins.tape_active_low); }
    bool film_raw() override { return level(setup_.pins.film, setup_.pins.film_active_low); }
    bool stall_raw() override { return stalled(); }

private:
    /// A sensor with no pin is one whose check is off (load_machine asks for every other one).
    bool level(int pin, bool active_low) { return pin < 0 || board_.read_digital(pin) != active_low; }

    void answer(const Frame& request) {
        Frame reply;
        if (!unit_.handle(request, board_.now_ms(), reply)) return;
        const std::vector<std::uint8_t> bytes = encode(reply);
        if (setup_.feeder.bus == BusKind::Can) can_.send(can_id_from(setup_.feeder, unit_.address()), bytes);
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
        } else {
            decoder_.push(board_.serial_read(0));
        }
        Frame request;
        while (decoder_.next(request)) answer(request);
    }

    void move() {
        const double step = unit_.step_mm();
        const State state = unit_.state();
        if (step == 0.0 && state != State::Advancing && state != State::Retracting) { pending_mm_ = 0; return; }
        pending_mm_ += std::fabs(step);
        if (step != 0.0) forward_ = step > 0;
        const double whole = std::floor(pending_mm_ * setup_.feeder.steps_per_mm);
        if (whole < 1.0) return;
        const MoveResult result = motor_.move(whole / setup_.feeder.steps_per_mm, forward_);
        pending_mm_ -= result.mm;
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
    std::uint32_t last_ = 0;
    double pending_mm_ = 0;
    bool forward_ = true;
    bool stall_seen_ = false;
};

}  // namespace pnp_feeder
