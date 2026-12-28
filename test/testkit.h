// testkit.h — a small test framework for the Portfolio programs in TOOLS/: each test runs the real .COM in the host 8086 emulator
// (cpu8086.h) on the virtual clock of sim.h. Taken from the Portfolio WiFi Bridge repository (esp-pofo, test/), where the same
// emulator also runs the bridge's own programs; keep the two cpu8086.h alike when one of them changes.
#pragma once
#include <algorithm>
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>
#include "sim.h"
#include "cpu8086.h"

using namespace sim;

// ───────────────────────── mini framework ─────────────────────────
struct TestCase { const char *name; std::function<void()> fn; };
inline std::vector<TestCase> &registry() { static std::vector<TestCase> r; return r; }
struct Reg { Reg(const char *n, std::function<void()> f) { registry().push_back({n, f}); } };
#define TEST(name) static void name(); static Reg reg_##name(#name, name); static void name()

inline int g_fails = 0;
inline std::vector<std::string> g_msgs;
void failf(const char *file, int line, const char *expr, const char *fmt, ...) __attribute__((format(printf, 4, 5)));
#define CHECK(c, ...) do { if (!(c)) failf(__FILE__, __LINE__, #c, "" __VA_ARGS__); } while (0)

// ───────────────────────── helpers ─────────────────────────
inline void settle(ns_t n = 5 * MS) { sim::spend(n); sim::read(sim::ESP_CLK, 0); }   // let the emulated Portfolio run up to now + n
inline std::vector<uint8_t> V(std::initializer_list<int> l) { std::vector<uint8_t> v; for (int x : l) v.push_back((uint8_t)x); return v; }
inline std::vector<uint8_t> readFile(const std::string &path) {
  std::vector<uint8_t> d; FILE *f = fopen(path.c_str(), "rb"); if (!f) return d;
  uint8_t b[512]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) d.insert(d.end(), b, b + n);
  fclose(f); return d;
}
inline std::vector<uint8_t> tool(const char *rel) { return readFile(std::string(REPO_DIR) + "/TOOLS/" + rel); }   // "boot/BOOT.COM"
// The version a program's source declares: the first quoted "d.d" on its line with VERSION (`%define VERSION '1.0'` in NASM,
// `msg_version db 'BIOSVER 1.0', ...  ; VERSION` in A86). What `/V` prints must be this constant.
inline std::string sourceVersion(const std::string &rel) {
  auto b = readFile(std::string(REPO_DIR) + "/" + rel); std::string s(b.begin(), b.end());
  for (size_t at = s.find("VERSION"); at != std::string::npos; at = s.find("VERSION", at + 1)) {
    size_t ls = s.rfind('\n', at), le = s.find('\n', at); std::string line = s.substr(ls + 1, le - ls - 1);
    for (size_t k = 0; k + 2 < line.size(); k++)
      if (isdigit((unsigned char)line[k]) && line[k + 1] == '.' && isdigit((unsigned char)line[k + 2]) && (k == 0 || line[k - 1] == ' ' || line[k - 1] == '\'')) {
        size_t e = k + 2; while (e < line.size() && isdigit((unsigned char)line[e])) e++;
        return line.substr(k, e - k);
      }
  }
  return "";
}
// What `NAME /V` prints: "NAME x.y - L. Hennigs" (TOOLS/tail.inc's tail_author), x.y from the source (rel: from the repository root).
inline std::string versionLine(const std::string &name, const std::string &rel) { return name + " " + sourceVersion(rel) + " - L. Hennigs\r\n"; }
