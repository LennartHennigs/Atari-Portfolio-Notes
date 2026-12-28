// Minimal 8086 interpreter for running the REAL TERMINL.COM and ESPDISK.SYS against the simulated bus.
// Not a general emulator: 1 MB with segments, overrides, far calls and the plain string ops (REP only),
// no 32-bit math, only MUL (byte and word) and word DIV (F6 /4, F7 /4, /6). A .COM runs with all segments COM_SEG. Unknown opcodes stop the run with an error.
//
// Timing: ~8088 clock counts per instruction at the Portfolio's 4.9152 MHz, charged to the shared
// virtual clock, so the program polls the port at the rate the real one would.
// Port wiring = the HPC-101's 82C55A as the ROM's file transfer uses it (control word 0x92, see TERMINL.A86):
//   IN  8078h (port A, must be an input): bit1 = ESP CLK, bit0 = ESP DAT
//   OUT 807Ah (port C, must be an output): bit0 = our CLK, bit1 = our DAT;  OUT 807Bh = control word
// legacyPorts keeps the first TERMINL's wrong wiring (OUT 8078h bit4/3, IN 807Ah bit5/0) for the pre-fix fixture.
#pragma once
#include "sim.h"
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

// DOS 8.3 wildcard match: name and extension apart, '*' fills the rest of its part with '?', '?' matches any one character or none at the end.
inline bool dosMatchPart(const std::string &pat, const std::string &name, size_t width) {
  std::string p = pat; size_t star = p.find('*'); if (star != std::string::npos) p = p.substr(0, star) + std::string(width - std::min(width, star), '?');
  p.resize(width, ' '); std::string n = name; n.resize(width, ' ');
  for (size_t i = 0; i < width; i++) if (p[i] != '?' && p[i] != n[i]) return false;
  return true;
}
inline bool dosMatch(const std::string &pattern, const std::string &name) {
  auto split = [](const std::string &s, std::string &b, std::string &e) { size_t d = s.find('.'); b = s.substr(0, d); e = d == std::string::npos ? "" : s.substr(d + 1); };
  std::string pb, pe, nb, ne; split(pattern, pb, pe); split(name, nb, ne);
  if (name == "." || name == "..") { nb = name; ne = ""; }
  return dosMatchPart(pb, nb, 8) && dosMatchPart(pe, ne, 3);
}

struct Cpu8086 {
  // ── configuration / results ─────────────────────────────────────────────
  std::vector<uint8_t> keysByTick;   // key code returned for the n-th "key available?" poll (0 = none)
  std::string typed;                 // keys in the BIOS keyboard buffer, first typed first (0, scan code = an extended key); used before keysByTick
  std::string file;                  // what INT 21h AH=3Dh / 3Fh reads, whatever the name (empty: file not found)
  // INT 21h AH=4Eh / 4Fh (find first / next) search this folder whatever the path says; AH=1Ah / 2Fh set / get the DTA they write to.
  struct DirEntry { std::string name; uint8_t attr; };   // name as DOS stores it shown: "CONFIG.SYS", "GAMES" (attr 10h = folder)
  std::vector<DirEntry> dir;
  uint16_t dtaSeg = 0, dtaOff = 0x80;                 // dtaSeg 0: the program's own segment (set at the first use)
  std::string findPattern; size_t findNext = 0;      // the search running
  int dtaSets = 0;                                   // AH=1Ah calls
  int diskResets = 0;                                // AH=0Dh calls (flush the disk buffers)
  int seeks = 0;                                     // AH=42h calls that reached DOS
  bool ifl = true;                                   // IF, interrupts on: STI/CLI, INT clears it, IRET/POPF restore it (a handler must give it back)
  std::string created, written, deleted;   // INT 21h AH=3Ch: the name made (handle 6); AH=40h to handle 6: the data; AH=41h: the name removed
  bool createFails = false;          // AH=3Ch answers "access denied"
  size_t diskFree = SIZE_MAX;        // AH=40h to handle 6 writes at most this much in all (a full disk: fewer bytes than asked)
  int fileCloses = 0;                // AH=3Eh calls
  uint16_t stdinInfo = 0x80D3;       // INT 21h AX=4400h, handle 0: the keyboard (ROM 1.072); 0040h = redirected from a file
  uint16_t firstMcb = 0;             // INT 21h AH=52h: where the memory chain begins (the test builds it)
  int busyAtClaim = -1;              // 0040:0100 ("print screen running") when the program last took the link lines (control word 92h)
  sim::ns_t clearScreenNs = 5 * sim::MS, printNs = 2 * sim::MS, teletypeNs = 1 * sim::MS, keyPollNs = 150 * sim::US;
  sim::ns_t ns_per_clock = 203;      // 1 / 4.9152 MHz
  std::string screen;                // everything written by INT 10h/0Eh and INT 21h/09h
  std::vector<int> screenModes;      // INT 61h AX=0E01 calls: the DL mode of each, in order
  std::vector<uint8_t> keysConsumed;
  std::vector<uint8_t> extByTick;    // like keysByTick but an extended key: scan code, AL=0 (e.g. 4Bh Left, 4Dh Right)
  std::vector<std::pair<int,int>> windowMoves;   // INT 61h AH=11h calls: (AL distance, DL direction)
  std::vector<std::pair<int,int>> cursorSets;     // INT 10h AH=2 calls: (row, col)
  int videoModeSets = 0;                           // INT 10h AH=0 calls (each clears the screen)
  std::vector<std::pair<int,int>> origins;       // INT 61h AX=1001 calls: (row, col)
  int originRow = 0, originCol = 0;
  int refreshes = 0;                               // INT 61h AH=12h calls
  int keyPolls = 0;
  bool halted = false;               // INT 20h / INT 21h AH=4Ch
  int exitCode = 0;                  // AL of INT 21h AH=4Ch
  std::vector<uint8_t> disk;         // INT 25h reads this image (sector size from its boot sector); a read past its end fails
  int diskDrive = 2;                 // INT 21h AH=19h answers this (2 = C:)
  int lastDrive = -1;                // AL of the last INT 25h
  bool legacyPorts = false;          // old (wrong) port wiring, only for test/fixtures/TERMINL_pre_clkfix.COM
  uint8_t ppiCtl = 0x89;             // 82C55A control word: a booted Portfolio is set up for printing (A, B out; C in)
  std::vector<uint8_t> ppiCtlWrites;  // every control word the program wrote, in order
  int dateSets = 0, timeSets = 0;    // INT 21h AH=2Bh / 2Dh calls, with the last values
  int setYear = 0, setMonth = 0, setDay = 0, setHour = 0, setMinute = 0, setSecond = 0;
  std::string error;                 // non-empty: unimplemented opcode etc.
  uint64_t instructions = 0;

