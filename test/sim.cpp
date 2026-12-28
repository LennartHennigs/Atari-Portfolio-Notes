#undef _FORTIFY_SOURCE        // glibc's checked longjmp refuses to jump to another stack
#define _XOPEN_SOURCE 600
#define _DARWIN_C_SOURCE
#include "sim.h"
#include "Arduino.h"
#include "LittleFS.h"
#include <setjmp.h>
#include <ucontext.h>
#include <cstdlib>

namespace sim {

Params P;
Stats stats;
std::map<std::string, std::vector<uint8_t>> fs;
long fsReadFailAt = -1;

namespace {
struct Actor {
  ns_t t = 0;
  bool done = true;
  ucontext_t ctx;             // only to start the peer on its own stack
  jmp_buf at;                 // where it waits: _setjmp / _longjmp, because swapcontext makes a system call at every switch
  bool started = false;
};
Actor dut, peer;
Actor *cur = &dut;
uint8_t bus[4];
void *peerStack = nullptr;
std::function<void()> peerBody;
uint32_t rng = 1;
ns_t lastYield = 0, lastWdt = 0;
constexpr size_t STACK = 1 << 20;

uint32_t rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }

[[noreturn]] void peerKill() {
  peer.done = true;
  cur = &dut;
  _longjmp(dut.at, 1);
  abort();
}

void checkLimit() {
  if (cur->t > P.limitNs) {
    if (cur == &dut) throw Timeout{};
    peerKill();
  }
}

// Let the other actor catch up so everything it did before our time is visible.
void sync() {
  Actor *me = cur, *o = (cur == &dut) ? &peer : &dut;
  while (!o->done && o->t < me->t) {
    cur = o;
    if (!_setjmp(me->at)) {
      if (o->started) _longjmp(o->at, 1);
      o->started = true;      // only the peer: the DUT is always the one that starts it
      setcontext(&o->ctx);
    }
  }
  cur = me;
}

void peerEntry() {
  try { peerBody(); } catch (...) {}
  peer.done = true;
  cur = &dut;
  _longjmp(dut.at, 1);
}

void jitter() {
  if (cur == &dut && P.isrProb > 0 && (rnd() % 1000000) < P.isrProb * 1e6)
    cur->t += (ns_t)(rnd() % (uint32_t)(P.isrMaxNs + 1));
}

void setLine(Line l, int v) {
  bus[l] = (uint8_t)v;
}

Line pinLine(uint8_t pin) {
  switch (pin) {
    case PIN_CLK_IN: return P_CLK;
    case PIN_DAT_IN: return P_DAT;
    case PIN_CLK_OUT: return ESP_CLK;
    case PIN_DAT_OUT: return ESP_DAT;
  }
  fprintf(stderr, "sim: unmapped pin %d\n", pin);
  abort();
}
}  // namespace

void reset() {
  if (peerStack) { free(peerStack); peerStack = nullptr; }
  peerBody = nullptr;
  dut.t = peer.t = 0;
  dut.done = false; dut.started = true;
  peer.done = true;
  cur = &dut;
  bus[ESP_CLK] = 1; bus[ESP_DAT] = 0; bus[P_CLK] = 1; bus[P_DAT] = 0;
  fs.clear();
  fsReadFailAt = -1;
  P = Params();
  stats = Stats();
  rng = P.seed ? P.seed : 1;
  lastYield = lastWdt = 0;
}

void startPeer(ns_t startNs, std::function<void()> body) {
  rng = P.seed ? P.seed : 1;
  peerBody = body;
  peerStack = malloc(STACK);
  getcontext(&peer.ctx);
  peer.ctx.uc_stack.ss_sp = peerStack;
  peer.ctx.uc_stack.ss_size = STACK;
  peer.ctx.uc_link = nullptr;
  makecontext(&peer.ctx, (void (*)())peerEntry, 0);
  peer.t = startNs;
  peer.done = peer.started = false;
}

ns_t now() { return cur->t; }
ns_t dutNow() { return dut.t; }

void spend(ns_t ns) {
  cur->t += ns;
  if (cur == &dut && cur->t - lastWdt > 3200 * MS) stats.softWdt = true;
  checkLimit();
}

uint8_t read(Line l, ns_t cost) {
  jitter();
  sync();
  uint8_t v = bus[l];
  spend(cost);
  return v;
}

void write(Line clk, int c, Line dat, int d, ns_t cost) {
  jitter();
  sync();
  setLine(clk, c);
  setLine(dat, d);
  spend(cost);
}

}  // namespace sim

// ── Arduino shim (always runs in the DUT actor) ────────────────────────────
using namespace sim;

FSClass LittleFS;
EspClass ESP;

unsigned long millis() { spend(P.millisNs); return (unsigned long)(uint32_t)(dut.t / MS + P.millisStartMs); }
unsigned long micros() { spend(P.millisNs); return (unsigned long)(dut.t / US); }

static void noteYield() {
  if (dut.t - lastYield > stats.maxNoYieldNs) stats.maxNoYieldNs = dut.t - lastYield;
  lastYield = lastWdt = dut.t;
}
void delay(unsigned long ms) { noteYield(); spend((ns_t)ms * MS + P.yieldStallNs); lastYield = lastWdt = dut.t; }
void delayMicroseconds(unsigned int us) { spend((ns_t)us * US + 300); }
void yield() { noteYield(); spend(P.yieldNs + P.yieldStallNs); lastYield = lastWdt = dut.t; }
void EspClass::wdtFeed() { spend(P.wdtFeedNs); lastWdt = dut.t; }
void pinMode(uint8_t, uint8_t) {}
int digitalRead(uint8_t pin) {
  Line l = pinLine(pin);
  return read(l, P.readNs);
}
void digitalWrite(uint8_t pin, uint8_t v) {
  stats.dutWrites++;
  jitter();
  sync();
  setLine(pinLine(pin), v);
  spend(P.writeNs);
}
