// Unit checks of the net part's link wraps and lookup (variants/linux_node/net/src/net_node.cpp), with plain
// sockets inside this process. One process is one node: this one has the network on, an own address and
// one port setting. test_softnode_net_off is the same node with the network off.
#include <unity.h>

#include <arpa/inet.h>
#include <cerrno>
#include <filesystem>
#include <netinet/in.h>
#include <poll.h>
#include <string>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "lwip/dns.h"
#include "net_node.h"
#include "port.h"

static std::filesystem::path s_dir;
static std::string s_address;  // this run's own loopback address: two runs at once do not meet
static const int WEB = 18080;  // where this node listens when the firmware asks for port 80

void setUp() {}
void tearDown() {}

static sockaddr_in any_address(int port) {
    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(port);
    return address;
}

static int bind_any(int fd, int port) {
    sockaddr_in address = any_address(port);
    return bind(fd, (sockaddr *)&address, sizeof(address));
}

static std::string bound_to(int fd) {
    sockaddr_in address = {};
    socklen_t size = sizeof(address);
    char text[INET_ADDRSTRLEN];
    getsockname(fd, (sockaddr *)&address, &size);
    return std::string(inet_ntop(AF_INET, &address.sin_addr, text, sizeof(text))) + ":"
           + std::to_string(ntohs(address.sin_port));
}

static void test_a_bind_lands_on_the_nodes_address_and_port_setting() {
    int web = socket(AF_INET, SOCK_STREAM, 0), other = socket(AF_INET, SOCK_STREAM, 0);
    TEST_ASSERT_EQUAL(0, bind_any(web, 80));
    TEST_ASSERT_EQUAL_STRING((s_address + ":" + std::to_string(WEB)).c_str(), bound_to(web).c_str());
    // A port without a setting stays as asked.
    TEST_ASSERT_EQUAL(0, bind_any(other, WEB + 1));
    TEST_ASSERT_EQUAL_STRING((s_address + ":" + std::to_string(WEB + 1)).c_str(), bound_to(other).c_str());
    close(web);
    close(other);
}

static void test_a_second_bind_to_the_same_place_is_refused() {
    int first = socket(AF_INET, SOCK_STREAM, 0), second = socket(AF_INET, SOCK_STREAM, 0);
    TEST_ASSERT_EQUAL(0, bind_any(first, 80));
    errno = 0;
    TEST_ASSERT_EQUAL(-1, bind_any(second, 80));  // says "[NET ]...cannot open port" on stderr
    TEST_ASSERT_EQUAL(EADDRINUSE, errno);
    close(first);
    close(second);
}

static int udp_socket_with_reuse() {
    int fd = socket(AF_INET, SOCK_DGRAM, 0), on = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
    return fd;
}

static void test_a_second_udp_socket_does_not_share_the_port() {
    // The framework's WiFiUDP asks for address reuse before it binds. Linux would then give a second
    // node on the same address the same UDP port, and no line would say so.
    int first = udp_socket_with_reuse(), second = udp_socket_with_reuse(), elsewhere = udp_socket_with_reuse();
    TEST_ASSERT_EQUAL(0, bind_any(first, 1990));
    errno = 0;
    TEST_ASSERT_EQUAL(-1, bind_any(second, 1990));  // says "[NET ]...cannot open port" on stderr
    TEST_ASSERT_EQUAL(EADDRINUSE, errno);
    // Control: the same port on another address is free.
    sockaddr_in other = any_address(1990);
    inet_pton(AF_INET, (s_address.substr(0, s_address.size() - 1) + "2").c_str(), &other.sin_addr);
    TEST_ASSERT_EQUAL(0, bind(elsewhere, (sockaddr *)&other, sizeof(other)));
    close(first);
    close(second);
    close(elsewhere);
}

static void test_a_unix_socket_is_bound_as_asked() {
    sockaddr_un address = {};
    address.sun_family = AF_UNIX;
    snprintf(address.sun_path, sizeof(address.sun_path), "%s", (s_dir / "socket").c_str());
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    TEST_ASSERT_EQUAL(0, bind(fd, (sockaddr *)&address, sizeof(address)));
    TEST_ASSERT_TRUE(std::filesystem::exists(s_dir / "socket"));
    close(fd);
}

static void test_the_network_is_on_and_a_socket_is_an_internet_socket() {
    int fd = socket(AF_INET, SOCK_DGRAM, 0), domain = 0;
    socklen_t size = sizeof(domain);
    TEST_ASSERT_EQUAL(0, net_node_off());
    TEST_ASSERT_EQUAL(0, getsockopt(fd, SOL_SOCKET, SO_DOMAIN, &domain, &size));
    TEST_ASSERT_EQUAL(AF_INET, domain);
    close(fd);
}

