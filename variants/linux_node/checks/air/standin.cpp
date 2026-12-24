// air-standin — a stand-in node for the simulated air.
//
// The radio side is MeshCom's own code (lib/external_radio_tcp + lib/external_radio_protocol,
// unchanged); instead of the mesh code there is a script: send these texts at these times,
// print what arrives. One loop pass costs 1 ms, as in the real node.
//
//   air-standin --radio unix:PATH|IPV4:PORT [--clock unix:PATH] [--send MS:TEXT]... [--window MS]
//
// Without --clock it runs on the PC's clock; with it, on the air's (see src/main.cpp).
// --window is for the tests of the clock: the node's own free time in place of what the air
// grants. 0 = ask the air every millisecond; more than the air grants = a node that breaks
// the clock's rule.
// Lines on stdout: "<ms> UP", "<ms> RX rssi=<dBm> snr=<dB> <text>", "<ms> SENT <text>",
// "<ms> BUSY <text>" (it tries again 300 ms later), "<ms> FAILED <text>".
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

#include "xr_client_io.h"

namespace {
using xrio::g_wrote;


// ---- the clock ----
int g_clock_fd = -1;       // -1 = the PC's clock
uint64_t g_base_us = 0;    // air time (or PC time) when this node started
uint64_t g_now_us = 0;     // this node's time since its start
uint64_t g_free_us = 0;    // air time up to which this node may run without asking the air
int64_t g_window_ms = -1;  // --window; -1 = as the air grants

uint64_t pc_us() {
    timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<uint64_t>(ts.tv_sec) * 1000000ULL + ts.tv_nsec / 1000;
}

// Blocks until the air says GO; returns the air's time. The air ending the run ends this node.
uint64_t clock_go() {
    std::string line;
    for (char ch = 0; ch != '\n';) {
        if (::recv(g_clock_fd, &ch, 1, 0) != 1) { std::fflush(stdout); std::exit(0); }
        line += ch;
    }
    unsigned long long t = 0, free_us = 0;
    if (std::sscanf(line.c_str(), "GO %llu %llu", &t, &free_us) != 2) { std::fprintf(stderr, "standin: bad clock line\n"); std::exit(1); }
    g_free_us = g_window_ms < 0 ? free_us : t + static_cast<uint64_t>(g_window_ms) * 1000;
    return t;
}

// Hands over to the air at air time `until_us`; returns the air's time when it lets us go on.
uint64_t clock_wait(uint64_t until_us) {
    const std::string msg = "WAIT " + std::to_string(until_us) + "\n";
    if (::send(g_clock_fd, msg.data(), msg.size(), MSG_NOSIGNAL) != static_cast<ssize_t>(msg.size())) { std::fflush(stdout); std::exit(0); }
    return clock_go();
}

void clock_start(const std::string& addr) {
    if (addr.empty()) { g_base_us = pc_us(); return; }
    sockaddr_un a{};
    a.sun_family = AF_UNIX;
    std::strncpy(a.sun_path, addr.c_str() + 5, sizeof(a.sun_path) - 1);
    g_clock_fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (addr.compare(0, 5, "unix:") != 0 || ::connect(g_clock_fd, reinterpret_cast<sockaddr*>(&a), sizeof(a)) != 0) {
        std::fprintf(stderr, "standin: cannot reach the clock %s\n", addr.c_str());
        std::exit(1);
    }
    g_base_us = clock_go();
}

void sleep_1ms() {
    if (g_clock_fd < 0) {
        ::usleep(1000);
        g_now_us = pc_us() - g_base_us;
        return;
    }
    // The two duties of a node at the air's clock (see src/main.cpp).
    if (g_wrote) {
        g_wrote = false;
        clock_wait(g_base_us + g_now_us);  // the air reads our request at the time we made it
    }
    const uint64_t want = g_base_us + g_now_us + 1000;
    g_now_us = (want < g_free_us ? want : clock_wait(want)) - g_base_us;
}

// ---- the script ----
struct Send { uint64_t at_ms; std::string text; bool done; };
std::vector<Send> g_sends;
int g_in_flight = -1;  // index into g_sends

unsigned long long now_ms() { return g_now_us / 1000; }

void on_rx(void*, const extradio::RxPacket& rx) {
    std::printf("%llu RX rssi=%d snr=%d %.*s\n", now_ms(), rx.rssi / 100, rx.snr / 100,
                static_cast<int>(rx.len), reinterpret_cast<const char*>(rx.data));
}

void on_tx(void*, uint32_t tag, extradio::TxOutcome outcome) {
    Send& s = g_sends[tag];
    g_in_flight = -1;
    if (outcome == extradio::TXO_SUCCESS) {
        s.done = true;
        std::printf("%llu SENT %s\n", now_ms(), s.text.c_str());
    } else if (outcome == extradio::TXO_CHANNEL_BUSY) {
        s.at_ms = now_ms() + 300;
        std::printf("%llu BUSY %s\n", now_ms(), s.text.c_str());
    } else {
        s.done = true;
        std::printf("%llu FAILED %s\n", now_ms(), s.text.c_str());
    }
}

}  // namespace

int main(int argc, char** argv) {
    std::string radio, clock;
    for (int i = 1; i + 1 < argc; i += 2) {
        const std::string a = argv[i], v = argv[i + 1];
        const size_t colon = v.find(':');
        if (a == "--radio") radio = v;
        else if (a == "--clock") clock = v;
        else if (a == "--window") g_window_ms = std::atoll(v.c_str());
        else if (a == "--send" && colon != std::string::npos)
            g_sends.push_back({std::strtoull(v.c_str(), nullptr, 10), v.substr(colon + 1), false});
        else radio.clear();
    }
    if (radio.empty() || argc % 2 != 1) {
        std::fprintf(stderr, "usage: air-standin --radio unix:PATH|IPV4:PORT [--clock unix:PATH] [--send MS:TEXT]... [--window MS]\n");
        return 2;
    }
    std::string host;
    uint16_t port = 0;
    xrio::split_address(radio, host, port);
    const extradio::RadioConfig cfg = xrio::meshcom_setting();
    xrio::Sock sock;
    const extradio::TcpIo io = xrio::io_for(&sock);
    const extradio::AuthSource auth{nullptr, 0, nullptr, nullptr};  // open mode
    extradio::TcpTransport transport;
    transport.setRxSink(on_rx, nullptr);
    transport.setTxSink(on_tx, nullptr);

    clock_start(clock);
    if (!transport.begin(host.c_str(), port, cfg, io, auth, extradio::defaultTimeouts())) {
        std::fprintf(stderr, "standin: the transport refused the radio setting\n");
        return 1;
    }
    bool up = false;
    for (;;) {
        transport.poll(static_cast<uint32_t>(now_ms()));
        if (transport.operational() != up && g_in_flight < 0) {
            up = !up;
            std::printf("%llu %s\n", now_ms(), up ? "UP" : "DOWN");
        }
        for (size_t i = 0; up && g_in_flight < 0 && i < g_sends.size(); ++i) {
            Send& s = g_sends[i];
            if (s.done || s.at_ms > now_ms()) continue;
            g_in_flight = static_cast<int>(i);
            if (!transport.requestTx(reinterpret_cast<const uint8_t*>(s.text.data()),
                                     static_cast<uint16_t>(s.text.size()), static_cast<uint32_t>(now_ms()),
                                     static_cast<uint32_t>(i)))
                g_in_flight = -1;
        }
        if (g_clock_fd < 0) std::fflush(stdout);
        sleep_1ms();
    }
}
