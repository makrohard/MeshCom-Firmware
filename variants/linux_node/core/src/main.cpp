// A MeshCom node as a Linux program: the node's settings, then Arduino's setup() once and loop() forever.
#include "Arduino.h"

// A part that must read its settings before setup() runs brings this function; without it nothing is called.
extern "C" void port_radio_init(void) __attribute__((weak));

int main(int argc, char **argv) {
    port_init(argc, argv);
    if (port_radio_init) port_radio_init();
    port_sched_start("loopTask");
    // A pass of loop() costs the node this much time. On a board the loop runs flat out; here the step
    // keeps a real node off the CPU and gives a simulated node a fixed pace.
    uint64_t step_us = (uint64_t)port_conf_int("loop_step_us", 1000);
    setup();
    for (;;) {
        loop();
        port_sleep_us(step_us);
    }
}
