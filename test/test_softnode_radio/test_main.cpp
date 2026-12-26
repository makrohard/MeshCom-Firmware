// Unit checks of the radio part (variants/linux_node/radio) on sockets of this PC, without a node and without
// a radio: the start settings it takes and refuses, the one connection it sends to the air or bridge, and the
// word to the air's clock after a write. What the whole node does with them: checks/radio.py.
// The settings are read once per process, so each step is a child process.
#include <unity.h>

#include <arpa/inet.h>
#include <cerrno>
#include <filesystem>
#include <fstream>
#include <netinet/in.h>
#include <poll.h>
#include <string>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <vector>

#include "../../variants/linux_node/checks/unit_child.h"
#include "port.h"
#include "port_radio.h"

static std::filesystem::path s_dir;

void setUp() {
    std::string name = (std::filesystem::temp_directory_path() / "softnode_radio-XXXXXX").string();
    TEST_ASSERT_NOT_NULL(mkdtemp(name.data()));
    s_dir = name;
}
void tearDown() {
    unit_child::end_all();
    std::filesystem::remove_all(s_dir);
}

// A new node with these start settings whose radio part has started, then `step`; its exit code is the answer.
static pid_t start(std::vector<std::string> settings, const std::function<int()> &step) {
    return unit_child::start([&] {
        settings.insert(settings.begin(), {"test", "--dir=" + (s_dir / "node").string()});
        std::vector<char *> argv;
        for (std::string &word : settings) argv.push_back(word.data());
        port_init(static_cast<int>(argv.size()), argv.data());
        port_radio_init();
        return step();
    });
}
static int starts_with(const std::vector<std::string> &settings) {
    return unit_child::finish(start(settings, [] { return 0; }));
}

static void test_a_radio_value_that_cannot_work_ends_the_start() {
    for (const char *wrong : {"127.0.0.1:7000", "udp:127.0.0.1:7000", "tcp:localhost:7000", "tcp::7000", "tcp:127.0.0.1",
                              "tcp:127.0.0.1:", "tcp:127.0.0.1:0", "tcp:127.0.0.1:65536", "tcp:127.0.0.1:70x", "unix:"})
        TEST_ASSERT_EQUAL_MESSAGE(64, starts_with({std::string("--radio=") + wrong}), wrong);
    for (const char *right : {"tcp:127.0.0.1:1", "tcp:127.0.0.1:65535", "unix:nobody"})
        TEST_ASSERT_EQUAL_MESSAGE(0, starts_with({std::string("--radio=") + right}), right);
    // A real radio may be behind tcp: refused with a simulated clock; a Unix socket is taken there.
    TEST_ASSERT_EQUAL(64, starts_with({"--clock=sim", "--radio=tcp:127.0.0.1:1"}));
    TEST_ASSERT_EQUAL(0, starts_with({"--clock=sim", "--radio=unix:nobody"}));
    // The path of a Unix socket holds 107 bytes.
    TEST_ASSERT_EQUAL(64, starts_with({"--radio=unix:" + std::string(108, 'x')}));
    TEST_ASSERT_EQUAL(0, starts_with({"--radio=unix:" + std::string(107, 'x')}));
}

// What the node takes from a password file that holds `text`: 0 = exactly `password`.
static int password_from(const std::string &text, const std::string &password) {
    std::string file = (s_dir / "password").string();
    std::ofstream(file, std::ios::binary) << text;
    return unit_child::finish(start({"--radio=unix:nobody", "--radio_password_file=" + file},
                                    [&] { return port_radio_password() == password ? 0 : 1; }));
}

static void test_the_password_file_follows_the_bridges_rule() {
    TEST_ASSERT_EQUAL(0, password_from("proof word", "proof word"));
    TEST_ASSERT_EQUAL(0, password_from("proof word\n", "proof word"));
    TEST_ASSERT_EQUAL(0, password_from("proof word\r\n", "proof word"));
    TEST_ASSERT_EQUAL(0, password_from("proof word\r", "proof word\r"));   // a CR alone is part of the password
    TEST_ASSERT_EQUAL(0, password_from(" proof word \n\n", " proof word \n"));
    TEST_ASSERT_EQUAL(0, password_from(std::string(4096, 'x'), std::string(4096, 'x')));
    // Refused, never "no password": empty, only a line end, a zero byte in it, too large, no file.
    TEST_ASSERT_EQUAL(64, password_from("", ""));
    TEST_ASSERT_EQUAL(64, password_from("\n", ""));
    TEST_ASSERT_EQUAL(64, password_from(std::string("proof\0word\n", 11), "proof"));
    TEST_ASSERT_EQUAL(64, password_from(std::string(4097, 'x'), std::string(4096, 'x')));
    TEST_ASSERT_EQUAL(64, starts_with({"--radio=unix:nobody", "--radio_password_file=" + (s_dir / "none").string()}));
}

