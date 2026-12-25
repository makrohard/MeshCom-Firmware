// xr_client_io.h — what MeshCom's own radio client (firmware/lib/external_radio_tcp, unchanged)
// needs from a Linux program: the socket functions it asks for, an address "unix:PATH" or
// "IPV4:PORT", and MeshCom's usual radio setting. For the cable.
#ifndef AIR_XR_CLIENT_IO_H
#define AIR_XR_CLIENT_IO_H

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <string>

#include "external_radio_tcp.h"

namespace xrio {

struct Sock { int fd = -1; };

inline bool io_connect(void* c, const char* host, uint16_t port) {
    Sock* s = static_cast<Sock*>(c);
    sockaddr_storage ss{};
    socklen_t len = 0;
    if (std::strncmp(host, "unix:", 5) == 0) {
        sockaddr_un* a = reinterpret_cast<sockaddr_un*>(&ss);
        a->sun_family = AF_UNIX;
        std::strncpy(a->sun_path, host + 5, sizeof(a->sun_path) - 1);
        len = sizeof(*a);
    } else {
        sockaddr_in* a = reinterpret_cast<sockaddr_in*>(&ss);
        a->sin_family = AF_INET;
        a->sin_port = htons(port);
        if (::inet_pton(AF_INET, host, &a->sin_addr) != 1) return false;
        len = sizeof(*a);
    }
    s->fd = ::socket(ss.ss_family, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (s->fd < 0) return false;
    if (::connect(s->fd, reinterpret_cast<sockaddr*>(&ss), len) == 0 || errno == EINPROGRESS) return true;
    ::close(s->fd);
    s->fd = -1;
    return false;
}
inline bool io_is_connected(void* c) {
    Sock* s = static_cast<Sock*>(c);
    pollfd p{s->fd, POLLOUT, 0};
    int err = 0;
    socklen_t len = sizeof(err);
    return s->fd >= 0 && ::poll(&p, 1, 0) == 1 && (p.revents & POLLOUT) &&
           ::getsockopt(s->fd, SOL_SOCKET, SO_ERROR, &err, &len) == 0 && err == 0;
}
inline int io_recv(void* c, uint8_t* buf, int cap) {
    const ssize_t n = ::recv(static_cast<Sock*>(c)->fd, buf, cap, 0);
    if (n > 0) return static_cast<int>(n);
    return (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) ? 0 : -1;
}
inline int io_send(void* c, const uint8_t* buf, int len) {
    return ::send(static_cast<Sock*>(c)->fd, buf, len, MSG_NOSIGNAL) == len ? len : -1;
}
inline void io_close(void* c) {
    Sock* s = static_cast<Sock*>(c);
    if (s->fd >= 0) ::close(s->fd);
    s->fd = -1;
}
inline bool io_network_ready(void*) { return true; }

inline extradio::TcpIo io_for(Sock* sock) {
    return {sock, io_connect, io_is_connected, io_recv, io_send, io_close, io_network_ready};
}

// "unix:PATH" stays whole in `host` (io_connect knows it); "IPV4:PORT" is split. False for an address
// that cannot work: a path that is empty or does not fit a socket's name, a host that is no IPv4
// address, a port that is not a whole number 1..65535. The node's radio= has the same rule.
inline bool split_address(const std::string& address, std::string& host, uint16_t& port) {
    host = address;
    port = 1;  // unused with a unix socket, but the transport refuses port 0
    if (address.compare(0, 5, "unix:") == 0)
        return address.size() > 5 && address.size() - 5 < sizeof(sockaddr_un::sun_path);
    const size_t colon = address.rfind(':');
    if (colon == std::string::npos) return false;
    host = address.substr(0, colon);
    const char* digits = address.c_str() + colon + 1;
    char* end = nullptr;
    const long number = std::strtol(digits, &end, 10);
    in_addr ip{};
    port = static_cast<uint16_t>(number);
    return ::inet_pton(AF_INET, host.c_str(), &ip) == 1 && end != digits && *end == '\0' && number >= 1 &&
           number <= 65535;
}

// MeshCom's usual setting on 433.175 MHz.
inline extradio::RadioConfig meshcom_setting() {
    extradio::RadioConfig cfg{};
    cfg.freq_hz = 433175000; cfg.bw_hz = 250000; cfg.sf = 11; cfg.cr_denom = 6;
    cfg.sync_word = 0x2b; cfg.preamble = 8; cfg.tx_power_dbm = 10; cfg.crc = 1; cfg.ldro = 0;
    return cfg;
}

}  // namespace xrio

#endif  // AIR_XR_CLIENT_IO_H
