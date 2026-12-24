// test_air — the air's rules, without sockets and without the firmware.
// Every rule is checked next to a control: the same setup with the one thing
// changed that must change the result.
#include <cstdio>
#include <sstream>
#include <string>
#include <vector>

#include "air.h"
#include "layout.h"

namespace {

int g_checks = 0, g_failed = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        ++g_checks;                                                              \
        if (!(cond)) { ++g_failed; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
    } while (0)

// MeshCom's usual setting on 433.175 MHz.
extradio::RadioConfig meshcom() {
    extradio::RadioConfig c{};
    c.freq_hz = 433175000; c.bw_hz = 250000; c.sf = 11; c.cr_denom = 6;
    c.sync_word = 0x2b; c.preamble = 8; c.tx_power_dbm = 10; c.crc = 1; c.ldro = 0;
    return c;
}

air::Layout layout(const std::string& text) {
    air::Layout l;
    std::string err;
    std::istringstream in(text);
    if (!air::parse_layout(in, l, err)) std::printf("layout: %s\n", err.c_str());
    return l;
}

bool layout_fails(const std::string& text, const std::string& want) {
    air::Layout l;
    std::string err;
    std::istringstream in(text);
    return !air::parse_layout(in, l, err) && err.find(want) != std::string::npos;
}

struct Got : air::Air::Sink {
    struct Rx { int node; int16_t rssi, snr; std::vector<uint8_t> data; };
    std::vector<Rx> rx;
    std::vector<int> done;
    void on_rx(int node, int16_t rssi, int16_t snr, const std::vector<uint8_t>& d) override {
        rx.push_back({node, rssi, snr, d});
    }
    void on_tx_done(int node) override { done.push_back(node); }
    int count(int node) const {
        int n = 0;
        for (const Rx& r : rx) n += r.node == node;
        return n;
    }
};

// An air with all nodes of the layout up on MeshCom's setting.
struct World {
    air::Layout lay;
    std::ostringstream log;
    air::Air air;
    Got got;
    explicit World(const std::string& text) : lay(layout(text)), air(lay, &log) {
        air.set_sink(&got);
        for (int i = 0; i < lay.size(); ++i) air.node_up(i, meshcom(), 0);
    }
    bool send(const char* from, uint64_t at_us, size_t len = 50) {
        std::vector<uint8_t> d(len, 0x21);
        return air.tx(lay.index(from), d.data(), d.size(), at_us);
    }
    void run() { while (air.next_event_us() != air::kNever) air.advance(air.next_event_us()); }
};

const uint64_t kToa50 = 657408;  // 50 bytes, SF11 BW250 CR4/6 preamble 8, CRC: 80.25 symbols of 8.192 ms

void test_layout() {
    air::Layout l = layout("seed 7\nnode A\nnode B # x\nnode C\n"
                           "link A B loss=0.25 delay=20 rssi=-95.5 snr=-7.5\nlink C > A\n");
    CHECK(l.seed == 7 && l.size() == 3);
    CHECK(l.link(0, 1).heard && l.link(1, 0).heard);
    CHECK(l.link(0, 1).loss == 0.25 && l.link(0, 1).delay_us == 20000);
    CHECK(l.link(1, 0).rssi_cdbm == -9550 && l.link(1, 0).snr_cdb == -750);
    CHECK(l.link(2, 0).heard && !l.link(0, 2).heard);  // one direction only
    CHECK(!l.link(1, 2).heard);                        // no line = not heard
    CHECK(layout_fails("node A\nnode B\nlink A B los=1\n", "line 3"));
    CHECK(layout_fails("node A\nlink A B\n", "unknown node B"));
    CHECK(layout_fails("node A\nnode A\n", "twice"));
    CHECK(layout_fails("node A\nnode B\nlink A B\nlink B > A\n", "given twice"));
    CHECK(layout_fails("node A\nnode B\nlink A B loss=1.5\n", "line 3"));
    CHECK(layout_fails("nodes A\n", "unknown word"));
    const air::Layout late = layout("node A\nnode B start=7000\n");
    CHECK(late.start_us[0] == 0 && late.start_us[1] == 7000000);
    CHECK(layout_fails("node A begin=5\n", "line 1"));
    CHECK(layout_fails("node A start=soon\n", "line 1"));
    CHECK(layout_fails("seed 1\n", "no node"));
}

void test_time_on_air() {
    extradio::RadioConfig c = meshcom();
    CHECK(air::time_on_air_us(c, 50) == kToa50);
    c.bw_hz = 125000; c.sf = 7; c.cr_denom = 5;
    CHECK(air::time_on_air_us(c, 10) == 41216);  // the known 41.216 ms of SF7/125 kHz/4/5, 10 bytes
    CHECK(air::time_on_air_us(c, 100) > air::time_on_air_us(c, 10));
}

void test_delivery() {
    World w("node A\nnode B\nnode C\nlink A B delay=20 rssi=-101 snr=4\n");
    CHECK(w.send("A", 1000));
    CHECK(w.air.next_event_us() == 1000 + kToa50);  // A's frame ends
    w.air.advance(1000 + kToa50);
    CHECK(w.got.done.size() == 1 && w.got.done[0] == 0);
    CHECK(w.got.rx.empty());  // B's copy is still 20 ms away
    w.air.advance(1000 + kToa50 + 20000);
    CHECK(w.got.rx.size() == 1 && w.got.rx[0].node == 1);
    CHECK(w.got.rx[0].rssi == -10100 && w.got.rx[0].snr == 400 && w.got.rx[0].data.size() == 50);
    CHECK(w.got.count(2) == 0);  // C has no link
    CHECK(w.log.str().find("TX A #1 len=50 toa_us=657408 hex=2121") != std::string::npos);
    CHECK(w.log.str().find("678408 RX B #1 from=A rssi_cdbm=-10100 snr_cdb=400") != std::string::npos);
}

void test_hidden_node() {
    const char* text = "node A\nnode B\nnode C\nlink A B\nlink C B\n";  // A and C do not hear each other
    World w(text);
    CHECK(w.send("A", 0));
    CHECK(w.send("C", 100000));  // C hears nothing, sends into A's frame
    w.run();
    CHECK(w.got.count(1) == 0);
    CHECK(w.log.str().find("LOST B #1 from=A why=collision") != std::string::npos);
    CHECK(w.log.str().find("LOST B #2 from=C why=collision") != std::string::npos);

    World control(text);  // control: C sends after A's frame has ended
    CHECK(control.send("A", 0));
    control.air.advance(kToa50);
    CHECK(control.send("C", kToa50));
    control.run();
    CHECK(control.got.count(1) == 2);
}

void test_channel_busy() {
    const char* text = "node A\nnode B\nnode C\nlink A B\nlink C B\nlink A C\n";  // now C hears A
    World w(text);
    CHECK(w.send("A", 0));
    CHECK(!w.send("C", 100000));  // C hears A's frame: busy, nothing sent
    CHECK(w.log.str().find("100000 BUSY C len=50 hears=#1") != std::string::npos);
    w.run();
    CHECK(w.got.count(1) == 1 && w.got.count(2) == 1);
    CHECK(w.send("C", kToa50));  // free again when A's frame is over

    World early(text);  // inside the channel check time C cannot hear A yet: both send, B gets none
    CHECK(early.send("A", 0));
    CHECK(early.send("C", 1000));
    early.run();
    CHECK(early.got.count(1) == 0);
    CHECK(early.log.str().find("LOST C #1 from=A why=sending") != std::string::npos);
    CHECK(early.log.str().find("LOST A #2 from=C why=sending") != std::string::npos);

    World again(text);  // a node cannot start a second frame while its first is on the air
    CHECK(again.send("A", 0));
    CHECK(!again.send("A", 1000));
}

void test_other_channel() {
    World w("node A\nnode B\nlink A B\n");
    extradio::RadioConfig other = meshcom();
    other.sf = 12;
    w.air.node_up(1, other, 0);
    CHECK(w.send("A", 0));
    w.run();
    CHECK(w.got.rx.empty());  // control with the same setting: test_delivery
}

// The clock's promise rests on this: no frame is shorter than shortest_frame_us().
void test_shortest_frame() {
    World w("node A\nnode B\nlink A B\n");
    const uint64_t shortest = w.air.shortest_frame_us();
    CHECK(shortest == air::time_on_air_us(meshcom(), 0));
    CHECK(w.send("A", 1000, 1));  // the shortest frame a node can ask for
    CHECK(w.air.next_event_us() >= 1000 + shortest);
    extradio::RadioConfig fast = meshcom();
    fast.sf = 7;
    w.air.node_up(1, fast, 2000);  // one faster radio shortens it for all
    CHECK(w.air.shortest_frame_us() == air::time_on_air_us(fast, 0) && w.air.shortest_frame_us() < shortest);
    w.air.node_down(0, 3000);
    w.air.node_down(1, 3000);
    CHECK(w.air.shortest_frame_us() == air::kNever);  // nobody up: nobody can send
}

void test_node_down() {
    World w("node A\nnode B\nlink A B\n");
    CHECK(w.send("A", 0));
    w.air.node_down(1, 1000);
    w.run();
    CHECK(w.got.rx.empty());
    CHECK(w.log.str().find("LOST B #1 from=A why=down") != std::string::npos);
    CHECK(!w.send("B", kToa50 + 1));  // a node that is down cannot send
}

std::string lossy_run(uint64_t seed, double loss, int* received) {
    World w("seed " + std::to_string(seed) + "\nnode A\nnode B\nnode C\nlink A B loss=" +
            std::to_string(loss) + "\nlink A C\n");
    for (int i = 0; i < 200; ++i) {
        w.send("A", i * 1000000ULL);
        w.run();
    }
    *received = w.got.count(1);
    CHECK(w.got.count(2) == 200);  // the other link loses nothing
    return w.log.str();
}

void test_loss_and_replay() {
    int n1 = 0, n2 = 0, n3 = 0, none = 0, all = 0;
    const std::string a = lossy_run(42, 0.5, &n1);
    const std::string b = lossy_run(42, 0.5, &n2);
    const std::string c = lossy_run(43, 0.5, &n3);
    CHECK(a == b && n1 == n2);  // same file, same seed: same result
    CHECK(a != c);              // control: another seed loses other frames
    CHECK(n1 > 70 && n1 < 130);
    lossy_run(42, 1.0, &none);
    lossy_run(42, 0.0, &all);
    CHECK(none == 0 && all == 200);
}

}  // namespace

int main() {
    test_layout();
    test_time_on_air();
    test_delivery();
    test_hidden_node();
    test_channel_busy();
    test_other_channel();
    test_shortest_frame();
    test_node_down();
    test_loss_and_replay();
    std::printf("test_air: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed == 0 ? 0 : 1;
}