// A TCP port of 127.0.0.1 that takes connections; `at` gets its address.
static int listener(sockaddr_in &at) {
    at = {};
    at.sin_family = AF_INET;
    at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t size = sizeof(at);
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    TEST_ASSERT_EQUAL(0, bind(fd, reinterpret_cast<sockaddr *>(&at), size));
    TEST_ASSERT_EQUAL(0, listen(fd, 4));
    TEST_ASSERT_EQUAL(0, getsockname(fd, reinterpret_cast<sockaddr *>(&at), &size));
    return fd;
}
// A new TCP socket connected to `to` the way MeshCom's code does it.
static int connected(const sockaddr_in &to) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    return connect(fd, reinterpret_cast<const sockaddr *>(&to), sizeof(to)) == 0 ? fd : -1;
}
static int peer_port(int fd) {
    sockaddr_in peer = {};
    socklen_t size = sizeof(peer);
    return getpeername(fd, reinterpret_cast<sockaddr *>(&peer), &size) == 0 ? ntohs(peer.sin_port) : -1;
}
static sockaddr_in placeholder() {
    sockaddr_in at = {};
    at.sin_family = AF_INET;
    at.sin_port = htons(EXTERNAL_RADIO_PORT);
    at.sin_addr.s_addr = inet_addr(EXTERNAL_RADIO_HOST);
    return at;
}
// Where a connection to `to` ends within half a second: the port of the other end, -1 = nowhere.
static int reached_port(const sockaddr_in &to) {
    int fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
    connect(fd, reinterpret_cast<const sockaddr *>(&to), sizeof(to));
    pollfd one = {fd, POLLOUT, 0};
    poll(&one, 1, 500);
    return peer_port(fd);
}

static void test_only_the_glues_connection_goes_to_the_bridge() {
    sockaddr_in bridge, server;
    int bridge_fd = listener(bridge), server_fd = listener(server);
    pid_t node = start({"--radio=tcp:127.0.0.1:" + std::to_string(ntohs(bridge.sin_port))}, [&] {
        if (peer_port(connected(placeholder())) != ntohs(bridge.sin_port)) return 1;
        if (peer_port(connected(server)) != ntohs(server.sin_port)) return 2;
        // The placeholder's address with another port and its port at another address are not the placeholder.
        sockaddr_in other_port = placeholder(), other_host = placeholder();
        other_port.sin_port = htons(EXTERNAL_RADIO_PORT + 1);
        other_host.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        if (reached_port(other_port) == ntohs(bridge.sin_port)) return 3;
        return reached_port(other_host) == ntohs(bridge.sin_port) ? 4 : 0;
    });
    TEST_ASSERT_EQUAL(0, unit_child::finish(node));
    close(bridge_fd);
    close(server_fd);
}

static void test_a_node_without_radio_setting_gets_no_connection() {
    pid_t node = start({}, [] { return connected(placeholder()) < 0 && errno == ECONNREFUSED ? 0 : 1; });
    TEST_ASSERT_EQUAL(0, unit_child::finish(node));
}

static int unix_listener(const std::filesystem::path &path) {
    sockaddr_un at = {};
    at.sun_family = AF_UNIX;
    snprintf(at.sun_path, sizeof(at.sun_path), "%s", path.c_str());
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    TEST_ASSERT_EQUAL(0, bind(fd, reinterpret_cast<sockaddr *>(&at), sizeof(at)));
    TEST_ASSERT_EQUAL(0, listen(fd, 1));
    return fd;
}
static bool readable(int fd) {
    pollfd one = {fd, POLLIN, 0};
    return poll(&one, 1, 10000) == 1;
}

// This test is the air: it lets the node run freely up to 1 s of simulated time. The node says WAIT below that
// for one reason only: it wrote to the air. It writes to another socket at 100 us and to the air at 500 us.
static void test_the_airs_clock_is_told_after_a_write_to_the_air_only() {
    int clock_fd = unix_listener(s_dir / "clock"), air_fd = unix_listener(s_dir / "air");
    pid_t node = start({"--clock=sim:unix:" + (s_dir / "clock").string(), "--radio=unix:" + (s_dir / "air").string()}, [] {
        port_sched_start("test");  // simulated time passes for a task only
        int other[2];
        int radio = connected(placeholder());
        if (radio < 0 || socketpair(AF_UNIX, SOCK_STREAM, 0, other) != 0) return 1;
        port_sleep_us(100);
        if (send(other[0], "x", 1, 0) != 1) return 2;
        port_sleep_us(400);
        if (send(radio, "x", 1, 0) != 1) return 3;
        port_sleep_us(100);
        return 0;
    });
    TEST_ASSERT_TRUE(readable(clock_fd));
    FILE *clock = fdopen(accept(clock_fd, nullptr, nullptr), "r+");
    fputs("GO 0 1000000\n", clock);
    fflush(clock);
    char line[64] = "";
    std::vector<long> waits;
    while (readable(fileno(clock)) && fgets(line, sizeof(line), clock)) {
        waits.push_back(atol(line + 5));
        fprintf(clock, "GO %ld 1000000\n", waits.back());
        fflush(clock);
    }
    fclose(clock);
    close(clock_fd);
    close(air_fd);
    TEST_ASSERT_EQUAL(0, unit_child::finish(node));
    TEST_ASSERT_EQUAL(1, waits.size());
    TEST_ASSERT_INT_WITHIN(10, 505, waits[0]);   // at the write, not only at the end of the sleep after it
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_a_radio_value_that_cannot_work_ends_the_start);
    RUN_TEST(test_the_password_file_follows_the_bridges_rule);
    RUN_TEST(test_only_the_glues_connection_goes_to_the_bridge);
    RUN_TEST(test_a_node_without_radio_setting_gets_no_connection);
    RUN_TEST(test_the_airs_clock_is_told_after_a_write_to_the_air_only);
    return UNITY_END();
}
