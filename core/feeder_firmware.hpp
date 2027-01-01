// =============================================================================
// EH3D-NODE-PNP-FEEDER - core/feeder_firmware.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-PNP-FEEDER - core/feeder_firmware.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
// The layer between the pins of the board and the rules of the node, written so that a computer can run it with simulated pins (evidence = simulator):
//   - the stepper driver (PNPF-049): counts the steps it sends, never sends more than a limit, reads the stall line and says how far the tape really went;
//   - the tape sensors (PNPF-050): each reading is the median or the majority of a few samples, a sample out of range is thrown away and a noisy reading keeps the last good one;
//   - the RS-485 direction line (PNPF-051): the line DE/RE is raised before the first byte, held while the last bit leaves and always released, even on a refused frame;
//   - the CAN controller (PNPF-051): a frame of the chain is cut in CAN frames, each offered a few times, nothing is sent after a piece that was lost and a bus-off controller is left alone;
//   - the I2C master (PNPF-051): a start, the address and each byte with their acknowledge, the stop always given, and a bus held by somebody else is not started on;
//   - the words of the network (PNPF-048): the raw bytes of one HTTP request become a request line and the token of the header, the answer of the node becomes the bytes to send.
// Nothing here touches a pin: the board gives a StepPort, a SensorPort and a SerialPort and the tests give simulated ones. No motor, sensor or transceiver has been tried.
#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "feeder_config.hpp"
#include "feeder_frame.hpp"
#include "feeder_node.hpp"
#include "feeder_transport.hpp"
#include "feeder_unit.hpp"

namespace pnp_feeder {

// ----------------------------------------------------------------------------- the stepper driver (PNPF-049)

/// The pins of the motor driver and its stall line.
class StepPort {
public:
    virtual ~StepPort() = default;
    virtual void set_enable(bool on) = 0;
    virtual void set_direction(bool forward) = 0;
    /// One pulse of the step line, with the time the step takes in microseconds.
    virtual void step(std::uint32_t period_us) = 0;
    /// The stall line of the driver (true while the motor is held by the tape).
    virtual bool stalled() const = 0;
    /// Called after every pulse: a board that watches a sensor while the motor turns looks here.
    virtual void stepped() {}
};

struct MoveResult {
    bool ok = false;
    const char* why = "";      // "" when ok; bad_distance, too_long or stalled
    long steps = 0;            // the steps that were sent
    double mm = 0;             // how far the tape went by the steps that were sent
    bool stalled = false;
    unsigned long time_us = 0; // the time the steps took
};

constexpr long kMaxStepsPerMove = 20000;
constexpr std::uint32_t kMinStepPeriodUs = 50;  // 20 kHz: no driver of the family goes faster

class StepperDriver {
public:
    StepperDriver(StepPort& port, const Settings& s) : port_(port), steps_per_mm_(s.steps_per_mm), mm_per_s_(s.motion_mm_per_s) {}

    /// The step period of the settings, never below the shortest one.
    std::uint32_t period_us() const {
        const double p = 1e6 / (mm_per_s_ * steps_per_mm_);
        return p < kMinStepPeriodUs ? kMinStepPeriodUs : static_cast<std::uint32_t>(p);
    }

