// Test runner: runs every TEST registered by the tests_*.cpp files.   ./tools_tests [filter]
#include "testkit.h"

void failf(const char *file, int line, const char *expr, const char *fmt, ...) {
  char b[400]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  g_fails++;
  if (g_msgs.size() < 12) { char m[600]; snprintf(m, sizeof m, "    FAIL %s:%d  %s  %s", file, line, expr, b); g_msgs.push_back(m); }
}

int main(int argc, char **argv) {
  std::string filter = argc > 1 ? argv[1] : "";
  int run = 0, failed = 0;
  for (auto &tc : registry()) {
    if (!filter.empty() && !strstr(tc.name, filter.c_str())) continue;
    g_fails = 0; g_msgs.clear();
    printf("[ RUN  ] %s\n", tc.name); fflush(stdout);
    try { tc.fn(); } catch (Timeout &) { failf(__FILE__, 0, "hang", "virtual-time limit hit (the program never ended)"); }
    run++;
    if (g_fails) { failed++; for (auto &m : g_msgs) puts(m.c_str()); if (g_fails > (int)g_msgs.size()) printf("    ... %d failures total\n", g_fails); }
    printf("[ %s ] %s\n", g_fails ? "FAIL" : " OK ", tc.name);
  }
  printf("\n%d tests, %d failed\n", run, failed);
  return failed ? 1 : 0;
}
