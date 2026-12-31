// =============================================================================
// EH3D-NODE-PNP-FEEDER - core/feeder_chain.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-PNP-FEEDER - core/feeder_chain.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
// The node's side of the chain: it talks to the feeders through a `Bus` (the serial port of the firmware, or the simulator of the tests), sends a frame again when no
// answer or a bad one comes back, finds the feeders that are there, and runs an advance from the order to the end of the move. A slot that fails `offline_after` times in
// a row is marked offline and no advance is sent to it.
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "feeder_config.hpp"
#include "feeder_frame.hpp"
#include "feeder_transport.hpp"
#include "feeder_unit.hpp"

namespace pnp_feeder {

constexpr std::uint8_t kErrNoAnswer = 100;  // not a code of the bus: nobody answered

class Bus {
public:
    virtual ~Bus() = default;
    /// Sends the bytes and returns what came back within the time (empty when nothing did).
    virtual std::vector<std::uint8_t> exchange(const std::vector<std::uint8_t>& request, std::uint32_t timeout_ms) = 0;
    /// Lets time pass (the firmware sleeps; the simulator runs its feeders).
    virtual void wait(std::uint32_t ms) = 0;
    virtual std::uint32_t now_ms() const = 0;
    /// Called while an advance is waited for: the transport hands to Node::handle what arrived in the meantime, so that a stop can be given and the server is heard.
    /// A transport that delivers nothing here leaves the node deaf while a tape moves.
    virtual void listen() {}
    /// The level of the pin of the stop button: true while the loop is open (pressed or broken). A board that cannot read it answers true, the safe side.
    virtual bool read_stop_level(int pin) { (void)pin; return true; }
    /// What the bus under the node counted (the simulator fills it; a bus that does not count answers zeros).
    virtual LinkStats link_stats() const { return LinkStats(); }
};

inline const char* error_text(std::uint8_t code) {
    switch (code) {
        case kErrBadCommand: return "bad_command";
        case kErrBadArgument: return "bad_argument";
        case kErrBusy: return "busy";
        case kErrFault: return "fault";
        case kErrEmpty: return "empty";
        case kErrTension: return "tension";
        case kErrDisabled: return "disabled";
        case kErrSafe: return "safe_state";
        case kErrStillActive: return "still_active";
        case kErrRetractOff: return "retract_off";
        case kErrNoAnswer: return "no_answer";
        default: return "error";
    }
}

struct SlotInfo {
    bool online = false;
    bool seen = false;          // a status was read at least once
    int fails = 0;              // exchanges without a good answer in a row
    State state = State::Idle;
    Fault fault = Fault::None;
    std::uint16_t remaining = kCountUnknown;
    std::uint8_t flags = 0;     // 1 tape, 2 pocket, 4 tension ok, 8 film clear, 16 low
    std::uint8_t pitch = 0;
    std::uint8_t fw[3] = {0, 0, 0};
};

struct Reply {
    bool ok = false;
    std::uint8_t error = 0;
    Frame frame;
    int attempts = 0;
};

/// What a stop to all reached: the slots that answered that they are still, and those that did not.
struct HaltResult {
    int asked = 0;
    std::vector<int> unconfirmed;
    bool confirmed() const { return asked > 0 && unconfirmed.empty(); }
};

struct Outcome {
    bool ok = false;
    std::string why = "ok";   // ok, or the text of the refusal, or timeout
    int slot = 0;
};

class Controller {
public:
    Controller(Bus& bus, const Settings& settings)
        : bus_(bus), cfg_(settings), slots_(static_cast<std::size_t>(settings.slots) + 1), asked_pitch_(static_cast<std::size_t>(settings.slots) + 1, 0) {}

    const SlotInfo& slot(int n) const { return slots_[static_cast<std::size_t>(n)]; }
    int slot_count() const { return cfg_.slots; }
    unsigned long exchanges() const { return exchanges_; }
    unsigned long retries() const { return retries_; }
    unsigned long bus_errors() const { return errors_; }