    /// Moves the tape `mm` millimetres. A distance that is not a positive number, or needs more steps than the limit, is refused with nothing sent; a stall stops the move at once.
    /// With `release` false the motor keeps its current afterwards, for a caller that sends one advance in several pieces and releases it itself; a stall releases it anyway.
    MoveResult move(double mm, bool forward, bool release = true) {
        MoveResult r;
        if (!std::isfinite(mm) || !(mm > 0.0)) { r.why = "bad_distance"; return r; }
        const double want = std::floor(mm * steps_per_mm_ + 0.5);
        if (want > static_cast<double>(kMaxStepsPerMove)) { r.why = "too_long"; return r; }
        const long total = static_cast<long>(want);
        const std::uint32_t period = period_us();
        port_.set_direction(forward);
        port_.set_enable(true);
        for (long i = 0; i < total; ++i) {
            if (port_.stalled()) { r.stalled = true; break; }
            port_.step(period);
            port_.stepped();
            ++r.steps;
            r.time_us += period;
        }
        if (release || r.stalled) port_.set_enable(false);  // no holding current: a feeder that is not moving does not heat
        r.mm = static_cast<double>(r.steps) / steps_per_mm_;
        r.ok = !r.stalled;
        r.why = r.stalled ? "stalled" : "";
        return r;
    }

private:
    StepPort& port_;
    double steps_per_mm_;
    double mm_per_s_;
};

// ----------------------------------------------------------------------------- the tape sensors (PNPF-050)

/// One raw sample of each sensor; the board reads its pins and its converter.
class SensorPort {
public:
    virtual ~SensorPort() = default;
    virtual int tension_raw() = 0;  // 0..1023; anything else is a bad sample
    virtual bool pocket_raw() = 0;
    virtual bool tape_raw() = 0;
    virtual bool film_raw() = 0;
    virtual bool stall_raw() = 0;
};

constexpr int kTensionSpreadLimit = 300;  // samples of one reading further apart than this say the reading is noise
constexpr int kTensionBadReadings = 3;     // this many readings in a row that cannot be trusted: the tension is unknown

class SensorReader {
public:
    explicit SensorReader(SensorPort& port, int samples = 5) : port_(port), n_(samples < 3 ? 3 : (samples > 15 ? 15 : samples)) {}

    /// One reading: the median of the tension, the majority of each switch, and a stall only when two samples agree. A reading that cannot be trusted keeps the last good tension.
    Sensors read() {
        std::vector<int> tension;
        int pocket = 0, tape = 0, film = 0, stall = 0;
        for (int i = 0; i < n_; ++i) {
            const int t = port_.tension_raw();
            if (t < 0 || t > 1023) ++bad_; else tension.push_back(t);
            pocket += port_.pocket_raw() ? 1 : 0;
            tape += port_.tape_raw() ? 1 : 0;
            film += port_.film_raw() ? 1 : 0;
            stall += port_.stall_raw() ? 1 : 0;
        }
        noisy_ = false;
        if (static_cast<int>(tension.size()) * 2 <= n_) {
            noisy_ = true;  // most samples were bad
        } else {
            std::sort(tension.begin(), tension.end());
            if (tension.back() - tension.front() > kTensionSpreadLimit) noisy_ = true;
            else last_.tension = tension[tension.size() / 2];
        }
        if (noisy_) {
            if (bad_streak_ < kTensionBadReadings) ++bad_streak_;
        } else {
            bad_streak_ = 0;
            have_good_ = true;
        }
        // before the first good reading there is nothing to keep: the value of fabrication is not a measurement
        last_.tension_unreadable = !have_good_ || bad_streak_ >= kTensionBadReadings;
        last_.pocket_found = pocket * 2 > n_;
        last_.tape_present = tape * 2 > n_;
        last_.film_clear = film * 2 > n_;
        last_.stalled = stall >= 2;
        return last_;
    }

    bool noisy() const { return noisy_; }
    unsigned long bad_samples() const { return bad_; }

private:
    SensorPort& port_;
    int n_;
    Sensors last_;
    bool noisy_ = false;
    bool have_good_ = false;
    int bad_streak_ = 0;
    unsigned long bad_ = 0;
};

// ----------------------------------------------------------------------------- the RS-485 direction line (PNPF-051)

class SerialPort {
public:
    virtual ~SerialPort() = default;
    virtual void set_transmit(bool on) = 0;  // the line DE/RE of the transceiver
    virtual void write(const std::vector<std::uint8_t>& bytes) = 0;
    virtual void wait_us(std::uint32_t us) = 0;
};

struct SendResult {
    bool ok = false;
    const char* why = "";      // "" when ok; empty_frame or frame_too_long
    unsigned long time_us = 0; // the turnaround and the time of the bits of the frame
};

class Rs485Driver {
public:
    Rs485Driver(SerialPort& port, const Settings& s) : port_(port), baud_(s.rs485_baud), turnaround_us_(static_cast<std::uint32_t>(s.rs485_turnaround_us)) {}

    /// The time the bits of `bytes` take (ten bits a byte: start, eight data, stop).
    unsigned long frame_time_us(std::size_t bytes) const { return static_cast<unsigned long>(std::ceil((static_cast<double>(bytes) * 10.0 * 1e6) / baud_)); }

