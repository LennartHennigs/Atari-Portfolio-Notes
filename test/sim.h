// Virtual-time two-actor simulator: the DUT (real Transfolio.cpp, main context)
// and one peer (coroutine) share a 4-wire bus. Whichever actor has the earlier
// virtual time runs, so every run is deterministic and timeouts elapse instantly.
#pragma once
#include <cstdint>
#include <cstdio>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace sim {

typedef int64_t ns_t;
constexpr ns_t US = 1000, MS = 1000000, SEC = 1000000000;

// Bus lines. "ESP" lines are driven by the DUT, "P" lines by the Portfolio.
enum Line { ESP_CLK = 0, ESP_DAT = 1, P_CLK = 2, P_DAT = 3 };

// DUT pin numbers used by the tests (match config.h GPIO numbers)
constexpr int PIN_CLK_IN = 15, PIN_DAT_IN = 13, PIN_CLK_OUT = 14, PIN_DAT_OUT = 12;

struct Params {  // DUT cost model, all in ns
  ns_t readNs = 400, writeNs = 400;   // digitalRead / digitalWrite (ESP8266 @ 80 MHz)
  ns_t millisNs = 500, wdtFeedNs = 1000, yieldNs = 2000;
  ns_t yieldStallNs = 0;              // extra time per yield()/delay(): WiFi/lwIP servicing
  double isrProb = 0;                 // chance per GPIO op of an interrupt stall
  ns_t isrMaxNs = 0;                  // ... of up to this long
  uint32_t seed = 1;
  ns_t limitNs = 600 * SEC;           // virtual-time hang guard
  uint32_t millisStartMs = 0;         // millis() at t=0; millis() is 32-bit like on the ESP8266 (wraps after 49.7 days)
};
extern Params P;

struct Stats {
  ns_t maxNoYieldNs = 0;   // longest DUT stretch without yield()/delay() (WiFi starvation)
  bool softWdt = false;    // DUT went >3.2 s without yield/delay/wdtFeed
  int dutWrites = 0;       // digitalWrite() calls by the DUT (0 = it never drove a line)
};
extern Stats stats;

struct Timeout {};         // thrown into the DUT when the virtual-time limit passes

void reset();                                        // idle bus, empty fs, no peer, t=0
void startPeer(ns_t startNs, std::function<void()> body);
ns_t now();                                          // current actor's virtual time
ns_t dutNow();
void spend(ns_t ns);                                 // consume time in current actor
uint8_t read(Line l, ns_t cost);                     // sample one line, then spend cost
void write(Line clk, int c, Line dat, int d, ns_t cost);  // atomic two-line write

}  // namespace sim