  // ── machine state ───────────────────────────────────────────────────────
  std::vector<uint8_t> mem = std::vector<uint8_t>(1 << 20, 0);
  uint16_t r[8] = {0};               // AX CX DX BX SP BP SI DI
  uint16_t sr[4] = {0};              // ES CS SS DS (the 8086's own numbering)
  uint16_t ip = 0x100;
  bool cf = false, zf = false, sf = false, of = false, pf = false, df = false;
  enum { ES, CS, SS, DS };

  static const uint16_t COM_SEG = 0x2000;   // where a .COM is loaded: clear of the BIOS data (0040:xxxx), as under DOS
  explicit Cpu8086(const std::vector<uint8_t> &com) {
    for (uint16_t &s : sr) s = COM_SEG;
    load(COM_SEG, 0x100, com);
    poke8(COM_SEG, 0, 0xCD); poke8(COM_SEG, 1, 0x20);   // PSP: INT 20h
    r[4] = 0xFFFE;                    // SP
  }
  Cpu8086() { r[4] = 0xFFFE; }        // empty machine: load() code, then farCall() it

  static uint32_t phys(uint16_t seg, uint16_t off) { return (((uint32_t)seg << 4) + off) & 0xFFFFF; }
  void load(uint16_t seg, uint16_t off, const std::vector<uint8_t> &bytes) { memcpy(mem.data() + phys(seg, off), bytes.data(), bytes.size()); }
  uint8_t peek8(uint16_t seg, uint16_t off) const { return mem[phys(seg, off)]; }
  uint16_t peek16(uint16_t seg, uint16_t off) const { return mem[phys(seg, off)] | (mem[phys(seg, off + 1)] << 8); }
  void poke8(uint16_t seg, uint16_t off, uint8_t v) { mem[phys(seg, off)] = v; }
  void poke16(uint16_t seg, uint16_t off, uint16_t v) { poke8(seg, off, v & 0xFF); poke8(seg, (uint16_t)(off + 1), v >> 8); }

  // Call seg:off as a FAR procedure (what DOS does with a driver's strategy and interrupt entries) and run until it returns.
  // The return address is a stub at 0000:0050 holding INT 20h, which ends the run. ES:BX and DS are whatever the caller set.
  void farCall(uint16_t seg, uint16_t off) {
    mem[0x50] = 0xCD; mem[0x51] = 0x20;
    sr[SS] = 0x9000; r[4] = 0xFFFE;
    push16(0); push16(0x50);
    sr[CS] = seg; ip = off; halted = false;
    run();
  }

  // Interrupt vectors live here, not in mem: a .COM runs at 0000:0100, so its PSP would overlap a real vector table. INT 21h
  // AH=25h/35h set and read them; the program's own INT instructions still go to the stubs in interrupt(). intCall(n) calls the
  // handler a TSR installed the way an INT instruction would (flags, CS, IP on the stack) and runs until it IRETs.
  uint32_t ivt[256] = {0};                      // segment << 16 | offset
  int residentParas = -1;                       // INT 21h AH=31h: paragraphs kept (-1 = not called)
  std::vector<uint16_t> freedSegs;              // INT 21h AH=49h: ES of each call
  std::vector<std::string> lcd = std::vector<std::string>(8, std::string(40, ' '));   // what INT 10h AH=08h reads
  int curCol = 0;
  void intCall(uint8_t n) {
    mem[0x50] = 0xCD; mem[0x51] = 0x20;
    sr[SS] = 0x9000; r[4] = 0xFFFE;
    sr[CS] = 0; ip = 0x50;                       // the return address: the INT 20h stub
    enterVector(n); halted = false;
    run();
  }
  void enterVector(uint8_t n) { push16(flags()); push16(sr[CS]); push16(ip); ifl = false; sr[CS] = ivt[n] >> 16; ip = ivt[n] & 0xFFFF; }   // what INT n does
  uint16_t ax() const { return r[0]; }
  void setAx(uint16_t v) { r[0] = v; }
  void setDx(uint16_t v) { r[2] = v; }

