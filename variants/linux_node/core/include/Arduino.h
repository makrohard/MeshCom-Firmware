// Arduino.h for a MeshCom node on Linux: the names the ESP32 Arduino core gives, on top of port.h.
// String, Print, Stream, IPAddress and friends are the ESP32 Arduino core's own files (see CMakeLists.txt).
#pragma once
#include <inttypes.h>
#include <math.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "esp32-hal.h"
#include "stdlib_noniso.h"
#include "binary.h"

#define PI 3.1415926535897932384626433832795
#define HALF_PI 1.5707963267948966192313216916398
#define TWO_PI 6.283185307179586476925286766559
#define DEG_TO_RAD 0.017453292519943295769236907684886
#define RAD_TO_DEG 57.295779513082320876798154814105
#define EULER 2.718281828459045235360287471352

#define LSBFIRST 0
#define MSBFIRST 1
#define RISING 0x01
#define FALLING 0x02
#define CHANGE 0x03
#define ONLOW 0x04
#define ONHIGH 0x05

#define _min(a, b) ((a) < (b) ? (a) : (b))
#define _max(a, b) ((a) > (b) ? (a) : (b))
#define constrain(amt, low, high) ((amt) < (low) ? (low) : ((amt) > (high) ? (high) : (amt)))
#define radians(deg) ((deg) * DEG_TO_RAD)
#define degrees(rad) ((rad) * RAD_TO_DEG)
#define sq(x) ((x) * (x))
#define interrupts()
#define noInterrupts()
#define lowByte(w) ((uint8_t)((w) & 0xff))
#define highByte(w) ((uint8_t)((w) >> 8))
#define bitRead(value, bit) (((value) >> (bit)) & 0x01)
#define bitSet(value, bit) ((value) |= (1UL << (bit)))
#define bitClear(value, bit) ((value) &= ~(1UL << (bit)))
#define bitWrite(value, bit, bitvalue) ((bitvalue) ? bitSet(value, bit) : bitClear(value, bit))
#define bit(b) (1UL << (b))
#define _BV(b) (1UL << (b))
#define digitalPinToInterrupt(p) (p)
#define NOT_A_PIN -1
// newlib's integer-only printf names (the ESP32's C library); glibc has the plain ones.
#define sniprintf snprintf
#define siprintf sprintf
// Direct port access, as some libraries use it for speed: one register that is connected to nothing.
#define digitalPinToPort(pin) (0)
#define digitalPinToBitMask(pin) (1UL << ((pin) & 31))
#define portOutputRegister(port) (&port_no_register)
#define portInputRegister(port) (&port_no_register)
#define portModeRegister(port) (&port_no_register)

extern volatile uint32_t port_no_register;
typedef bool boolean;
typedef uint8_t byte;
typedef unsigned int word;

#ifdef __cplusplus
void setup(void);
void loop(void);

#include <algorithm>
#include <cmath>
#include <string>
#include "WCharacter.h"
#include "WString.h"
#include "Stream.h"
#include "Printable.h"
#include "Print.h"
#include "IPAddress.h"
#include "HardwareSerial.h"
#include "Esp.h"

// MeshCom's ESP32 main file writes std::__cxx11::string, the place of that name in the ESP32's GCC 8.
// Newer libstdc++ has it only as std::string: give the old place the same type.
namespace std { inline namespace __cxx11 { typedef basic_string<char> string; } }

using std::abs;
using std::isinf;
using std::isnan;
using std::max;
using std::min;
using std::round;

long random(long howbig);
long random(long howsmall, long howbig);
void randomSeed(unsigned long seed);  // no effect: the node has one seed (--seed)
long map(long x, long in_min, long in_max, long out_min, long out_max);
uint16_t makeWord(uint16_t w);
uint16_t makeWord(uint8_t h, uint8_t l);
#define word(...) makeWord(__VA_ARGS__)
extern "C" bool getLocalTime(struct tm *info, uint32_t ms = 5000);
#endif