    /// What to do each time an advance has waited a little (the node listens and keeps its watch over the server).
    void while_waiting(std::function<void()> fn) { waiting_ = std::move(fn); }

    /// Stops every feeder at once, and ends an advance that is being waited for. A stop to all is not answered, so every feeder that was ever heard is then told on its own, and
    /// its answer is what says that it is still.
    HaltResult halt() {
        halted_ = true;
        broadcast(kCmdStop);
        HaltResult result;
        for (int n = 1; n <= cfg_.slots; ++n) {
            const SlotInfo& s = slots_[static_cast<std::size_t>(n)];
            if (!s.seen && !s.online) continue;
            ++result.asked;
            const Reply r = request(static_cast<std::uint8_t>(n), kCmdStop);
            if (!r.ok || s.state == State::Advancing || s.state == State::Retracting) result.unconfirmed.push_back(n);
        }
        return result;
    }

    /// One command to one feeder, sent again up to `bus_retries` times when nothing good comes back.
    Reply request(std::uint8_t addr, std::uint8_t cmd, const std::vector<std::uint8_t>& payload = {}) {
        Reply r;
        Frame f;
        f.addr = addr; f.cmd = cmd; f.seq = ++seq_; f.payload = payload;
        const std::vector<std::uint8_t> bytes = encode(f);
        for (int attempt = 0; attempt <= cfg_.bus_retries; ++attempt) {
            ++r.attempts;
            ++exchanges_;
            if (attempt > 0) ++retries_;
            Decoder d;
            d.push(bus_.exchange(bytes, static_cast<std::uint32_t>(cfg_.reply_timeout_ms)));
            Frame got;
            bool have = false;
            while (d.next(got)) { if (got.seq == f.seq && got.addr == kAddrNode) { have = true; break; } }
            if (!have) { ++errors_; continue; }
            r.frame = got;
            if (got.cmd == kCmdError) {
                r.error = got.payload.empty() ? static_cast<uint8_t>(kErrBadCommand) : got.payload[0];
                note(addr, true);
                // an error answer carries no status: ask for it, so that what the node shows is what the feeder holds
                if (cmd != kCmdStatus && cmd != kCmdPing && addr != kAddrAll) request(addr, kCmdStatus);
                return r;
            }
            r.ok = true;
            note(addr, true);
            update(addr, got);
            if (cmd == kCmdSetPitch && addr >= 1 && addr <= cfg_.slots && payload.size() == 1) asked_pitch_[addr] = payload[0];
            return r;
        }
        r.error = kErrNoAnswer;
        note(addr, false);
        return r;
    }

    /// A command to all the feeders: not answered, so it is sent twice (the bus is noisy).
    void broadcast(std::uint8_t cmd, const std::vector<std::uint8_t>& payload = {}) {
        Frame f;
        f.addr = kAddrAll; f.cmd = cmd; f.seq = ++seq_; f.payload = payload;
        const std::vector<std::uint8_t> bytes = encode(f);
        bus_.exchange(bytes, 5);
        bus_.exchange(bytes, 5);
    }

    /// Gives the feeders their addresses in the order of the chain (automatic addressing, off unless the settings ask for it). Every feeder is released first and the node
    /// checks that none still answers on a slot, so that an address is never given twice; then slot 1, 2, 3... go to the first feeder without an address, one by one, each one
    /// confirmed with a ping on its new address (which is what lets the next feeder of the chain take its own). Returns how many feeders got an address, or -1 when the
    /// release was not heard by all of them (nothing is assigned then).
    int enumerate() {
        if (!cfg_.auto_address) return 0;
        bool clear = false;
        for (int round = 0; round < 3 && !clear; ++round) {
            broadcast(kCmdRelease);
            clear = true;
            for (int n = 1; n <= cfg_.slots && clear; ++n) if (probe(static_cast<std::uint8_t>(n))) clear = false;
        }
        for (int n = 1; n <= cfg_.slots; ++n) slots_[static_cast<std::size_t>(n)] = SlotInfo();
        if (!clear) return -1;
        int given = 0;
        for (int n = 1; n <= cfg_.slots; ++n) {
            if (!assign_one(static_cast<std::uint8_t>(n))) break;
            ++given;
        }
        return given;
    }

