// Arduino's time, pins and numbers. Time is the node's clock; pins and analog inputs do nothing.
#include "Arduino.h"
#include "SPI.h"
#include "Wire.h"

#include <ctime>
#include <sys/time.h>

volatile uint32_t port_no_register = 0;
TwoWire Wire(0);
TwoWire Wire1(1);
SPIClass SPI;

extern "C" {

unsigned long millis(void) { return (unsigned long)(uint32_t)(port_now_us() / 1000); }  // wraps at 32 bit as on the board
unsigned long micros(void) { return (unsigned long)(uint32_t)port_now_us(); }
void delay(uint32_t ms) { port_sleep_us((uint64_t)ms * 1000); }
void delayMicroseconds(uint32_t us) { port_sleep_us(us); }
void yield(void) { port_yield(); }

void pinMode(uint8_t, uint8_t) {}
void digitalWrite(uint8_t, uint8_t) {}
int digitalRead(uint8_t) { return LOW; }
uint16_t analogRead(uint8_t) { return 0; }
uint32_t analogReadMilliVolts(uint8_t) { return 0; }
void analogReadResolution(uint8_t) {}
void analogSetAttenuation(adc_attenuation_t) {}
void analogSetPinAttenuation(uint8_t, adc_attenuation_t) {}
void attachInterrupt(uint8_t, void (*)(void), int) {}
void detachInterrupt(uint8_t) {}
void analogWrite(uint8_t, int) {}
unsigned long pulseIn(uint8_t, uint8_t, unsigned long) { return 0; }
uint32_t ledcSetup(uint8_t, uint32_t freq, uint8_t) { return freq; }
void ledcAttachPin(uint8_t, uint8_t) {}
void ledcDetachPin(uint8_t) {}
void ledcWrite(uint8_t, uint32_t) {}
uint32_t ledcWriteTone(uint8_t, uint32_t freq) { return freq; }
bool psramFound(void) { return false; }
float temperatureRead(void) { return 0; }
uint32_t getCpuFrequencyMhz(void) { return 240; }
bool setCpuFrequencyMhz(uint32_t) { return true; }

bool getLocalTime(struct tm *info, uint32_t) {
    time_t now = (time_t)(port_wall_us() / 1000000);
    localtime_r(&now, info);
    return info->tm_year > (2016 - 1900);
}

// The firmware's calls for wall time reach the node's clock (linked with -Wl,--wrap=...), so a simulated
// node has simulated dates too and settimeofday() never touches the PC's clock.
time_t __wrap_time(time_t *out) {
    time_t now = (time_t)(port_wall_us() / 1000000);
    if (out) *out = now;
    return now;
}

int __wrap_gettimeofday(struct timeval *tv, void *) {
    int64_t now = port_wall_us();
    if (tv) {
        tv->tv_sec = (time_t)(now / 1000000);
        tv->tv_usec = (suseconds_t)(now % 1000000);
    }
    return 0;
}

int __wrap_settimeofday(const struct timeval *tv, const void *) {
    if (tv) port_wall_set_us((int64_t)tv->tv_sec * 1000000 + tv->tv_usec);
    return 0;
}

// newlib has these two, glibc does not; String needs them.
char *itoa(int value, char *result, int base) { return ltoa(value, result, base); }
char *utoa(unsigned value, char *result, int base) { return ultoa(value, result, base); }

// C's rand() draws from the node's seed as well.
int __wrap_rand(void) { return (int)(port_random_u32() >> 1); }
void __wrap_srand(unsigned) {}

}  // extern "C"

long random(long howbig) { return howbig <= 0 ? 0 : (long)(port_random_u32() % (uint32_t)howbig); }
long random(long howsmall, long howbig) { return howsmall >= howbig ? howsmall : random(howbig - howsmall) + howsmall; }
void randomSeed(unsigned long) {}

long map(long x, long in_min, long in_max, long out_min, long out_max) {
    long divisor = in_max - in_min;
    return divisor == 0 ? -1 : (x - in_min) * (out_max - out_min) / divisor + out_min;
}

uint16_t makeWord(uint16_t w) { return w; }
uint16_t makeWord(uint8_t h, uint8_t l) { return (uint16_t)((h << 8) | l); }
