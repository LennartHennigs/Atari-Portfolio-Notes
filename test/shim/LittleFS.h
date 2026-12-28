// In-memory LittleFS stand-in (only what Transfolio.cpp uses).
#pragma once
#include "Arduino.h"
#include <map>
#include <string>
#include <vector>

namespace sim {
extern std::map<std::string, std::vector<uint8_t>> fs;
extern long fsReadFailAt;   // >= 0: File::read() returns 0 from this offset on (flash read error); reset() sets -1
}

class File {
 public:
  File() {}
  File(const std::string &p, bool w) : _path(p), _w(w), _open(true) {}
  operator bool() const { return _open; }
  void close() { _open = false; }
  size_t size() const { return _open ? sim::fs[_path].size() : 0; }
  int available() const { return _open ? (int)(sim::fs[_path].size() - _pos) : 0; }
  size_t read(uint8_t *buf, size_t n) {
    if (!_open) return 0;
    if (sim::fsReadFailAt >= 0 && (long)_pos >= sim::fsReadFailAt) return 0;
    auto &v = sim::fs[_path];
    size_t k = (_pos + n <= v.size()) ? n : v.size() - _pos;
    memcpy(buf, v.data() + _pos, k);
    _pos += k;
    return k;
  }
  size_t write(const uint8_t *buf, size_t n) {
    if (!_open || !_w) return 0;
    auto &v = sim::fs[_path];
    v.insert(v.end(), buf, buf + n);
    return n;
  }

 private:
  std::string _path;
  bool _w = false, _open = false;
  size_t _pos = 0;
};

struct FSClass {
  File open(const char *path, const char *mode) {
    std::string p(path);
    if (mode[0] == 'w') { sim::fs[p].clear(); return File(p, true); }
    if (!sim::fs.count(p)) return File();
    return File(p, false);
  }
  bool exists(const char *p) { return sim::fs.count(p) != 0; }
  bool remove(const char *p) { return sim::fs.erase(p) != 0; }
};
extern FSClass LittleFS;
