// =============================================================================
// EH3D-NODE-PNP-FEEDER - tests/test_port.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The connections of the machine port on made-up sockets (evidence = simulator). The loop that serves them is the one that reads the stop button, so it may never wait
// for a client: whatever the others do, a request that has arrived is answered and serve() returns.
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "../core/machine_port.hpp"
#include "check.hpp"

using namespace pnp_feeder;

namespace {

struct FakeSockets : PortSockets {
    struct Peer {
        std::uint32_t source = 0;
        std::string to_node;       // what has arrived and was not read yet
        std::string from_node;
        bool hung_up = false;      // the client closed its side
        bool closed = false;       // the node closed
        std::size_t room = 100000; // what the node can send before the socket is full
    };
    std::vector<Peer> peers;
    std::vector<int> backlog;
    std::uint32_t now = 1000;
    std::uint32_t read_cost = 50;  // the time a socket that waits would take from a read that finds nothing
    int empty_reads = 0;           // a read that found nothing: on a socket that waits, each of these is time without the stop button

    int dial(const std::string& text, std::uint32_t source = 1) {
        Peer p;
        p.source = source;
        p.to_node = text;
        peers.push_back(p);
        backlog.push_back(static_cast<int>(peers.size()) - 1);
        return backlog.back();
    }
    std::uint32_t now_ms() const override { return now; }
    int accept_client(std::uint32_t& source) override {
        if (backlog.empty()) return -1;
        const int fd = backlog.front();
        backlog.erase(backlog.begin());
        source = peers[static_cast<std::size_t>(fd)].source;
        return fd;
    }
    int receive(int fd, char* data, std::size_t length) override {
        Peer& p = peers[static_cast<std::size_t>(fd)];
        CHECK(!p.closed);
        if (p.to_node.empty()) {
            if (p.hung_up) return 0;
            ++empty_reads;
            now += read_cost;
            return kNothingYet;
        }
        const std::size_t n = p.to_node.size() < length ? p.to_node.size() : length;
        std::memcpy(data, p.to_node.data(), n);
        p.to_node.erase(0, n);
        return static_cast<int>(n);
    }
    int send_some(int fd, const char* data, std::size_t length) override {
        Peer& p = peers[static_cast<std::size_t>(fd)];
        CHECK(!p.closed);
        if (p.room == 0) return kNothingYet;
        const std::size_t n = length < p.room ? length : p.room;
        p.from_node.append(data, n);
        p.room -= n;
        return static_cast<int>(n);
    }
    void drop(int fd) override {
        CHECK(!peers[static_cast<std::size_t>(fd)].closed);
        peers[static_cast<std::size_t>(fd)].closed = true;
    }
    Peer& peer(int fd) { return peers[static_cast<std::size_t>(fd)]; }
};

const char* const kStop = "POST /api/stop HTTP/1.1\r\n\r\n";

struct Rig {
    FakeSockets net;
    MachinePort port;
    std::vector<std::string> asked;
    void turn() {
        port.serve(net, [this](const std::string& raw, std::uint32_t) {
            asked.push_back(raw);
            return std::string("answer");
        });
        net.now += 10;
    }
};

}  // namespace

TEST(mute_connections_never_hold_the_loop_and_a_stop_behind_them_is_answered) {
    Rig rig;
    for (int i = 0; i < 4; ++i) rig.net.dial("", 9);
    const int stop = rig.net.dial(kStop, 2);
    const std::uint32_t before = rig.net.now;
    rig.turn();
    rig.turn();
    CHECK(rig.net.peer(stop).from_node == "answer");
    CHECK(rig.net.peer(stop).closed);
    CHECK(rig.net.empty_reads <= 8);                  // at most one look at each mute connection in each turn
    CHECK(rig.net.now - before <= 8u * 50u + 20u);
}

TEST(a_flood_of_mute_connections_from_one_source_does_not_push_out_another_one) {
    Rig rig;
    rig.net.read_cost = 1;  // the flood must not use up the time the slow client has
    const int slow = rig.net.dial("POST /api/st", 2);
    rig.turn();
    for (int i = 0; i < 12; ++i) rig.net.dial("", 9);
    for (int i = 0; i < 3; ++i) rig.turn();
    CHECK(!rig.net.peer(slow).closed);
    rig.net.peer(slow).to_node = "op HTTP/1.1\r\n\r\n";
    rig.turn();
    CHECK(rig.net.peer(slow).from_node == "answer");
    CHECK(rig.asked.size() == 1 && rig.asked[0] == kStop);
}

TEST(a_connection_that_never_finishes_is_closed_after_its_time) {
    Rig rig;
    const int mute = rig.net.dial("");
    const int half = rig.net.dial("GET /api/status HTTP/1.1\r\n");
    rig.turn();
    CHECK(!rig.net.peer(mute).closed && !rig.net.peer(half).closed);
    rig.net.now += MachinePort::kRequestMs;
    rig.turn();
    CHECK(rig.net.peer(mute).closed);
    CHECK(rig.net.peer(half).closed);
    CHECK(rig.asked.size() == 1);                     // what did arrive is judged, as before
}

TEST(an_answer_that_does_not_fit_is_sent_in_later_turns_and_a_client_that_reads_nothing_is_dropped) {
    Rig rig;
    const int slow = rig.net.dial(kStop);
    const int stuck = rig.net.dial(kStop);
    rig.net.peer(slow).room = 2;
    rig.net.peer(stuck).room = 0;
    rig.turn();
    CHECK(!rig.net.peer(slow).closed);
    rig.net.peer(slow).room = 100;
    rig.turn();
    CHECK(rig.net.peer(slow).from_node == "answer" && rig.net.peer(slow).closed);
    rig.net.now += MachinePort::kAnswerMs;
    rig.turn();
    CHECK(rig.net.peer(stuck).closed);
}

TEST(a_stop_is_served_while_another_order_waits_for_its_answer) {
    FakeSockets net;
    MachinePort port;
    int inner = 0;
    const int order = net.dial("POST /api/z?n=1&mm=10 HTTP/1.1\r\n\r\n");
    int stop = -1;
    port.serve(net, [&](const std::string&, std::uint32_t) {
        stop = net.dial(kStop);
        port.serve(net, [&](const std::string&, std::uint32_t) { ++inner; return std::string("stopped"); });
        return std::string("done");
    });
    CHECK(inner == 1);
    CHECK(net.peer(stop).from_node == "stopped");
    CHECK(net.peer(order).from_node == "done" && net.peer(order).closed);
}

int main() { return check::run_all("port"); }
