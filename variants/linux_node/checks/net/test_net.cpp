// test_net: port_net without the firmware. It runs a small page the way MeshCom's web server
// does (WiFiServer::available(), read byte by byte, println/printf the answer, stop) and an
// UDP echo from setup() and loop() of port_core's main, until it gets the line "quit" on UDP. test/run.sh drives it with curl.
//
//   GET  /            a page with the node address and the WiFi state
//   GET  /big         300 kB, to prove that a long answer arrives whole
//   GET  /raw         300 kB sent with send() on the client's socket, as MeshCom's send buffer does
//   GET  /rawbig      60 MB the same way, for the browser that closes early
//   POST /save        answers with the posted body
//   UDP port 1799     echoes each packet to its sender; "restart" restarts the node, "quit" ends it
#include <WiFi.h>
#include <Arduino.h>
#include <ESPmDNS.h>
#include <lwip/dns.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <string>
#include <sys/socket.h>
#include <unistd.h>

static int s_events = 0;
static void onWifiEvent(WiFiEvent_t, WiFiEventInfo_t) { s_events++; }

// MeshCom derives its web client from WiFiClient and overrides write() and stop() the same way.
class TestWebClient : public WiFiClient {
public:
    using WiFiClient::write;
    size_t write(const uint8_t *buf, size_t size) override { bytes += size; return WiFiClient::write(buf, size); }
    void stop() override { WiFiClient::stop(); }
    size_t bytes = 0;
};

class TestWebServer : public WiFiServer {
    using WiFiServer::WiFiServer;
public:
    TestWebClient available()
    {
        WiFiClient c = WiFiServer::available();
        return *static_cast<TestWebClient *>(&c);
    }
};

static void serve(TestWebClient client)
{
    std::string request;
    size_t bodyStart = std::string::npos, bodyLen = 0;
    for (int idle = 0; idle < 2000;) {
        errno = ECONNRESET;               // a left-over errno of another call is not this connection's state
        if (!client.connected())
            break;
        if (!client.available()) {
            usleep(1000);
            idle++;
            continue;
        }
        request += (char)client.read();
        if (bodyStart == std::string::npos && request.size() >= 4
            && request.compare(request.size() - 4, 4, "\r\n\r\n") == 0) {
            bodyStart = request.size();
            size_t p = request.find("Content-Length: ");
            bodyLen = (p != std::string::npos) ? (size_t)atoi(request.c_str() + p + 16) : 0;
        }
        if (bodyStart != std::string::npos && request.size() >= bodyStart + bodyLen)
            break;
    }
    if (bodyStart == std::string::npos) { // the request never ended: the other side closed, or 2 s passed
        printf("half request, other side %s\n", client.connected() ? "open" : "closed");
        client.stop();
        return;
    }

    client.println("HTTP/1.1 200 OK");
    client.println("Content-Type: text/plain");
    client.println("Connection: close");
    client.println();
    if (request.compare(0, 9, "GET /big ") == 0) {
        for (int i = 0; i < 3000; i++)
            client.printf("%05d %s\n", i, std::string(93, 'x').c_str());
    } else if (request.compare(0, 8, "GET /raw") == 0) {
        // No MSG_NOSIGNAL, like the firmware: an early close must end the transfer, not the node.
        // /raw = 300 kB; /rawbig = 60 MB, more than the socket buffers hold, so an early close is seen.
        std::string block(60000, 'r');
        int blocks = (request.compare(0, 11, "GET /rawbig") == 0) ? 1000 : 5;
        bool lost = false;
        for (int i = 0; i < blocks && !lost; i++) {
            for (size_t off = 0; off < block.size() && !lost;) {
                ssize_t r = ::send(client.fd(), block.data() + off, block.size() - off, MSG_DONTWAIT);
                if (r > 0) {
                    off += (size_t)r;
                } else if (errno == EAGAIN) {
                    struct pollfd p = {client.fd(), POLLOUT, 0};
                    poll(&p, 1, 1000);
                } else {
                    // Connection lost. The first send after a reset may only report ECONNRESET;
                    // the next one is the send that raises SIGPIPE, so the control does not depend on timing.
                    lost = true;
                    (void)!::send(client.fd(), "x", 1, MSG_DONTWAIT);
                }
            }
        }
    } else if (request.compare(0, 11, "POST /save ") == 0) {
        client.printf("saved %s\n", request.c_str() + bodyStart);
    } else {
        client.printf("node %s from %s status %d events %d\n", WiFi.localIP().toString().c_str(),
                      client.remoteIP().toString().c_str(), (int)WiFi.status(), s_events);
    }
    client.flush();
    client.stop();
}