    /// Raises the line, waits the turnaround, writes, waits for the last bit to leave and releases the line. The line is down after a refused frame too.
    SendResult send(const std::vector<std::uint8_t>& frame) {
        SendResult r;
        if (frame.empty()) { port_.set_transmit(false); r.why = "empty_frame"; return r; }
        if (frame.size() > static_cast<std::size_t>(kMaxFrameBytes)) { port_.set_transmit(false); r.why = "frame_too_long"; return r; }
        port_.set_transmit(true);
        port_.wait_us(turnaround_us_);
        port_.write(frame);
        const unsigned long bits = frame_time_us(frame.size());
        port_.wait_us(static_cast<std::uint32_t>(bits));
        port_.set_transmit(false);
        r.ok = true;
        r.time_us = turnaround_us_ + bits;
        return r;
    }

private:
    SerialPort& port_;
    int baud_;
    std::uint32_t turnaround_us_;
};

// ----------------------------------------------------------------------------- the CAN controller (PNPF-051)

/// The pins of the CAN controller: one frame at a time, with the answer of the controller (false when it reports an error of transmission) and whether it went bus-off.
class CanPort {
public:
    virtual ~CanPort() = default;
    virtual bool transmit(const CanFrame& frame) = 0;
    virtual bool bus_off() = 0;
    /// The next CAN frame the controller holds; false when it holds none.
    virtual bool receive(CanFrame& frame) { (void)frame; return false; }
};

struct CanSend {
    bool ok = false;
    const char* why = "";            // "" when ok; empty_frame, frame_too_long, bad_id, bus_off or no_ack
    std::size_t pieces_sent = 0;     // the CAN frames the controller took
    std::size_t pieces_total = 0;
    unsigned long time_us = 0;       // the time of the frames that were sent, with their retries
};

struct CanReceive {
    bool ok = false;
    const char* why = "";               // "" when ok; nothing, incomplete or bus_off
    std::vector<std::uint8_t> frame;    // the bytes of one whole frame of the chain; its check is the decoder's
    unsigned long errors = 0;           // the pieces that did not fit what was being put together
};

class CanDriver {
public:
    /// The bit rate and the first identifier are the ones of the settings; `tries` is how many times one CAN frame is offered to the controller (1 to 8).
    CanDriver(CanPort& port, const Settings& s, int tries = 3) : port_(port), bitrate_(s.can_bitrate), tries_(tries < 1 ? 1 : tries > 8 ? 8 : tries) {}

    /// The time one CAN frame takes on the wire: 47 bits of the frame and 8 for each data byte, at the bit rate.
    unsigned long piece_time_us(const CanFrame& c) const { return static_cast<unsigned long>((47ULL + 8ULL * c.dlc) * 1000000ULL / static_cast<unsigned long long>(bitrate_)); }

    /// Cuts a frame of the chain into CAN frames with the identifier `id` (1 to 2047) and offers them in order. A piece that the controller does not take is offered again up to
    /// `tries` times; the rest are never sent after a piece that was lost (the far side would drop the whole), and a controller that is bus-off is not tried at all.
    CanSend send(std::uint16_t id, const std::vector<std::uint8_t>& frame) {
        CanSend r;
        if (frame.empty()) { r.why = "empty_frame"; return r; }
        if (frame.size() > static_cast<std::size_t>(kMaxFrameBytes)) { r.why = "frame_too_long"; return r; }
        if (id < 1 || id > 0x7FF) { r.why = "bad_id"; return r; }
        const std::vector<CanFrame> pieces = can_fragment(id, frame);
        r.pieces_total = pieces.size();
        for (const CanFrame& p : pieces) {
            if (port_.bus_off()) { r.why = "bus_off"; return r; }
            bool taken = false;
            for (int t = 0; t < tries_ && !taken; ++t) {
                r.time_us += piece_time_us(p);
                taken = port_.transmit(p);
                if (!taken && port_.bus_off()) { r.why = "bus_off"; return r; }
            }
            if (!taken) { r.why = "no_ack"; return r; }
            ++r.pieces_sent;
        }
        r.ok = true;
        return r;
    }

