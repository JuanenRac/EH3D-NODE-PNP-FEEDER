// =============================================================================
// EH3D-NODE-PNP-FEEDER - core/machine_port.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The connections of the machine port, with no chip. The loop that serves them also reads the stop button and times the chain of the feeders, so serve() never
// waits for a client: it takes what has arrived, keeps what is not finished for a later turn and returns. A connection that says nothing costs one look at it in each turn.
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

#include "feeder_firmware.hpp"  // kMaxRequestBytes

namespace pnp_feeder {

constexpr int kNothingYet = -1;   // nothing to take, or no room to send, right now

/// The sockets of the port. None of these calls may wait.
class PortSockets {
public:
    virtual ~PortSockets() = default;
    virtual std::uint32_t now_ms() const = 0;
    /// A new connection and the address it comes from, or a negative number when there is none.
    virtual int accept_client(std::uint32_t& source) = 0;
    virtual bool allowed(std::uint32_t) { return true; }
    /// The bytes taken; 0 when the client closed; kNothingYet; any other negative number is an error.
    virtual int receive(int fd, char* data, std::size_t length) = 0;
    /// The bytes sent; kNothingYet; any other negative number is an error.
    virtual int send_some(int fd, const char* data, std::size_t length) = 0;
    virtual void drop(int fd) = 0;
};

class MachinePort {
public:
    static constexpr int kSlots = 4;                  // connections held at once
    static constexpr int kAcceptsPerTurn = 4;
    static constexpr std::uint32_t kRequestMs = 200;  // for a request to arrive whole
    static constexpr std::uint32_t kAnswerMs = 200;   // for the answer to leave

    using Answer = std::function<std::string(const std::string&, std::uint32_t)>;

    /// One turn. `answer` may call serve() again while an order waits: the connection that is being answered is left alone.
    void serve(PortSockets& s, const Answer& answer) {
        for (int i = 0; i < kSlots; ++i) pump(s, i, answer);
        for (int taken = 0; taken < kAcceptsPerTurn; ++taken) {
            std::uint32_t source = 0;
            const int fd = s.accept_client(source);
            if (fd < 0) return;
            const int i = s.allowed(source) ? place(s, source) : -1;
            if (i < 0) { s.drop(fd); continue; }
            Slot& c = slots_[i];
            c.state = State::Reading;
            c.fd = fd;
            c.source = source;
            c.since = s.now_ms();
            c.data.clear();
            c.sent = 0;
            pump(s, i, answer);
        }
    }

private:
    enum class State { Free, Reading, Answering, Sending };
    struct Slot {
        State state = State::Free;
        int fd = -1;
        std::uint32_t source = 0;
        std::uint32_t since = 0;
        std::string data;  // the request while reading, the answer while sending
        std::size_t sent = 0;
    };

    int held_by(std::uint32_t source) const {
        int n = 0;
        for (const Slot& c : slots_)
            if (c.state != State::Free && c.source == source) ++n;
        return n;
    }

    /// A slot for a new connection. When all are taken, the oldest unfinished one of the source that holds the most gives its place, so that one source cannot shut out the others.
    int place(PortSockets& s, std::uint32_t source) {
        for (int i = 0; i < kSlots; ++i)
            if (slots_[i].state == State::Free) return i;
        const std::uint32_t now = s.now_ms();
        int victim = -1, most = 0;
        for (int i = 0; i < kSlots; ++i) {
            const Slot& c = slots_[i];
            if (c.state != State::Reading) continue;
            const int n = held_by(c.source) + (c.source == source ? 1 : 0);
            if (victim < 0 || n > most || (n == most && now - c.since > now - slots_[victim].since)) { victim = i; most = n; }
        }
        if (victim >= 0) release(s, victim);
        return victim;
    }

    void release(PortSockets& s, int i) {
        s.drop(slots_[i].fd);
        slots_[i] = Slot{};
    }

    void pump(PortSockets& s, int i, const Answer& answer) {
        Slot& c = slots_[i];
        if (c.state == State::Reading) read(s, i, answer);
        else if (c.state == State::Sending) flush(s, i);
    }

    void read(PortSockets& s, int i, const Answer& answer) {
        Slot& c = slots_[i];
        bool finished = false;
        char chunk[256];
        while (!finished) {
            const int n = s.receive(c.fd, chunk, sizeof chunk);
            if (n == kNothingYet) break;
            if (n <= 0) { finished = true; break; }
            c.data.append(chunk, static_cast<std::size_t>(n));
            finished = c.data.find("\r\n\r\n") != std::string::npos || c.data.size() > kMaxRequestBytes;
        }
        if (!finished && s.now_ms() - c.since < kRequestMs) return;
        if (c.data.empty()) { release(s, i); return; }
        const std::string request = c.data;
        const std::uint32_t source = c.source;
        c.state = State::Answering;
        c.data = answer(request, source);
        c.state = State::Sending;
        c.since = s.now_ms();
        c.sent = 0;
        flush(s, i);
    }

    void flush(PortSockets& s, int i) {
        Slot& c = slots_[i];
        while (c.sent < c.data.size()) {
            const int n = s.send_some(c.fd, c.data.data() + c.sent, c.data.size() - c.sent);
            if (n == kNothingYet || n == 0) {
                if (s.now_ms() - c.since < kAnswerMs) return;
                break;
            }
            if (n < 0) break;
            c.sent += static_cast<std::size_t>(n);
        }
        release(s, i);
    }

    Slot slots_[kSlots];
};

}  // namespace pnp_feeder
