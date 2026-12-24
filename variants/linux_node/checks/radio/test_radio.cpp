// test_radio: MeshCom's own external-radio code (glue + protocol + transport, unchanged) as a Linux program on
// port_core, with port_radio giving the address. The firmware above the glue is replaced by a few counters.
//   test_radio --dir=<folder> --radio=<where> --test=<name> --limit=<seconds> [--n=<number>]
//   --test=send    offer n frames; pass when all n come back as sent in time
//   --test=idle    link up, send 1, stay silent n seconds, send 1 more; pass when both were sent
//                  (the caller counts the bridge's connections)
//   --test=stall   as idle, but the node does not run its radio loop while silent (what the emulator did)
//   --test=outage  keep sending; pass when sending works again after a gap of 1 s
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include <Arduino.h>
#include "external_radio_glue.h"
#include "port.h"
#include "lora_functions.h"
#include "lora_setchip.h"

s_meshcom_settings meshcom_settings = {32};
float getFreq() { return 433.175f; }
float getBW() { return 250.0f; }
int getSF() { return 11; }
int getCR() { return 6; }
int8_t getPower() { return 10; }

namespace {
bool     offer = false;      // the "TX ring" has one frame to send
uint32_t pending = 0;        // token of the frame handed to the glue, 0 = none
uint32_t next_token = 1;
int sent = 0, lost = 0, busy = 0, received = 0;
}

void OnRxDone(uint8_t*, uint16_t, int16_t, int8_t) { received++; }
bool externalTxPending(void) { return pending != 0; }
unsigned long externalTxBusyBackoffMs(void) { return 200; }
uint32_t externalTxMarkPendingNext(uint8_t* out, uint16_t out_cap, uint16_t* out_len) {
    if (!offer || out_cap < 12) return 0;
    std::memcpy(out, "softnode-tx", 12);
    *out_len = 12;
    offer = false;
    pending = next_token++;
    return pending;
}
static bool resolve(uint32_t token, int& counter) {
    if (token == 0 || token != pending) return false;
    pending = 0;
    counter++;
    return true;
}
bool externalTxResolveSuccess(uint32_t token) { return resolve(token, sent); }
bool externalTxResolveUncertain(uint32_t token) { return resolve(token, lost); }
bool externalTxResolveChannelBusy(uint32_t token) { return resolve(token, busy); }

// The radio part tells the node's clock after each write to the air; counted here
// (test_radio is linked with -Wl,--wrap=port_clock_radio_wrote).
static long told = 0;
extern "C" void __real_port_clock_radio_wrote(void);
extern "C" void __wrap_port_clock_radio_wrote(void) {
    told++;
    __real_port_clock_radio_wrote();
}

int main(int argc, char** argv) {
    port_init(argc, argv);
    port_sched_start("test");
    port_radio_init();
    const std::string mode = port_conf("test", "");
    const unsigned long limit_ms = static_cast<unsigned long>(port_conf_int("limit", 10)) * 1000UL;
    const long arg = port_conf_int("n", 0);
    const unsigned long start = millis();
    unsigned long idle_from = 0, last_sent_at = 0;
    int sent_before = 0;
    int phase = 0;
    bool pass = false;

    externalRadioSetup();
    while (!pass && millis() - start < limit_ms) {
        if (!(mode == "stall" && phase == 2)) externalRadioLoop();
        const bool free_slot = !offer && pending == 0;
        if (mode == "send") {
            if (free_slot && sent + lost + busy < arg) offer = true;
            pass = sent == arg;
        } else if (mode == "idle" || mode == "stall") {
            if (phase == 0 && free_slot) { offer = true; phase = 1; }
            if (phase == 1 && sent == 1) { idle_from = millis(); phase = 2; }
            if (phase == 2 && millis() - idle_from >= static_cast<unsigned long>(arg) * 1000UL) { offer = true; phase = 3; }
            pass = phase == 3 && sent == 2 && lost == 0;
        } else if (mode == "outage") {
            if (free_slot) offer = true;
            if (sent > sent_before) {
                pass = sent_before > 0 && millis() - last_sent_at >= 1000;
                sent_before = sent;
                last_sent_at = millis();
            }
        }
        port_sleep_us(1000);
    }
    if (told < port_conf_int("told_min", 0)) pass = false;
    std::printf("[TEST] %s %s: sent=%d lost=%d busy=%d received=%d clock_told=%ld after %lu ms\n", mode.c_str(),
                pass ? "PASS" : "FAIL", sent, lost, busy, received, told, millis() - start);
    return pass ? 0 : 1;
}