  // The DOS command line the program was started with: length at 80h, text from 81h (a leading space as DOS keeps it), CR.
  // A program typed with its extension gets it in the tail on DIP-DOS (ROM 1.072): "MOUNT.COM GAMES" -> " .COM GAMES" (seen on the
  // wire in Portfoliator): pass ".COM GAMES" here.
  void setTail(const std::string &t, uint16_t seg = COM_SEG) {
    std::string tail = t.empty() ? t : " " + t;
    poke8(seg, 0x80, (uint8_t)tail.size());
    for (size_t i = 0; i < tail.size(); i++) poke8(seg, (uint16_t)(0x81 + i), (uint8_t)tail[i]);
    poke8(seg, (uint16_t)(0x81 + tail.size()), 0x0D);
  }

  // Run until halted, error, or the shared clock hits its limit (the sim kills the peer then).
  void run() {
    while (!halted && error.empty()) step();
  }

 private:
  enum { AX, CX, DX, BX, SP, BP, SI, DI };
  int seg_ = -1;                      // segment override of the current instruction (-1 = none)
  int dseg() { return seg_ >= 0 ? seg_ : DS; }
  uint8_t  rd8s(int s, uint16_t a) { return mem[phys(sr[s], a)]; }
  uint16_t rd16s(int s, uint16_t a) { return rd8s(s, a) | (rd8s(s, (uint16_t)(a + 1)) << 8); }
  void wr8s(int s, uint16_t a, uint8_t v) { mem[phys(sr[s], a)] = v; }
  void wr16s(int s, uint16_t a, uint16_t v) { wr8s(s, a, v & 0xFF); wr8s(s, (uint16_t)(a + 1), v >> 8); }
  uint8_t  rd8(uint16_t a) { return rd8s(dseg(), a); }          // data in DS (or the override)
  uint16_t rd16(uint16_t a) { return rd16s(dseg(), a); }
  void wr8(uint16_t a, uint8_t v) { wr8s(dseg(), a, v); }
  void wr16(uint16_t a, uint16_t v) { wr16s(dseg(), a, v); }
  uint8_t fetch8() { return rd8s(CS, ip++); }
  uint16_t fetch16() { uint16_t v = rd16s(CS, ip); ip += 2; return v; }

  uint8_t get8(int i) { return i < 4 ? (r[i] & 0xFF) : (r[i - 4] >> 8); }
  void set8(int i, uint8_t v) { if (i < 4) r[i] = (r[i] & 0xFF00) | v; else r[i - 4] = (r[i - 4] & 0x00FF) | (v << 8); }
  uint16_t getReg(int i, bool w) { return w ? r[i] : get8(i); }
  void setReg(int i, bool w, uint16_t v) { if (w) r[i] = v; else set8(i, (uint8_t)v); }

  void push16(uint16_t v) { r[SP] -= 2; wr16s(SS, r[SP], v); }
  uint16_t pop16() { uint16_t v = rd16s(SS, r[SP]); r[SP] += 2; return v; }
  uint16_t flags() { return 0xF002 | cf | (pf << 2) | (zf << 6) | (sf << 7) | (ifl << 9) | (df << 10) | (of << 11); }
  void setFlags(uint16_t f) { cf = f & 1; pf = f & 4; zf = f & 0x40; sf = f & 0x80; ifl = f & 0x200; df = f & 0x400; of = f & 0x800; }

  void cycles(int n) { sim::spend((sim::ns_t)n * ns_per_clock); }

  // ── ModR/M ──────────────────────────────────────────────────────────────
  uint8_t mod_ = 0, reg_ = 0, rm_ = 0; uint16_t ea_ = 0; bool isReg_ = false; int eaSeg_ = DS;
  void modrm() {
    uint8_t b = fetch8();
    mod_ = b >> 6; reg_ = (b >> 3) & 7; rm_ = b & 7;
    isReg_ = mod_ == 3;
    if (isReg_) return;
    uint16_t base = 0;
    switch (rm_) {
      case 0: base = r[BX] + r[SI]; break; case 1: base = r[BX] + r[DI]; break;
      case 2: base = r[BP] + r[SI]; break; case 3: base = r[BP] + r[DI]; break;
      case 4: base = r[SI]; break;         case 5: base = r[DI]; break;
      case 6: base = (mod_ == 0) ? 0 : r[BP]; break; case 7: base = r[BX]; break;
    }
    if (mod_ == 0 && rm_ == 6) base = fetch16();
    else if (mod_ == 1) base += (int8_t)fetch8();
    else if (mod_ == 2) base += fetch16();
    ea_ = base;
    bool bp = (rm_ == 2 || rm_ == 3 || (rm_ == 6 && mod_ != 0));   // BP-based addresses default to SS
    eaSeg_ = seg_ >= 0 ? seg_ : (bp ? SS : DS);
  }
  uint16_t getRM(bool w) { return isReg_ ? getReg(rm_, w) : (w ? rd16s(eaSeg_, ea_) : rd8s(eaSeg_, ea_)); }
  void setRM(bool w, uint16_t v) { if (isReg_) setReg(rm_, w, v); else if (w) wr16s(eaSeg_, ea_, v); else wr8s(eaSeg_, ea_, (uint8_t)v); }
  int eaCost() { return isReg_ ? 0 : 8; }

