// Minimal Arduino/ESP8266 shim for the host-native Transfolio test harness.
// All time and GPIO calls go through the virtual-time simulator (test/sim.cpp).
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2

typedef uint8_t byte;

unsigned long millis();
unsigned long micros();
void delay(unsigned long ms);
void delayMicroseconds(unsigned int us);
void yield();
void pinMode(uint8_t pin, uint8_t mode);
int  digitalRead(uint8_t pin);
void digitalWrite(uint8_t pin, uint8_t val);

struct EspClass {
  void wdtFeed();
};
extern EspClass ESP;

// Memory from malloc() holds junk, as on the board (macOS often hands out zeros): a read past what was written shows.
#include <cstdlib>
#include <cstring>
inline void *junkMalloc(size_t n) { void *p = malloc(n); if (p) memset(p, 0xAA, n); return p; }
#define malloc(n) junkMalloc(n)