    /// Takes CAN frames of the identifier `id` from the controller until one frame of the chain is whole; frames of other identifiers are left out. At most `limit` CAN frames are
    /// taken in one call, so that a bus that never stops cannot keep the caller. A frame cut short stays gathered for the next call.
    CanReceive receive(std::uint16_t id, std::size_t limit = 4 * kCanMaxPieces) {
        CanReceive r;
        const unsigned long before = gathered_.errors();
        bool any = false;
        CanFrame c;
        for (std::size_t n = 0; n < limit && !r.ok; ++n) {
            if (port_.bus_off()) { gathered_.reset(); partial_ = false; r.why = "bus_off"; break; }
            if (!port_.receive(c)) break;
            if (c.id != id) continue;
            any = true;
            const unsigned long errors = gathered_.errors();
            r.ok = gathered_.push(c, r.frame);
            partial_ = !r.ok && gathered_.errors() == errors;
        }
        r.errors = gathered_.errors() - before;
        if (!r.ok && !*r.why) r.why = any || partial_ ? "incomplete" : "nothing";
        return r;
    }

private:
    CanPort& port_;
    int bitrate_;
    int tries_;
    CanReassembler gathered_;
    bool partial_ = false;
};

// ----------------------------------------------------------------------------- the I2C master (PNPF-051)

/// The pins of the I2C master: a start with the address and the direction, bytes that the far side acknowledges or not, a stop, and whether somebody else holds a line low.
class I2cPort {
public:
    virtual ~I2cPort() = default;
    virtual bool line_held() = 0;                            // SDA or SCL is held low by somebody else
    virtual bool start(std::uint8_t address, bool read) = 0;  // false: nobody acknowledged the address
    virtual bool write_byte(std::uint8_t b) = 0;             // false: the far side did not acknowledge the byte
    virtual std::uint8_t read_byte(bool acknowledge) { (void)acknowledge; return 0xFF; }  // a line nobody drives reads ones
    virtual void stop() = 0;
};

struct I2cSend {
    bool ok = false;
    const char* why = "";          // "" when ok; empty_frame, frame_too_long, bad_address, bus_busy, no_ack or byte_nack
    std::size_t bytes_sent = 0;
    unsigned long time_us = 0;     // the clocks that were used, at the clock of the bus
};

struct I2cReceive {
    bool ok = false;
    const char* why = "";               // "" when ok; bad_address, bus_busy, no_ack or bad_frame
    std::vector<std::uint8_t> frame;    // the bytes of one frame of the chain; its check is the decoder's
    unsigned long time_us = 0;
};

class I2cDriver {
public:
    I2cDriver(I2cPort& port, const Settings& s) : port_(port), clock_hz_(s.i2c_clock_hz) {}

    unsigned long clocks_us(std::size_t clocks) const { return static_cast<unsigned long>(static_cast<unsigned long long>(clocks) * 1000000ULL / static_cast<unsigned long long>(clock_hz_)); }

    /// Writes a frame of the chain to a 7-bit address (8 to 119, or 0 for the general call): a bus that is held by somebody else is not started on, the address and each byte need
    /// their acknowledge, nine clocks each, and the stop is ALWAYS given once a start was made, so the lines are never left held by this master.
    I2cSend write(std::uint8_t address, const std::vector<std::uint8_t>& frame) {
        I2cSend r;
        if (frame.empty()) { r.why = "empty_frame"; return r; }
        if (frame.size() > static_cast<std::size_t>(kMaxFrameBytes)) { r.why = "frame_too_long"; return r; }
        if (address != 0 && (address < kI2cFirstUsable || address > kI2cLastUsable)) { r.why = "bad_address"; return r; }
        if (port_.line_held()) { r.time_us = clocks_us(10); r.why = "bus_busy"; return r; }
        r.time_us = clocks_us(1 + 9);
        if (!port_.start(address, false)) { port_.stop(); r.time_us += clocks_us(1); r.why = "no_ack"; return r; }
        for (std::uint8_t b : frame) {
            r.time_us += clocks_us(9);
            if (!port_.write_byte(b)) { port_.stop(); r.time_us += clocks_us(1); r.why = "byte_nack"; return r; }
            ++r.bytes_sent;
        }
        port_.stop();
        r.time_us += clocks_us(1);
        r.ok = true;
        return r;
    }