  // ── ALU ─────────────────────────────────────────────────────────────────
  void setSZP(uint32_t res, bool w) {
    uint32_t m = w ? 0xFFFF : 0xFF;
    zf = (res & m) == 0; sf = (res >> (w ? 15 : 7)) & 1;
    uint8_t x = res & 0xFF; x ^= x >> 4; x ^= x >> 2; x ^= x >> 1; pf = !(x & 1);
  }
  uint16_t alu(int op, uint16_t a, uint16_t b, bool w) {
    uint32_t m = w ? 0xFFFF : 0xFF, top = w ? 0x8000 : 0x80, res = 0;
    switch (op) {
      case 0: case 2: { uint32_t c = (op == 2 && cf); res = (uint32_t)a + b + c; cf = res > m;
                        of = (~(a ^ b) & (a ^ res) & top) != 0; break; }
      case 1: res = a | b; cf = of = false; break;
      case 4: res = a & b; cf = of = false; break;
      case 6: res = a ^ b; cf = of = false; break;
      case 3: case 5: case 7: { uint32_t c = (op == 3 && cf); res = (uint32_t)a - b - c; cf = (uint32_t)a < (uint32_t)b + c;
                        of = ((a ^ b) & (a ^ res) & top) != 0; break; }
    }
    setSZP(res, w);
    return (uint16_t)(res & m);
  }
  bool cond(int c) {
    bool v = false;
    switch (c >> 1) {
      case 0: v = of; break; case 1: v = cf; break; case 2: v = zf; break; case 3: v = cf || zf; break;
      case 4: v = sf; break; case 5: v = pf; break; case 6: v = sf != of; break; case 7: v = zf || (sf != of); break;
    }
    return (c & 1) ? !v : v;
  }
  uint16_t shift(int op, uint16_t v, int n, bool w) {
    uint32_t m = w ? 0xFFFF : 0xFF, top = w ? 0x8000 : 0x80;
    for (int i = 0; i < n; i++) {
      switch (op) {
        case 4: case 6: cf = v & top; v = (v << 1) & m; break;          // SHL
        case 5: cf = v & 1; v = v >> 1; break;                          // SHR
        case 7: cf = v & 1; v = (v >> 1) | (v & top); break;            // SAR
        case 0: cf = v & top; v = ((v << 1) | cf) & m; break;           // ROL
        case 1: cf = v & 1; v = (v >> 1) | (cf ? top : 0); break;       // ROR
        default: error = "unimplemented shift/rotate"; return v;
      }
    }
    setSZP(v, w); of = false;
    return (uint16_t)v;
  }

  int posRow = 0, lfAtPos = 0;                     // the cursor row model: row set by INT 10h AH=2/0, plus line feeds printed since
  int lineFeeds() const { int n = 0; for (char c : screen) if (c == '\n') n++; return n; }