// The framework's WiFiClient::connected() reads no bytes and takes the state of the connection from errno.
// Asked the same way here, each time with the left-over errno of some other call.
static int read_nothing(int fd) {
    char byte;
    errno = ECONNRESET;
    return (int)recv(fd, &byte, 0, MSG_DONTWAIT);
}

static void test_a_read_of_no_bytes_tells_an_open_connection_from_a_closed_one() {
    int listener = socket(AF_INET, SOCK_STREAM, 0), browser = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in to = any_address(WEB);
    inet_pton(AF_INET, s_address.c_str(), &to.sin_addr);
    TEST_ASSERT_EQUAL(0, bind_any(listener, 80));
    TEST_ASSERT_EQUAL(0, listen(listener, 1));
    TEST_ASSERT_EQUAL(0, connect(browser, (sockaddr *)&to, sizeof(to)));
    int node = accept(listener, NULL, NULL);
    TEST_ASSERT_TRUE(node >= 0);
    pollfd arrives = {node, POLLIN, 0};
    char byte = 0;

    TEST_ASSERT_EQUAL(-1, read_nothing(node));  // open, nothing waiting
    TEST_ASSERT_EQUAL(EWOULDBLOCK, errno);

    TEST_ASSERT_EQUAL(1, send(browser, "x", 1, 0));
    TEST_ASSERT_EQUAL(1, poll(&arrives, 1, 5000));
    TEST_ASSERT_EQUAL(0, read_nothing(node));  // open, data waiting
    TEST_ASSERT_EQUAL(0, errno);
    TEST_ASSERT_EQUAL(1, recv(node, &byte, 1, 0));  // a read of bytes is passed on
    TEST_ASSERT_EQUAL('x', byte);

    close(browser);
    TEST_ASSERT_EQUAL(1, poll(&arrives, 1, 5000));
    TEST_ASSERT_EQUAL(0, read_nothing(node));  // the other side closed
    TEST_ASSERT_EQUAL(ENOTCONN, errno);
    close(node);
    close(listener);
}

static void test_a_name_is_looked_up_and_an_unknown_one_gives_nothing() {
    TEST_ASSERT_EQUAL_HEX32(htonl(INADDR_LOOPBACK), net_node_lookup("localhost"));
    TEST_ASSERT_EQUAL_HEX32(htonl(0x7f000109), net_node_lookup("127.0.1.9"));
    TEST_ASSERT_EQUAL_HEX32(0, net_node_lookup("no-such-host.invalid"));
    TEST_ASSERT_EQUAL_HEX32(0, net_node_lookup(NULL));
}

static void test_the_lwip_names_give_the_same_answers() {
    ip_addr_t found = {};
    ip4_addr_t literal = {};
    TEST_ASSERT_EQUAL(ERR_OK, dns_gethostbyname("localhost", &found, NULL, NULL));
    TEST_ASSERT_EQUAL_HEX32(htonl(INADDR_LOOPBACK), ip_2_ip4(&found)->addr);
    TEST_ASSERT_EQUAL(ERR_ARG, dns_gethostbyname("no-such-host.invalid", &found, NULL, NULL));
    TEST_ASSERT_EQUAL(1, ip4addr_aton("127.0.1.9", &literal));
    TEST_ASSERT_EQUAL_HEX32(htonl(0x7f000109), literal.addr);
    TEST_ASSERT_EQUAL(0, ip4addr_aton("localhost", &literal));
}

int main() {
    int pid = getpid();
    s_address = "127." + std::to_string(1 + pid / 256 % 254) + "." + std::to_string(pid % 256) + ".1";
    s_dir = std::filesystem::temp_directory_path() / ("test_softnode_net." + std::to_string(pid));
    std::filesystem::remove_all(s_dir);
    std::filesystem::create_directories(s_dir);
    std::string dir = "--dir=" + s_dir.string(), address = "--net_addr=" + s_address,
                port = "--net_port_80=" + std::to_string(WEB);
    char program[] = "test";
    char *argv[] = {program, dir.data(), address.data(), port.data()};
    port_init(4, argv);

    UNITY_BEGIN();
    RUN_TEST(test_a_bind_lands_on_the_nodes_address_and_port_setting);
    RUN_TEST(test_a_second_bind_to_the_same_place_is_refused);
    RUN_TEST(test_a_second_udp_socket_does_not_share_the_port);
    RUN_TEST(test_a_unix_socket_is_bound_as_asked);
    RUN_TEST(test_the_network_is_on_and_a_socket_is_an_internet_socket);
    RUN_TEST(test_a_read_of_no_bytes_tells_an_open_connection_from_a_closed_one);
    RUN_TEST(test_a_name_is_looked_up_and_an_unknown_one_gives_nothing);
    RUN_TEST(test_the_lwip_names_give_the_same_answers);
    int failed = UNITY_END();
    std::filesystem::remove_all(s_dir);
    return failed;
}