    /// Asks every slot for its status at the start and after a cut of the bus: the ones that answer are online.
    int discover() {
        if (cfg_.auto_address && enumerate() < 0) return 0;  // a release that not every feeder heard: no slot is trusted
        int found = 0;
        for (int n = 1; n <= cfg_.slots; ++n) {
            SlotInfo& s = slots_[static_cast<std::size_t>(n)];
            s.fails = 0;
            Reply r = request(static_cast<std::uint8_t>(n), kCmdPing);
            if (r.ok) ++found; else s.online = false;  // who is there now, not who was there before
        }
        return found;
    }

    /// An advance from the order to the end of the move.
    Outcome advance(int slot_n, int count, bool backward = false) {
        Outcome o;
        o.slot = slot_n;
        if (slot_n < 1 || slot_n > cfg_.slots) { o.ok = false; o.why = "bad_slot"; return o; }
        if (count < 1 || count > 8) { o.ok = false; o.why = "bad_argument"; return o; }
        SlotInfo& s = slots_[static_cast<std::size_t>(slot_n)];
        if (!s.online) { o.ok = false; o.why = "offline"; return o; }
        halted_ = false;
        // a feeder keeps its pitch only while it has power: the one that was asked for is said again before every move
        const std::uint8_t pitch = asked_pitch_[static_cast<std::size_t>(slot_n)];
        if (pitch != 0) {
            const Reply set = request(static_cast<std::uint8_t>(slot_n), kCmdSetPitch, {pitch});
            if (!set.ok) { o.ok = false; o.why = error_text(set.error); return o; }
        }
        Reply r = request(static_cast<std::uint8_t>(slot_n), backward ? kCmdRetract : kCmdAdvance, {static_cast<std::uint8_t>(count)});
        if (!r.ok) {
            o.ok = false;
            // no answer does not say the order was not taken: the tape is stopped, and nobody is told that it did not move
            if (r.error == kErrNoAnswer) { give_up(slot_n); o.why = "move_unknown"; } else o.why = error_text(r.error);
            return o;
        }
        const std::uint32_t limit = move_limit_ms(s.pitch != 0 ? s.pitch : cfg_.pitch_mm, count);
        const std::uint32_t started = bus_.now_ms();
        const std::uint32_t poll = 20;
        // the node is busy with this move and its own heartbeat does not run: the other feeders hear it from here, or a long move would send them all to their safe state
        std::uint32_t beat = bus_.now_ms();
        while (s.state == State::Advancing || s.state == State::Retracting) {
            if (bus_.now_ms() - started >= limit) {
                request(static_cast<std::uint8_t>(slot_n), kCmdStop);
                o.ok = false; o.why = "timeout";
                return o;
            }
            bus_.wait(poll);
            if (waiting_) waiting_();
            if (halted_) {  // a tape that was stopped is not where it was asked to be, whatever the feeder says now
                request(static_cast<std::uint8_t>(slot_n), kCmdStatus);
                o.ok = false; o.why = "stopped";
                return o;
            }
            if (bus_.now_ms() - beat >= static_cast<std::uint32_t>(cfg_.link_lost_ms / 3)) {
                broadcast(kCmdPing);
                beat = bus_.now_ms();
            }
            if (!request(static_cast<std::uint8_t>(slot_n), kCmdStatus).ok) { give_up(slot_n); o.ok = false; o.why = "move_unknown"; return o; }
        }
        switch (s.state) {
            case State::Idle: o.ok = true; o.why = "ok"; break;
            case State::Fault:
            case State::Disabled:
            case State::Safe: o.ok = false; o.why = "fault"; break;
            case State::Empty: o.ok = false; o.why = "empty"; break;
            default: o.ok = false; o.why = "error"; break;
        }
        return o;
    }

private:
    /// How long a move may take: `advance_timeout_ms`, or twice the time its distance (with the repeats of the pocket) needs at the speed of the settings plus a second, when longer.
    std::uint32_t move_limit_ms(int pitch, int count) const {
        const double mm = static_cast<double>(pitch) * count + cfg_.max_retries * cfg_.retry_mm;
        const double needed = mm / cfg_.motion_mm_per_s * 2000.0 + 1000.0;
        const std::uint32_t set = static_cast<std::uint32_t>(cfg_.advance_timeout_ms);
        return needed > set ? static_cast<std::uint32_t>(needed) : set;
    }