  // ── BIOS / DOS stubs ────────────────────────────────────────────────────
  void interrupt(uint8_t n) {
    uint8_t ah = r[AX] >> 8, al = r[AX] & 0xFF;
    if (n == 0x20) { halted = true; return; }
    if (n == 0x10) {
      if (ah == 0x00) { screen.clear(); videoModeSets++; posRow = 0; lfAtPos = 0; sim::spend(clearScreenNs); }   // set video mode = clear and home
      else if (ah == 0x02) { cursorSets.push_back({r[DX] >> 8, r[DX] & 0xFF}); posRow = r[DX] >> 8; curCol = r[DX] & 0xFF; lfAtPos = lineFeeds(); }   // set cursor position
      else if (ah == 0x08) { int row = posRow + lineFeeds() - lfAtPos; r[AX] = (row < 8 && curCol < 40) ? (uint8_t)lcd[row][curCol] : ' '; }   // character at the cursor
      else if (ah == 0x0E) { screen += (char)al; sim::spend(teletypeNs); }              // teletype
      else if (ah == 0x03) { int row = posRow + lineFeeds() - lfAtPos; r[DX] = (uint16_t)((row > 24 ? 24 : row) << 8); }   // cursor position (row = the last AH=2 row + line feeds since)
      return;
    }
    if (n == 0x16) {
      sim::spend(keyPollNs);
      if (!typed.empty()) {                                                             // peek, or take the first one
        bool ext = !typed[0] && typed.size() > 1;
        r[AX] = ext ? (uint16_t)((uint8_t)typed[1] << 8) : (uint8_t)typed[0]; zf = false;
        if (ah == 0x00) typed.erase(0, ext ? 2 : 1);
        return;
      }
      if (ah == 0x01) {                                                                 // key available?
        uint8_t k = keyPolls < (int)keysByTick.size() ? keysByTick[keyPolls] : 0;
        uint8_t e = keyPolls < (int)extByTick.size() ? extByTick[keyPolls] : 0;
        keyPolls++;
        pendingKey_ = k; pendingExt_ = e;
        zf = (k == 0 && e == 0);
        if (k) r[AX] = k; else if (e) r[AX] = (uint16_t)(e << 8);
      } else if (ah == 0x00) {                                                          // read key
        r[AX] = pendingExt_ ? (uint16_t)(pendingExt_ << 8) : pendingKey_;
        if (pendingKey_) keysConsumed.push_back(pendingKey_);
        pendingKey_ = 0; pendingExt_ = 0;
      }
      return;
    }
    if (n == 0x61) {                                                                    // virtual screen
      if (ah == 0x0E && al == 1) screenModes.push_back(r[DX] & 0xFF);                   // set mode
      else if (ah == 0x10 && al == 0) r[DX] = (uint16_t)((originRow << 8) | originCol);                     // get window origin
      else if (ah == 0x10 && al == 1) { originRow = r[DX] >> 8; originCol = r[DX] & 0xFF; origins.push_back({originRow, originCol}); }
      else if (ah == 0x11) windowMoves.push_back({al, r[DX] & 0xFF});                   // move the window
      else if (ah == 0x12) refreshes++;                                                 // refresh the LCD
      return;
    }
    if (n == 0x21) {
      if (ah == 0x09) { for (uint16_t a = r[DX]; rd8s(DS, a) != '$'; a++) screen += (char)rd8s(DS, a); sim::spend(printNs); }
      else if (ah == 0x40) {                                                            // write to a handle: stdout / stderr only
        if (r[BX] == 1 || r[BX] == 2) { for (uint16_t i = 0; i < r[CX]; i++) screen += (char)rd8s(DS, (uint16_t)(r[DX] + i)); sim::spend(printNs); r[AX] = r[CX]; cf = false; }
        else if (r[BX] == 6 && !created.empty()) {                                     // the file made by AH=3Ch
          size_t n = std::min((size_t)r[CX], diskFree - std::min(diskFree, written.size()));
          for (size_t i = 0; i < n; i++) written += (char)rd8s(DS, (uint16_t)(r[DX] + i));
          r[AX] = (uint16_t)n; cf = false; }
        else { error = "INT 21h AH=40h to handle " + std::to_string(r[BX]); }
      }
      else if (ah == 0x2B) { dateSets++; setYear = r[CX]; setMonth = r[DX] >> 8; setDay = r[DX] & 0xFF; r[AX] &= 0xFF00; }     // set date, AL=0 ok
      else if (ah == 0x2D) { timeSets++; setHour = r[CX] >> 8; setMinute = r[CX] & 0xFF; setSecond = r[DX] >> 8; r[AX] &= 0xFF00; }  // set time
      else if (ah == 0x4C) { halted = true; exitCode = al; }
      else if (ah == 0x0D) diskResets++;                                               // disk reset: write the buffers out
      else if (ah == 0x42) { seeks++; r[AX] = r[DX]; r[DX] = r[CX]; cf = false; }       // seek: the new position = the offset (good enough)
      else if (ah == 0x02) { screen += (char)(r[DX] & 0xFF); }                         // write one character
      else if (ah == 0x19) r[AX] = (uint16_t)((r[AX] & 0xFF00) | diskDrive);           // current drive
      else if (ah == 0x35) { r[BX] = ivt[al] & 0xFFFF; sr[ES] = ivt[al] >> 16; }       // get vector
      else if (ah == 0x25) ivt[al] = ((uint32_t)sr[DS] << 16) | r[DX];                 // set vector
      else if (ah == 0x31) { residentParas = r[DX]; halted = true; }                   // keep resident
      else if (ah == 0x3D) { cf = file.empty(); r[AX] = cf ? 2 : 5; }                   // open: file not found, or handle 5
      else if (ah == 0x3E) { cf = false; fileCloses++; }                                // close
      else if (ah == 0x3C) { std::string n; for (uint16_t a = r[DX]; rd8s(DS, a); a++) n += (char)rd8s(DS, a);   // create: handle 6
        cf = createFails; r[AX] = cf ? 5 : 6; if (!cf) { created = n; written.clear(); } }
      else if (ah == 0x2F) { sr[ES] = dtaSeg ? dtaSeg : sr[CS]; r[BX] = dtaOff; }       // get DTA
      else if (ah == 0x1A) { dtaSeg = sr[DS]; dtaOff = r[DX]; dtaSets++; }             // set DTA
      else if (ah == 0x4E || ah == 0x4F) {                                              // find first (DS:DX pattern, CX attributes) / next
        if (ah == 0x4E) {
          std::string p; for (uint16_t a = r[DX]; rd8s(DS, a); a++) p += (char)rd8s(DS, a);
          size_t cut = p.find_last_of("\\:"); findPattern = cut == std::string::npos ? p : p.substr(cut + 1);
          findNext = 0;
          for (auto &c : findPattern) c = (char)toupper((unsigned char)c);
        }
        bool withDirs = ah == 0x4F || (r[CX] & 0x10);
        cf = true; r[AX] = ah == 0x4E ? 2 : 0x12;                                      // file not found / no more files
        for (; findNext < dir.size(); findNext++) {
          const DirEntry &e = dir[findNext];
          if ((e.attr & 0x10) && !withDirs) continue;
          if (!dosMatch(findPattern, e.name)) continue;
          uint16_t seg = dtaSeg ? dtaSeg : sr[CS];
          poke8(seg, (uint16_t)(dtaOff + 0x15), e.attr);
          for (size_t i = 0; i <= e.name.size(); i++) poke8(seg, (uint16_t)(dtaOff + 0x1E + i), i < e.name.size() ? (uint8_t)e.name[i] : 0);
          findNext++; cf = false; r[AX] = 0; break;
        }
      }
      else if (ah == 0x41) { deleted.clear(); for (uint16_t a = r[DX]; rd8s(DS, a); a++) deleted += (char)rd8s(DS, a); cf = false; }   // delete
      else if (ah == 0x3F) { size_t n = std::min(file.size(), (size_t)r[CX]); for (size_t i = 0; i < n; i++) wr8s(DS, (uint16_t)(r[DX] + i), (uint8_t)file[i]); r[AX] = (uint16_t)n; cf = false; }
      else if (ah == 0x44 && al == 0) { r[DX] = stdinInfo; cf = false; }                // device information
      else if (ah == 0x52) { sr[ES] = 0x60; r[BX] = 0x10; poke16(0x60, 0x0E, firstMcb); }   // list of lists: the first memory block's segment lies before it
      else if (ah == 0x49) { freedSegs.push_back(sr[ES]); cf = false; }                // free memory
      return;
    }
    if (n == 0x25) {                                                                    // absolute disk read: AL drive, CX sectors, DX first, DS:BX
      uint16_t bps = disk.size() >= 512 ? (uint16_t)(disk[11] | disk[12] << 8) : 512;   // no whole boot sector: 512
      size_t from = (size_t)r[DX] * bps, n = (size_t)r[CX] * bps;
      lastDrive = al;
      cf = from + n > disk.size();
      if (!cf) for (size_t i = 0; i < n; i++) wr8s(DS, (uint16_t)(r[BX] + i), disk[from + i]);
      else r[AX] = 0x0408;
      push16(flags());                                                                  // DOS leaves the flags on the stack
      return;
    }
    if (n == 0x27) { residentParas = (r[DX] + 15) / 16; halted = true; return; }        // keep resident, DX = the end in bytes
    if (n == 0x1A) {                                                                    // time: DH = seconds of the virtual clock
      if (ah == 0x02) { r[DX] = (uint16_t)(((sim::now() / sim::SEC) % 60) << 8); r[CX] = 0; cf = false; }
      return;
    }
    if (ivt[n]) { enterVector(n); return; }                                             // a vector a program installed (AH=25h)
    error = "unhandled INT " + std::to_string(n);
  }
  uint8_t pendingKey_ = 0, pendingExt_ = 0;

