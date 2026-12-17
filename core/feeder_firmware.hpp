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
    MoveResult move(double mm, bool forward) {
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
            ++r.steps;
            r.time_us += period;
        }
        port_.set_enable(false);  // no holding current: a feeder that is not moving does not heat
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
inline std::string serve_http(Node& node, const std::string& raw) {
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
    return http_bytes(node.handle(line, bearer));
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