    /// Stops a feeder that no longer answers: to all first (heard even when its answers are what is lost), then to it on its own.
    void give_up(int slot_n) {
        broadcast(kCmdStop);
        request(static_cast<std::uint8_t>(slot_n), kCmdStop);
    }

    /// True when something answers a ping on this address (asked up to `bus_retries` + 1 times; no state is changed).
    bool probe(std::uint8_t addr) {
        Frame f;
        f.addr = addr; f.cmd = kCmdPing; f.seq = ++seq_;
        const std::vector<std::uint8_t> bytes = encode(f);
        for (int attempt = 0; attempt <= cfg_.bus_retries; ++attempt) {
            Decoder d;
            d.push(bus_.exchange(bytes, static_cast<std::uint32_t>(cfg_.reply_timeout_ms)));
            Frame got;
            while (d.next(got)) if (got.seq == f.seq && got.addr == kAddrNode) return true;
        }
        return false;
    }

    /// One ASSIGN to the feeders without an address, sent again with the same sequence number when no answer comes; then a ping on the new address.
    bool assign_one(std::uint8_t addr) {
        Frame f;
        f.addr = kAddrUnassigned; f.cmd = kCmdAssign; f.seq = ++seq_; f.payload = {addr};
        const std::vector<std::uint8_t> bytes = encode(f);
        for (int attempt = 0; attempt <= cfg_.bus_retries; ++attempt) {
            ++exchanges_;
            if (attempt > 0) ++retries_;
            Decoder d;
            d.push(bus_.exchange(bytes, static_cast<std::uint32_t>(cfg_.reply_timeout_ms)));
            Frame got;
            while (d.next(got)) {
                if (got.seq != f.seq || got.addr != kAddrNode) continue;
                if (got.cmd != (kCmdAssign | kReplyFlag) || got.payload.size() != 1 || got.payload[0] != addr) return false;
                return request(addr, kCmdPing).ok;
            }
            ++errors_;
        }
        return false;
    }

    void note(std::uint8_t addr, bool good) {
        if (addr < 1 || addr > cfg_.slots) return;
        SlotInfo& s = slots_[addr];
        if (good) { s.fails = 0; s.online = true; }
        else if (++s.fails >= cfg_.offline_after) s.online = false;
    }

    void update(std::uint8_t addr, const Frame& f) {
        if (addr < 1 || addr > cfg_.slots) return;
        SlotInfo& s = slots_[addr];
        if ((f.cmd & 0x7F) == kCmdIdentify && f.payload.size() == 3) { for (int i = 0; i < 3; ++i) s.fw[i] = f.payload[static_cast<std::size_t>(i)]; return; }
        if (f.payload.size() != 6) return;
        s.seen = true;
        s.state = static_cast<State>(f.payload[0]);
        s.fault = static_cast<Fault>(f.payload[1]);
        s.remaining = static_cast<std::uint16_t>((f.payload[2] << 8) | f.payload[3]);
        s.flags = f.payload[4];
        s.pitch = f.payload[5];
    }

    Bus& bus_;
    Settings cfg_;
    std::vector<SlotInfo> slots_;
    std::vector<std::uint8_t> asked_pitch_;  // the pitch set by an order on each slot (0: none)
    std::function<void()> waiting_;
    bool halted_ = false;
    std::uint8_t seq_ = 0;
    unsigned long exchanges_ = 0, retries_ = 0, errors_ = 0;
};

}  // namespace pnp_feeder