  // ── ports ───────────────────────────────────────────────────────────────
  uint8_t portIn(uint16_t port) {
    if (!legacyPorts) {
      if (port == 0x8078 && (ppiCtl & 0x10)) {                    // port A only reads the cable when it is an input
        uint8_t v = 0;
        if (sim::read(sim::ESP_CLK, 0)) v |= 0x02;
        if (sim::read(sim::ESP_DAT, 0)) v |= 0x01;
        return v;
      }
      return 0;
    }
    if (port == 0x807A) {
      uint8_t v = 0;
      if (sim::read(sim::ESP_CLK, 0)) v |= 0x20;
      if (sim::read(sim::ESP_DAT, 0)) v |= 0x01;
      return v;
    }
    return 0;
  }
  void portOut(uint16_t port, uint8_t v) {
    if (legacyPorts) {
      if (port == 0x8078) sim::write(sim::P_CLK, (v >> 4) & 1, sim::P_DAT, (v >> 3) & 1, 0);
      return;
    }
    if (port == 0x807B && (v & 0x80)) {                           // mode set also clears the output latches
      ppiCtl = v; ppiCtlWrites.push_back(v);
      if (v == 0x92) busyAtClaim = peek8(0x40, 0x100);
      if (!(ppiCtl & 0x01)) sim::write(sim::P_CLK, 0, sim::P_DAT, 0, 0);
    } else if (port == 0x807A && !(ppiCtl & 0x01)) {              // port C writes only reach the cable when C is an output
      sim::write(sim::P_CLK, v & 1, sim::P_DAT, (v >> 1) & 1, 0);
    }
  }

