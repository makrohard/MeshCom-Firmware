// The lwIP and ESP-IDF network names MeshCom uses beside the Arduino classes, on Linux.
// The headers lwip/*.h, esp_netif*.h and mdns.h of this folder all lead here: one place to read.
//
// On the board these calls reach the lwIP stack inside the firmware. On a PC the kernel is the
// network stack, so:
//   - lwip_socket() and friends are the system's socket calls;
//   - a name lookup is the PC's resolver and answers inside the call (never ERR_INPROGRESS);
//   - there is no tcpip thread: tcpip_callback() runs the function at once in the calling task;
//   - the interface list is empty: the MTU setting finds no interface to change;
//   - the ICMP socket of the gateway watchdog cannot be made: the watchdog never arms (STUBS.md).
#pragma once
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#include "esp_err.h"
#include "net_node.h"

typedef uint8_t u8_t;
typedef uint16_t u16_t;
typedef uint32_t u32_t;

// ---- lwip/err.h: the values of lwIP 2.1 ----
typedef int8_t err_t;
enum { ERR_OK = 0, ERR_MEM = -1, ERR_INPROGRESS = -5, ERR_ARG = -16 };

// ---- lwip/ip4_addr.h, lwip/ip_addr.h: IPv4 only, address in network byte order ----
typedef struct ip4_addr { u32_t addr; } ip4_addr_t;
typedef struct ip_addr { struct { ip4_addr_t ip4; } u_addr; u8_t type; } ip_addr_t;
#define IPADDR_TYPE_V4 0
#define IPADDR4_INIT(u32val) { { { u32val } }, IPADDR_TYPE_V4 }
#define IP_ADDR_ANY ((const ip_addr_t *)NULL)
#define IP_IS_V4(ipaddr) ((ipaddr)->type == IPADDR_TYPE_V4)
#define ip_2_ip4(ipaddr) (&((ipaddr)->u_addr.ip4))
#define ip4_addr_get_u32(ip4addr) ((ip4addr)->addr)
static inline int ip4addr_aton(const char *cp, ip4_addr_t *addr)
{
    struct in_addr a;
    if (inet_aton(cp, &a) == 0)
        return 0;
    addr->addr = a.s_addr;
    return 1;
}

// ---- lwip/sockets.h, lwip/netdb.h ----
#define lwip_htons(x) htons(x)
#define lwip_ntohs(x) ntohs(x)
static inline int lwip_socket(int domain, int type, int protocol) { return socket(domain, type, protocol); }
static inline int lwip_connect(int s, const struct sockaddr *name, socklen_t len) { return connect(s, name, len); }
static inline int lwip_close(int s) { return close(s); }
static inline int lwip_accept(int s, struct sockaddr *addr, socklen_t *len) { return accept(s, addr, len); }
static inline int lwip_ioctl(int s, long cmd, void *argp) { return ioctl(s, cmd, argp); }
static inline int lwip_setsockopt(int s, int level, int name, const void *val, socklen_t len)
{
    return setsockopt(s, level, name, val, len);
}

// ---- lwip/dns.h ----
typedef void (*dns_found_callback)(const char *name, const ip_addr_t *ipaddr, void *callback_arg);
// ERR_OK with the address, or ERR_ARG when the name is not found. The callback is never called.
static inline err_t dns_gethostbyname(const char *hostname, ip_addr_t *addr, dns_found_callback, void *)
{
    addr->type = IPADDR_TYPE_V4;
    addr->u_addr.ip4.addr = net_node_lookup(hostname);
    return (addr->u_addr.ip4.addr != 0) ? ERR_OK : ERR_ARG;
}

// ---- lwip/tcpip.h ----
typedef void (*tcpip_callback_fn)(void *ctx);
static inline err_t tcpip_callback(tcpip_callback_fn function, void *ctx) { function(ctx); return ERR_OK; }
static inline err_t tcpip_try_callback(tcpip_callback_fn function, void *ctx) { function(ctx); return ERR_OK; }

// ---- lwip/netif.h, esp_netif.h, esp_netif_net_stack.h ----
struct netif { u16_t mtu; };
typedef struct esp_netif_obj esp_netif_t;
static inline esp_netif_t *esp_netif_get_handle_from_ifkey(const char *) { return NULL; }
static inline void *esp_netif_get_netif_impl(esp_netif_t *) { return NULL; }

// ---- lwip/raw.h, lwip/pbuf.h, lwip/inet_chksum.h, lwip/prot/icmp.h, lwip/prot/ip4.h ----
// Only what the gateway watchdog (udp_functions.cpp) names. raw_new() gives no socket, so the
// firmware sends no echo and the calls after it are never reached.
struct raw_pcb;
struct pbuf { void *payload; u16_t tot_len; u16_t len; };
struct ip_hdr { u8_t _v_hl; u8_t _rest[19]; };
struct icmp_echo_hdr { u8_t type; u8_t code; u16_t chksum; u16_t id; u16_t seqno; };
#define IPH_HL_BYTES(hdr) ((u8_t)(((hdr)->_v_hl & 0x0f) * 4))
#define IP_PROTO_ICMP 1
#define ICMP_ER 0
#define ICMP_ECHO 8
enum { PBUF_IP, PBUF_RAM };
typedef u8_t (*raw_recv_fn)(void *arg, struct raw_pcb *pcb, struct pbuf *p, const ip_addr_t *addr);
static inline struct raw_pcb *raw_new(u8_t) { return NULL; }
static inline void raw_recv(struct raw_pcb *, raw_recv_fn, void *) {}
static inline err_t raw_bind(struct raw_pcb *, const ip_addr_t *) { return ERR_ARG; }
static inline err_t raw_sendto(struct raw_pcb *, struct pbuf *, const ip_addr_t *) { return ERR_ARG; }
static inline struct pbuf *pbuf_alloc(int, u16_t, int) { return NULL; }
static inline u8_t pbuf_free(struct pbuf *) { return 0; }
static inline u16_t pbuf_copy_partial(const struct pbuf *, void *, u16_t, u16_t) { return 0; }
static inline u16_t inet_chksum(const void *, u16_t) { return 0; }

// ---- mdns.h: nothing is announced (ESPmDNS.h), so there is no service to change ----
static inline esp_err_t mdns_service_txt_item_set(const char *, const char *, const char *, const char *) { return ESP_OK; }
static inline esp_err_t mdns_service_remove(const char *, const char *) { return ESP_OK; }
static inline bool mdns_service_exists(const char *, const char *, const char *) { return false; }