    /// Reads one frame of the chain from a 7-bit address: the six bytes of the head, then the payload and the two bytes of the check as the head says, with the last byte not
    /// acknowledged. A head that is not the one of a frame ends the read with one more byte, so that the far side lets go of the line. The stop is always given after a start.
    I2cReceive read(std::uint8_t address) {
        I2cReceive r;
        if (address < kI2cFirstUsable || address > kI2cLastUsable) { r.why = "bad_address"; return r; }
        if (port_.line_held()) { r.time_us = clocks_us(10); r.why = "bus_busy"; return r; }
        r.time_us = clocks_us(1 + 9);
        if (!port_.start(address, true)) { port_.stop(); r.time_us += clocks_us(1); r.why = "no_ack"; return r; }
        auto take = [&](bool acknowledge) {
            r.time_us += clocks_us(9);
            r.frame.push_back(port_.read_byte(acknowledge));
        };
        for (int i = 0; i < 6; ++i) take(true);
        const bool head = r.frame[0] == kFrameStart && r.frame[1] == kFrameVersion && r.frame[5] <= kMaxPayload;
        if (head) {
            const std::size_t rest = static_cast<std::size_t>(r.frame[5]) + 2;
            for (std::size_t i = 0; i < rest; ++i) take(i + 1 < rest);
            r.ok = true;
        } else {
            take(false);
            r.frame.clear();
            r.why = "bad_frame";
        }
        port_.stop();
        r.time_us += clocks_us(1);
        return r;
    }

private:
    I2cPort& port_;
    int clock_hz_;
};

// ----------------------------------------------------------------------------- the words of the network (PNPF-048)

constexpr std::size_t kMaxRequestBytes = 2048;

inline const char* status_text(int status) {
    switch (status) {
        case 200: return "OK";
        case 400: return "Bad Request";
        case 401: return "Unauthorized";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 409: return "Conflict";
        case 413: return "Payload Too Large";
        case 429: return "Too Many Requests";
        case 503: return "Service Unavailable";
        default: return "Error";
    }
}

/// The bytes that go back for an answer of the node: the token is never in them.
inline std::string http_bytes(const Response& r) {
    return "HTTP/1.1 " + std::to_string(r.status) + " " + status_text(r.status) + "\r\nContent-Type: application/json\r\nContent-Length: " + std::to_string(r.body.size()) +
           "\r\nConnection: close\r\n\r\n" + r.body;
}

inline std::string lower_text(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

/// Reads the bytes of one request (the request line and the headers, ending in an empty line) and gives them to the node. A request that is too long, that is not whole or that has
/// a body is refused with its own status; the token is read only from `Authorization: Bearer`. Returns the bytes to send back.
inline std::string serve_http(Node& node, const std::string& raw, std::uint32_t source = 0) {
    if (raw.size() > kMaxRequestBytes) return http_bytes({413, error_body("too_large")});
    const std::size_t head_end = raw.find("\r\n\r\n");
    if (head_end == std::string::npos) return http_bytes({400, error_body("bad_request")});
    if (head_end + 4 != raw.size()) return http_bytes({400, error_body("bad_request", "body")});  // the node has no request with a body
    const std::size_t first_end = raw.find("\r\n");
    const std::string line = raw.substr(0, first_end);
    std::string bearer;
    std::size_t pos = first_end + 2;
    while (pos < head_end + 2) {
        std::size_t end = raw.find("\r\n", pos);
        if (end == std::string::npos) end = head_end + 2;
        const std::string header = raw.substr(pos, end - pos);
        const std::size_t colon = header.find(':');
        if (colon != std::string::npos && lower_text(header.substr(0, colon)) == "authorization") {
            std::string value = header.substr(colon + 1);
            const std::size_t start = value.find_first_not_of(' ');
            value = start == std::string::npos ? "" : value.substr(start);
            if (value.size() > 7 && lower_text(value.substr(0, 7)) == "bearer ") bearer = value.substr(7);
        }
        pos = end + 2;
    }
    return http_bytes(node.handle(line, bearer, source));
}

/// The settings kept in storage: a text that cannot be read at all gives the defaults and says so; a text with problems keeps what was good (the token is never in the text).
struct LoadedSettings {
    Settings settings;
    bool from_defaults = false;
    std::vector<Problem> problems;
};

inline LoadedSettings load_settings(const std::string& stored) {
    LoadedSettings out;
    if (stored.empty() || stored.size() > 8192) { out.from_defaults = true; return out; }
    out.problems = parse_settings(stored, out.settings);
    return out;
}

}  // namespace pnp_feeder