  // ── one instruction ─────────────────────────────────────────────────────
  void step() {
    instructions++;
    uint16_t at = ip;
    seg_ = -1;
    bool rep = false, repne = false;
    uint8_t op = fetch8();
    for (;;) {                                                 // prefixes: segment overrides, REP
      if (op == 0x26 || op == 0x2E || op == 0x36 || op == 0x3E) seg_ = (op >> 3) & 3;
      else if (op == 0xF3 || op == 0xF2) { rep = true; repne = (op == 0xF2); }
      else break;
      cycles(2); op = fetch8();
    }
    auto bad = [&]() { char b[64]; snprintf(b, sizeof b, "unimplemented opcode %02X at %04X:%04X", op, sr[CS], at); error = b; };
    if (op == 0x06 || op == 0x0E || op == 0x16 || op == 0x1E) { push16(sr[(op >> 3) & 3]); cycles(14); return; }   // PUSH sreg
    if (op == 0x07 || op == 0x17 || op == 0x1F) { sr[(op >> 3) & 3] = pop16(); cycles(12); return; }                // POP sreg
    if (op == 0xA6 || op == 0xA7) {                                                                                 // CMPS (REPE / REPNE)
      bool w = op & 1; int stp = (w ? 2 : 1) * (df ? -1 : 1);
      uint32_t n = rep ? r[CX] : 1;
      for (uint32_t i = 0; i < n; i++) {
        uint16_t a = w ? rd16s(dseg(), r[SI]) : rd8s(dseg(), r[SI]), b = w ? rd16s(ES, r[DI]) : rd8s(ES, r[DI]);
        alu(7, a, b, w); r[SI] += stp; r[DI] += stp; if (rep) r[CX]--; cycles(22);
        if (rep && (repne ? zf : !zf)) break;
      }
      return;
    }
    if (op == 0xAE) {                                                                                               // SCASB (REPE / REPNE)
      uint32_t n = rep ? r[CX] : 1;
      for (uint32_t i = 0; i < n; i++) {
        alu(7, r[AX] & 0xFF, rd8s(ES, r[DI]), false); r[DI] += df ? -1 : 1; if (rep) r[CX]--; cycles(15);
        if (rep && (repne ? zf : !zf)) break;
      }
      return;
    }
    if (op >= 0xA4 && op <= 0xAD && op != 0xA8 && op != 0xA9 && op != 0xA6 && op != 0xA7) {                         // MOVS/STOS/LODS
      bool w = op & 1; int step = (w ? 2 : 1) * (df ? -1 : 1);
      uint32_t n = rep ? r[CX] : 1;
      for (uint32_t i = 0; i < n; i++) {
        if (op <= 0xA5) { uint16_t v = w ? rd16s(dseg(), r[SI]) : rd8s(dseg(), r[SI]); if (w) wr16s(ES, r[DI], v); else wr8s(ES, r[DI], (uint8_t)v); r[SI] += step; r[DI] += step; }
        else if (op <= 0xAB) { if (w) wr16s(ES, r[DI], r[AX]); else wr8s(ES, r[DI], r[AX] & 0xFF); r[DI] += step; }
        else { if (w) r[AX] = rd16s(dseg(), r[SI]); else set8(0, rd8s(dseg(), r[SI])); r[SI] += step; }
        cycles(17);
      }
      if (rep) r[CX] = 0;
      return;
    }

    if (op < 0x40 && (op & 7) < 6) {                          // ADD/OR/ADC/SBB/AND/SUB/XOR/CMP forms
      int aop = op >> 3; bool w = op & 1;
      switch (op & 7) {
        case 0: case 1: { modrm(); uint16_t res = alu(aop, getRM(w), getReg(reg_, w), w); if (aop != 7) setRM(w, res); cycles(3 + eaCost()); break; }
        case 2: case 3: { modrm(); uint16_t res = alu(aop, getReg(reg_, w), getRM(w), w); if (aop != 7) setReg(reg_, w, res); cycles(3 + eaCost()); break; }
        case 4: { uint16_t res = alu(aop, get8(0), fetch8(), false); if (aop != 7) set8(0, (uint8_t)res); cycles(4); break; }
        case 5: { uint16_t res = alu(aop, r[AX], fetch16(), true); if (aop != 7) r[AX] = res; cycles(4); break; }
      }
      return;
    }
    if (op >= 0x40 && op <= 0x4F) {                           // INC/DEC r16 (CF unchanged)
      int i = op & 7; bool saved = cf;
      r[i] = alu((op < 0x48) ? 0 : 5, r[i], 1, true); cf = saved; cycles(3); return;
    }
    if (op >= 0x50 && op <= 0x57) { push16(r[op & 7]); cycles(15); return; }
    if (op >= 0x58 && op <= 0x5F) { r[op & 7] = pop16(); cycles(12); return; }
    if (op >= 0x70 && op <= 0x7F) { int8_t d = (int8_t)fetch8(); if (cond(op & 0xF)) { ip += d; cycles(16); } else cycles(4); return; }
    if (op >= 0xB0 && op <= 0xB7) { set8(op & 7, fetch8()); cycles(4); return; }
    if (op >= 0xB8 && op <= 0xBF) { r[op & 7] = fetch16(); cycles(4); return; }
    switch (op) {
      case 0x80: case 0x81: case 0x83: {
        bool w = op != 0x80; modrm();
        uint16_t imm = (op == 0x81) ? fetch16() : (op == 0x83 ? (uint16_t)(int16_t)(int8_t)fetch8() : fetch8());
        uint16_t res = alu(reg_, getRM(w), imm, w); if (reg_ != 7) setRM(w, res); cycles(4 + eaCost()); return; }
      case 0x84: case 0x85: { bool w = op & 1; modrm(); alu(4, getRM(w), getReg(reg_, w), w); cycles(3 + eaCost()); return; }   // TEST
      case 0x86: case 0x87: { bool w = op & 1; modrm(); uint16_t a = getRM(w), b = getReg(reg_, w); setRM(w, b); setReg(reg_, w, a); cycles(4 + eaCost()); return; }
      case 0x88: case 0x89: { bool w = op & 1; modrm(); setRM(w, getReg(reg_, w)); cycles(2 + eaCost()); return; }
      case 0x8A: case 0x8B: { bool w = op & 1; modrm(); setReg(reg_, w, getRM(w)); cycles(2 + eaCost()); return; }
      case 0x8D: { modrm(); r[reg_] = ea_; cycles(2); return; }
      case 0x8C: { modrm(); setRM(true, sr[reg_ & 3]); cycles(2 + eaCost()); return; }                 // MOV r/m16, sreg
      case 0x8E: { modrm(); sr[reg_ & 3] = getRM(true); cycles(2 + eaCost()); return; }                // MOV sreg, r/m16
      case 0xC4: case 0xC5: { modrm(); r[reg_] = rd16s(eaSeg_, ea_); sr[op == 0xC4 ? ES : DS] = rd16s(eaSeg_, (uint16_t)(ea_ + 2)); cycles(24); return; }   // LES/LDS
      case 0x91: case 0x92: case 0x93: case 0x94: case 0x95: case 0x96: case 0x97: { uint16_t t = r[AX]; r[AX] = r[op & 7]; r[op & 7] = t; cycles(3); return; }
      case 0x9A: { uint16_t o = fetch16(), sg = fetch16(); push16(sr[CS]); push16(ip); sr[CS] = sg; ip = o; cycles(36); return; }   // CALL far
      case 0x9C: push16(flags()); cycles(14); return;
      case 0x9D: setFlags(pop16()); cycles(12); return;
      case 0xA1: r[AX] = rd16(fetch16()); cycles(14); return;
      case 0xA2: wr8(fetch16(), r[AX] & 0xFF); cycles(14); return;
      case 0xA3: wr16(fetch16(), r[AX]); cycles(14); return;
      case 0xCA: { uint16_t n = fetch16(); ip = pop16(); sr[CS] = pop16(); r[SP] += n; cycles(33); return; }
      case 0xCB: ip = pop16(); sr[CS] = pop16(); cycles(34); return;                                   // RETF
      case 0xD7: set8(0, rd8((uint16_t)(r[BX] + (r[AX] & 0xFF)))); cycles(11); return;                     // XLAT
      case 0xCF: ip = pop16(); sr[CS] = pop16(); setFlags(pop16()); cycles(44); return;              // IRET
      case 0xC2: { uint16_t n = fetch16(); ip = pop16(); r[SP] += n; cycles(24); return; }
      case 0xE3: { int8_t d = (int8_t)fetch8(); if (!r[CX]) { ip += d; cycles(18); } else cycles(6); return; }   // JCXZ
      case 0xEA: { uint16_t o = fetch16(), sg = fetch16(); sr[CS] = sg; ip = o; cycles(15); return; }   // JMP far
      case 0xFD: df = true; cycles(2); return;
      case 0x90: cycles(3); return;
      case 0x98: r[AX] = (int16_t)(int8_t)(r[AX] & 0xFF); cycles(2); return;
      case 0xA0: set8(0, rd8(fetch16())); cycles(14); return;                       // MOV AL,[moffs] (the only A0-A3 form A86 emits for TERMINL)
      case 0xA8: alu(4, get8(0), fetch8(), false); cycles(4); return;
      case 0xA9: alu(4, r[AX], fetch16(), true); cycles(4); return;
      case 0xC3: ip = pop16(); cycles(20); return;
      case 0xC6: case 0xC7: { bool w = op & 1; modrm(); setRM(w, w ? fetch16() : fetch8()); cycles(4 + eaCost()); return; }
      case 0xCD: { uint8_t n = fetch8(); cycles(51); interrupt(n); return; }
      case 0xD0: case 0xD1: { bool w = op & 1; modrm(); setRM(w, shift(reg_, getRM(w), 1, w)); cycles(2 + eaCost()); return; }
      case 0xD2: case 0xD3: { bool w = op & 1; modrm(); int n = r[CX] & 0xFF; setRM(w, shift(reg_, getRM(w), n, w)); cycles(8 + 4 * n); return; }
      case 0xE2: { int8_t d = (int8_t)fetch8(); if (--r[CX]) { ip += d; cycles(17); } else cycles(5); return; }
      case 0xE8: { int16_t d = (int16_t)fetch16(); push16(ip); ip += d; cycles(23); return; }
      case 0xE9: { int16_t d = (int16_t)fetch16(); ip += d; cycles(15); return; }
      case 0xEB: { int8_t d = (int8_t)fetch8(); ip += d; cycles(15); return; }
      case 0xEC: set8(0, portIn(r[DX])); cycles(14); return;
      case 0xED: r[AX] = portIn(r[DX]); cycles(14); return;
      case 0xEE: portOut(r[DX], r[AX] & 0xFF); cycles(14); return;
      case 0xF6: case 0xF7: {
        bool w = op & 1; modrm();
        if (reg_ == 0) { alu(4, getRM(w), w ? fetch16() : fetch8(), w); cycles(5 + eaCost()); return; }   // TEST r/m,imm
        if (reg_ == 2) { setRM(w, ~getRM(w)); cycles(3 + eaCost()); return; }                             // NOT
        if (reg_ == 3) { setRM(w, alu(5, 0, getRM(w), w)); cycles(3 + eaCost()); return; }                // NEG
        if (w && reg_ == 4) { uint32_t p = (uint32_t)r[AX] * getRM(true); r[AX] = (uint16_t)p; r[DX] = (uint16_t)(p >> 16); cf = of = (r[DX] != 0); cycles(124 + eaCost()); return; }   // MUL r/m16 (ISFRAGD.COM)
        if (!w && reg_ == 4) { r[AX] = (uint16_t)((r[AX] & 0xFF) * getRM(false)); cf = of = (r[AX] >> 8) != 0; cycles(70 + eaCost()); return; }   // MUL r/m8 (NETTIME.COM)
        if (w && reg_ == 6) { uint16_t dv = getRM(true); if (!dv) { error = "divide by zero"; return; }
          uint32_t n = ((uint32_t)r[DX] << 16) | r[AX]; if (n / dv > 0xFFFF) { error = "divide overflow"; return; }
          r[AX] = (uint16_t)(n / dv); r[DX] = (uint16_t)(n % dv); cycles(150 + eaCost()); return; }                                                                           // DIV r/m16
        bad(); return; }
      case 0xFE: case 0xFF: {
        bool w = op & 1; modrm(); bool saved = cf;
        if (reg_ == 0) { setRM(w, alu(0, getRM(w), 1, w)); cf = saved; cycles(3 + eaCost()); return; }
        if (reg_ == 1) { setRM(w, alu(5, getRM(w), 1, w)); cf = saved; cycles(3 + eaCost()); return; }
        if (op == 0xFF && reg_ == 2) { uint16_t t = getRM(true); push16(ip); ip = t; cycles(23); return; }
        if (op == 0xFF && reg_ == 4) { ip = getRM(true); cycles(15); return; }
        if (op == 0xFF && (reg_ == 3 || reg_ == 5)) {                                                   // CALL/JMP far [m]
          uint16_t o = rd16s(eaSeg_, ea_), sg = rd16s(eaSeg_, (uint16_t)(ea_ + 2));
          if (reg_ == 3) { push16(sr[CS]); push16(ip); }
          sr[CS] = sg; ip = o; cycles(37); return; }
        if (op == 0xFF && reg_ == 6) { push16(getRM(true)); cycles(16); return; }
        bad(); return; }
      case 0xF5: cf = !cf; cycles(2); return;
      case 0xF8: cf = false; cycles(2); return;
      case 0xF9: cf = true; cycles(2); return;
      case 0xFC: df = false; cycles(2); return;
      case 0xFA: case 0xFB: ifl = op == 0xFB; cycles(2); return;                                // CLI / STI
      default: bad(); return;
    }
  }
};