static TestWebServer web(80);
static WiFiUDP udp;

void setup()
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    WiFi.onEvent(onWifiEvent);
    WiFi.mode(WIFI_STA);
    WiFi.begin("any", "none", 0, NULL, false);
    esp_wifi_connect();
    if (port_conf_int("test_default_sigpipe", 0) != 0)   // control of test/run.sh: undo what port_net set
        signal(SIGPIPE, SIG_DFL);
    printf("status %d ip %s mask %s gw %s dns %s events %d\n", (int)WiFi.status(),
           WiFi.localIP().toString().c_str(), WiFi.subnetMask().toString().c_str(),
           WiFi.gatewayIP().toString().c_str(), WiFi.dnsIP().toString().c_str(), s_events);
    if (port_conf("test_probe", "")[0] != 0) {
        // run.sh: what the classes reach whatever the WiFi state says, with the network on and off.
        // The peer is another test node: it listens on TCP and answers on UDP 1799.
        IPAddress peer, found;
        peer.fromString(port_conf("test_probe", ""));
        WiFiUDP u;
        WiFiClient c;
        int open = u.begin(1799);
        int conn = c.connect(peer, (uint16_t)port_conf_int("test_probe_port", 80));
        int sent = u.beginPacket(peer, 1799) && u.write((const uint8_t *)"probe", 5) && u.endPacket();
        int plain = ::socket(AF_INET, SOCK_DGRAM, 0);
        struct sockaddr_in to = {};
        to.sin_family = AF_INET;
        to.sin_port = htons(1799);
        to.sin_addr.s_addr = (uint32_t)peer;
        int raw = ::sendto(plain, "probe", 5, 0, (struct sockaddr *)&to, sizeof(to)) == 5;
        printf("probe status %d open %d connect %d send %d plain send %d lookup %d\n", WiFi.status() == WL_CONNECTED,
               open, conn, sent, raw, WiFi.hostByName("localhost", found));
        exit(0);
    }
    if (WiFi.status() != WL_CONNECTED)
        exit(2);

    IPAddress self;
    int found = WiFi.hostByName("localhost", self);
    printf("localhost %d %s\n", found, self.toString().c_str());

    // The lwIP way to the same resolver (net_lwip.h), with a name that does not exist as control.
    ip_addr_t addr;
    ip4_addr_t lit;
    err_t err = dns_gethostbyname("localhost", &addr, NULL, NULL);
    printf("lwip localhost %d %s\n", (int)err, IPAddress(ip_2_ip4(&addr)->addr).toString().c_str());
    printf("lwip unknown %d\n", (int)dns_gethostbyname("no-such-host.invalid", &addr, NULL, NULL));
    printf("lwip literal %d %d\n", ip4addr_aton("127.0.1.9", &lit), ip4addr_aton("localhost", &lit));

    MDNS.begin("test");
    web.begin();
    if (!web || !udp.begin(1799))
        exit(3);
    printf("listening\n");
}

void loop()
{
    TestWebClient c = web.available();
    if (c)
        serve(c);
    if (udp.parsePacket() > 0) {
        char buf[64] = {0};
        udp.read(buf, sizeof(buf) - 1);
        udp.beginPacket(udp.remoteIP(), udp.remotePort());
        udp.write((const uint8_t *)buf, strlen(buf));
        udp.endPacket();
        if (strncmp(buf, "restart", 7) == 0)
            ESP.restart();                // as after saving a setting: the same node starts again
        if (strncmp(buf, "quit", 4) == 0) {
            printf("done\n");
            exit(0);
        }
    }
}
