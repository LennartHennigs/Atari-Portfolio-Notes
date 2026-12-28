// The Portfolio programs in TOOLS/ as real binaries in the host 8086 emulator (cpu8086.h): 4DIP, BOOT, TSRS, ISFRAGD, BIOSVER.
// Moved here from the Portfolio WiFi Bridge repository with the programs (12/2026); same tests, same names.
#include "testkit.h"

// ───────────────────────── a resident program, run as DOS would ─────────────────────────
static const uint32_t OLD17 = 0xF0001234, OLD05 = 0xF0005678, OLD21 = 0xF0002100;
struct ComRig {
  Cpu8086 cpu; std::vector<uint8_t> com; uint16_t seg = 0x1000, resSeg = 0;
  explicit ComRig(const std::vector<uint8_t> &c) : com(c) {
    cpu.ivt[0x17] = OLD17; cpu.ivt[0x05] = OLD05; cpu.ivt[0x21] = OLD21;
    cpu.load(0xF000, 0x2100, V({0xB0, 0x99, 0xCF}));             // the old INT 21h: mov al, 99h; iret
  }
  // Run the .COM as DOS would: a fresh copy in its own segment each time. When it stays resident, everything above its resident
  // end is wiped (DOS hands that memory to the next program): the handlers must not need any of it.
  void exec(const char *tail) {
    seg += 0x1000;
    for (int i = 0; i < 0x100; i++) cpu.poke8(seg, (uint16_t)i, 0);
    cpu.poke8(seg, 0, 0xCD); cpu.poke8(seg, 1, 0x20);
    cpu.load(seg, 0x100, com);
    cpu.setTail(tail, seg);
    cpu.sr[Cpu8086::CS] = cpu.sr[Cpu8086::DS] = cpu.sr[Cpu8086::ES] = cpu.sr[Cpu8086::SS] = seg;
    cpu.r[4] = 0xFFFE; cpu.ip = 0x100; cpu.halted = false; cpu.screen.clear(); cpu.residentParas = -1; cpu.run();
    if (cpu.residentParas > 0) {
      resSeg = seg;
      for (uint32_t a = (uint32_t)cpu.residentParas * 16; a < 0x10000; a++) cpu.poke8(seg, (uint16_t)a, 0xCC);
    }
  }
};

// ── 4DIP.COM: the command stack and aliases at the DOS prompt (INT 21h AH=0Ah), run like ESPPRN ──
struct HistRig : ComRig {
  HistRig(const char *aliases = "") : ComRig(tool("4dip/4DIP.COM")) {
    sim::reset(); cpu.file = aliases; exec(*aliases ? " X.TXT" : "");
  }
  // One line typed into a buffer for max characters (Enter included). Returns what the caller finds in it.
  std::string line(const std::string &keys, uint8_t max = 80) {
    cpu.typed = keys; cpu.screen.clear();
    for (int i = 0; i < 90; i++) cpu.poke8(0x8000, (uint16_t)i, 0xEE);
    cpu.poke8(0x8000, 0, max);
    for (int i = 0; i < 8; i++) if (i != 4) cpu.r[i] = (uint16_t)(0x1110 + i);
    cpu.setAx(0x0A55); cpu.setDx(0); cpu.sr[Cpu8086::DS] = 0x8000; cpu.sr[Cpu8086::ES] = 0x7000;
    cpu.intCall(0x21);
    std::string s; uint8_t n = cpu.peek8(0x8000, 1);
    for (int i = 0; i < n && i < 90; i++) s += (char)cpu.peek8(0x8000, (uint16_t)(2 + i));
    return s;
  }
};
static const std::string UP("\0\x48", 2), DOWN("\0\x50", 2);
TEST(fourdip_reads_a_line_and_changes_no_register) {
  HistRig r; CHECK(r.cpu.residentParas > 0 && r.cpu.error.empty(), "loaded: %s", r.cpu.error.c_str());
  CHECK(r.cpu.screen.find("4DIP v" + sourceVersion("TOOLS/4dip/4DIP.ASM") + " installed.") != std::string::npos, "says it is installed: '%s'", r.cpu.screen.c_str());
  CHECK(r.line("dix\br\r") == "dir" && r.cpu.peek8(0x8000, 5) == 13, "typed, with a Backspace");
  CHECK(r.cpu.ax() == 0x0A55 && r.cpu.r[2] == 0 && r.cpu.r[1] == 0x1111 && r.cpu.r[3] == 0x1113 && r.cpu.r[5] == 0x1115 && r.cpu.r[6] == 0x1116 && r.cpu.r[7] == 0x1117,
        "registers as before: AX %04x DX %04x CX %04x BX %04x BP %04x SI %04x DI %04x", r.cpu.r[0], r.cpu.r[2], r.cpu.r[1], r.cpu.r[3], r.cpu.r[5], r.cpu.r[6], r.cpu.r[7]);
  CHECK(r.cpu.sr[Cpu8086::DS] == 0x8000 && r.cpu.sr[Cpu8086::ES] == 0x7000, "DS and ES as before");
  CHECK(r.line("abcdefgh\r", 5) == "abcd", "no more than fits the caller's buffer");
  uint16_t first = r.resSeg;
  r.exec(""); CHECK(r.cpu.screen.find("removed") != std::string::npos && r.cpu.residentParas < 0, "run again: it removes itself: '%s'", r.cpu.screen.c_str());
  CHECK(r.cpu.ivt[0x21] == OLD21 && !r.cpu.freedSegs.empty() && r.cpu.freedSegs.back() == first, "INT 21h back, its memory freed");
  r.exec(""); CHECK(r.cpu.residentParas > 0 && r.cpu.ivt[0x21] >> 16 == r.resSeg, "and once more: installed again");
}
TEST(fourdip_typed_with_its_extension_installs_without_an_alias_file) {   // DIP-DOS: "4DIP.COM" -> tail ".COM"
  HistRig r; r.exec("");                         // remove the copy the rig installed
  r.exec(".COM");
  CHECK(r.cpu.residentParas > 0 && r.cpu.screen.find("4DIP v" + sourceVersion("TOOLS/4dip/4DIP.ASM") + " installed.") != std::string::npos, "4DIP.COM: '%s'", r.cpu.screen.c_str());
  r.cpu.file = "dd dir a:\r\n"; r.exec(""); r.exec(".COM X.TXT");
  CHECK(r.line("dd\r") == "dir a:", "4DIP.COM X.TXT reads the alias file: '%s'", r.cpu.screen.c_str());
  r.exec(""); r.exec(".\\X.TXT");
  CHECK(r.line("dd\r") == "dir a:", "4DIP .\\X.TXT: a file name that starts with a dot is not an extension: '%s'", r.cpu.screen.c_str());
  r.exec(""); r.exec("..\\X.TXT");
  CHECK(r.line("dd\r") == "dir a:", "4DIP ..\\X.TXT too: '%s'", r.cpu.screen.c_str());
}
TEST(fourdip_lab_aliases_c_d_and_dash) {   // lab/boot/ALIASES.TXT
  auto f = readFile(std::string(REPO_DIR) + "/lab/boot/ALIASES.TXT"); std::string al(f.begin(), f.end());
  CHECK(!al.empty(), "ALIASES.TXT missing");
  HistRig r(al.c_str());
  CHECK(r.line("c\r") == "cls" && r.line("d /w\r") == "dir /w" && r.line("-\r") == "cd ..", "c, d /w, -");
  CHECK(r.line("d:\r") == "d:" && r.line("cd ..\r") == "cd ..", "d: and cd .. stay as typed");
}
TEST(fourdip_up_and_down_walk_the_last_ten_lines_round) {
  HistRig r;
  CHECK(r.line(UP + DOWN + "x0\r") == "x0", "nothing to recall yet");
  for (int i = 1; i <= 10; i++) r.line("x" + std::to_string(i) + "\r");   // x0 is dropped, x1 .. x10 stay
  CHECK(r.line("junk" + UP + "\x1B\r").empty(), "Esc clears the line");
  CHECK(r.line(UP + UP + "\r") == "x9", "Up twice");                      // (now x2 .. x10, x9)
  CHECK(r.line(UP + UP + UP + DOWN + "\r") == "x10", "Up three times, Down once");   // (x3 .. x10, x9, x10)
  CHECK(r.line(DOWN + "\r") == "x3", "Down on the empty line: the oldest");   // (x4 .. x10, x9, x10, x3)
  std::string round; for (int i = 0; i < 11; i++) round += UP;
  CHECK(r.line(round + "\r") == "x3", "Up past the oldest: the newest");
}
TEST(fourdip_replaces_the_first_word_by_its_alias) {
  HistRig r("dd dir a:\r\nlonger x\r\n");
  CHECK(r.line("DD /w /p 12\r") == "dir a: /w /p 12" && r.cpu.peek8(0x8000, 17) == 13, "longer than the name, the rest kept");
  CHECK(r.line("longer 1 2\r") == "x 1 2", "shorter than the name");
  CHECK(r.line("ddx\r") == "ddx" && r.line("a dd\r") == "a dd", "only a whole first word");
  CHECK(r.line("long 1\r") == "long 1", "the start of a name is not the name");
  CHECK(r.line("dd 1234\r", 10) == "dd 1234", "does not fit the caller's buffer: as typed");
  CHECK(r.line(UP + UP + UP + UP + UP + "\r") == "x 1 2" && r.cpu.screen.find("longer 1 2") != std::string::npos, "the history keeps what was typed: '%s'", r.cpu.screen.c_str());
}
// Tab completes the last word to a file name, like 4DOS: again = the next match (round), Shift-Tab = the one before; a folder gets a '\';
// what was typed before the name (A:\, SUB\) stays; "." and ".." are skipped. DOS's find first / next (INT 21h 4Eh / 4Fh) with
// 4DIP's own DTA: the caller's DTA is given back.
static const std::string TAB("\t"), STAB("\0\x0F", 2);
static void tabDir(HistRig &r) {
  r.cpu.dir = { {".", 0x10}, {"..", 0x10}, {"4DIP.COM", 0x20}, {"CONFIG.SYS", 0x20}, {"GAMES", 0x10}, {"COMMAND.COM", 0x20}, {"README.TXT", 0x20} };
  r.cpu.dtaSeg = 0x5000; r.cpu.dtaOff = 0x0080;                    // the caller's DTA
}
TEST(fourdip_tab_completes_the_last_word_and_cycles_like_4dos) {
  HistRig r; tabDir(r);
  CHECK(r.line("type re" + TAB + "\r") == "type README.TXT", "one match: '%s'", r.line("type re" + TAB + "\r").c_str());
  CHECK(r.line("dir co" + TAB + "\r") == "dir CONFIG.SYS", "the first of two matches, in directory order");
  CHECK(r.line("dir co" + TAB + TAB + "\r") == "dir COMMAND.COM", "Tab again: the next");
  CHECK(r.line("dir co" + TAB + TAB + TAB + "\r") == "dir CONFIG.SYS", "past the last: round to the first");
  CHECK(r.line("dir co" + TAB + TAB + STAB + "\r") == "dir CONFIG.SYS", "Shift-Tab: the one before");
  CHECK(r.line("dir co" + STAB + "\r") == "dir COMMAND.COM", "Shift-Tab first: the last match");
  CHECK(r.line("cd ga" + TAB + "\r") == "cd GAMES", "a folder gets no backslash: DIP-DOS refuses CD GAMES\\ (ROM 1.072)");
  CHECK(r.line("type a:\\re" + TAB + "\r") == "type a:\\README.TXT", "the drive and folder typed stay as typed");
  CHECK(r.line("dir c*.s" + TAB + "\r") == "dir CONFIG.SYS", "a word with a dot: matched as typed plus *");
  CHECK(r.line("zz" + TAB + "\r") == "zz", "no match: the line stays");
  CHECK(r.line("x " + TAB + "\r") == "x 4DIP.COM", "an empty word: every name, '.' and '..' skipped");
  CHECK(r.line("type re" + TAB + "x\r") == "type README.TXTx", "typing goes on after the name");
  CHECK(r.line("dir co" + TAB + "\b" + TAB + "\r") == "dir CONFIG.SYS", "a key between ends the cycle: Tab starts on the new word CONFIG.SY (a cycle going on would show COMMAND.COM)");
}
TEST(fourdip_tab_gives_the_dta_and_registers_back) {
  HistRig r; tabDir(r);
  int sets = r.cpu.dtaSets;
  CHECK(r.line("type re" + TAB + "\r") == "type README.TXT", "completed");
  CHECK(r.cpu.dtaSeg == 0x5000 && r.cpu.dtaOff == 0x0080, "the caller's DTA is back: %04x:%04x", r.cpu.dtaSeg, r.cpu.dtaOff);
  CHECK(r.cpu.dtaSets >= sets + 2, "4DIP set its own DTA and then the caller's (%d calls)", r.cpu.dtaSets - sets);
  CHECK(r.cpu.ax() == 0x0A55 && r.cpu.r[1] == 0x1111 && r.cpu.r[3] == 0x1113 && r.cpu.r[6] == 0x1116 && r.cpu.r[7] == 0x1117 &&
        r.cpu.sr[Cpu8086::DS] == 0x8000 && r.cpu.sr[Cpu8086::ES] == 0x7000, "registers as before");
  CHECK(r.line("a b c d e f g h i j k l m n o p q r s t u v w x y z 0 1 2 3 4 5 6 7 8 9 a b c d e f g h i j k l m n o p re" + TAB + "\r", 80).size() <= 79,
        "a completion that does not fit the caller's buffer is cut, never written past it");
}

TEST(fourdip_leaves_input_from_a_file_to_dos) {
  HistRig r; r.cpu.stdinInfo = 0x0040;                           // DEBUG < SCRIPT.TXT
  r.line("dir\r");
  CHECK((r.cpu.ax() & 0xFF) == 0x99 && r.cpu.typed.size() == 4, "passed on to DOS (AX %04x), no key taken", r.cpu.ax());
  CHECK(r.cpu.r[2] == 0 && r.cpu.r[3] == 0x1113 && r.cpu.sr[Cpu8086::DS] == 0x8000, "with the caller's registers");
  r.cpu.stdinInfo = 0x80D3;
  r.line("dir\r", 1); CHECK((r.cpu.ax() & 0xFF) == 0x99, "a buffer without room goes to DOS too");
}

// /V on the resident ones: the version, nothing installed, and an installed copy is not removed by it.
TEST(resident_tools_print_their_version_with_slash_v_and_stay_as_they_are) {
  { HistRig r;                                                    // installed
    uint32_t hooked = r.cpu.ivt[0x21];
    r.exec("/V");
    std::string want = versionLine("4DIP", "TOOLS/4dip/4DIP.ASM");
    CHECK(r.cpu.screen == want && r.cpu.ivt[0x21] == hooked && r.cpu.residentParas < 0, "4DIP /V while loaded: '%s' (want '%s'), still loaded", r.cpu.screen.c_str(), want.c_str());
  }
  { Cpu8086 cpu(tool("tsrs/TSRS.COM")); sim::reset(); cpu.setTail("/V"); cpu.run();
    std::string want = versionLine("TSRS", "TOOLS/tsrs/TSRS.ASM");
    CHECK(cpu.halted && cpu.exitCode == 0 && cpu.screen == want, "TSRS /V: '%s' (want '%s')", cpu.screen.c_str(), want.c_str()); }
}
// BOOT.COM: the disk buffers written out, then the ROM's restart at FFFF:0000; the word at 0040:0072 says which one (ROM 1.072, E000:00B6,
// as a PC BIOS): 1234h = Ctrl-Alt-Del's warm start (RAM and C: stay), anything else = a cold start. FFFF:0000 holds INT 20h here, so the
// jump shows as the program "ending" with CS = FFFFh.
struct BootRun { std::string screen; bool rebooted = false; uint16_t flag = 0; int resets = 0, exitCode = -1; };
static BootRun bootRun(const char *tail) {
  BootRun r; sim::reset();
  Cpu8086 cpu(tool("boot/BOOT.COM"));
  cpu.poke16(0x40, 0x72, 0x5555);
  cpu.poke8(0xFFFF, 0, 0xCD); cpu.poke8(0xFFFF, 1, 0x20);
  cpu.setTail(tail); cpu.run();
  r.screen = cpu.screen; r.rebooted = cpu.halted && cpu.sr[Cpu8086::CS] == 0xFFFF; r.flag = cpu.peek16(0x40, 0x72); r.resets = cpu.diskResets; r.exitCode = cpu.exitCode;
  return r;
}
TEST(boot_restarts_warm_or_with_slash_c_cold_after_writing_the_disk_buffers) {
  BootRun r = bootRun("");
  CHECK(r.rebooted && r.flag == 0x1234 && r.resets == 1, "BOOT: warm (flag %04X), buffers written %d, jumped %d", r.flag, r.resets, r.rebooted);
  for (const char *t : {"/C", "/c", ".COM /C"}) {
    r = bootRun(t);
    CHECK(r.rebooted && r.flag != 0x1234 && r.resets == 1, "BOOT %s: cold (flag %04X), buffers written %d, jumped %d", t, r.flag, r.resets, r.rebooted);
  }
  for (const char *t : {"/X", "now", "/CX"}) {
    r = bootRun(t);
    CHECK(!r.rebooted && r.exitCode == 1 && r.screen.find("BOOT [/C]") != std::string::npos && r.resets == 0, "BOOT %s: usage, no restart: '%s'", t, r.screen.c_str());
  }
  r = bootRun("/V");
  std::string want = versionLine("BOOT", "TOOLS/boot/BOOT.ASM");
  CHECK(!r.rebooted && r.screen == want && r.exitCode == 0, "BOOT /V: '%s' (want '%s')", r.screen.c_str(), want.c_str());
}
// ───────────────────────── TSRS.COM in the 8086 emulator ─────────────────────────
// A memory chain as DOS builds it (the layout seen on ROM 1.072): blocks one after the other, a program's block belongs to itself.
struct TsrRig {
  Cpu8086 cpu; uint16_t at = 0x1000, lastMcb = 0;
  TsrRig() : cpu(tool("tsrs/TSRS.COM")) { sim::reset(); cpu.firstMcb = at; }
  uint16_t block(uint16_t owner, uint16_t paras) {               // returns the segment of its contents
    lastMcb = at; cpu.poke8(at, 0, 'M'); cpu.poke16(at, 1, owner); cpu.poke16(at, 3, paras); at = (uint16_t)(at + 1 + paras); return (uint16_t)(lastMcb + 1);
  }
  void text(uint16_t seg, uint16_t off, const std::string &s) { for (size_t i = 0; i < s.size(); i++) cpu.poke8(seg, (uint16_t)(off + i), (uint8_t)s[i]); }
  uint16_t program(uint16_t paras, uint16_t parent, uint16_t env) {   // parent 0 = itself (COMMAND.COM)
    uint16_t p = block((uint16_t)(at + 1), paras); cpu.poke16(p, 0, 0x20CD); cpu.poke16(p, 0x16, parent ? parent : p); cpu.poke16(p, 0x2C, env); return p;
  }
  uint16_t tsr(uint16_t paras, uint16_t parent, const std::string &env) {   // the environment lies before the program
    uint16_t e = block((uint16_t)(at + 1 + 4 + 1), 4); text(e, 0, env); return program(paras, parent, e);
  }
  // What TSRS must print at the end after run(): free = the gap below it, its own block and the memory above, headers included.
  std::string totals(uint32_t used, uint16_t gapAt) { char b[80]; snprintf(b, sizeof b, "Total used %9u bytes\r\nFree       %9u bytes\r\n", used, (Cpu8086::COM_SEG - 1 - gapAt + 0x1001 + 0x2001) * 16u); return b; }
  int run() {                                                    // TSRS's own block up to COM_SEG, then free memory
    block(0, (uint16_t)(Cpu8086::COM_SEG - 2 - at)); block(Cpu8086::COM_SEG, 0x1000); cpu.poke16(Cpu8086::COM_SEG, 0x16, 0x1000);
    block(0, 0x2000); cpu.poke8(lastMcb, 0, 'Z');
    return finish();
  }
  int finish() { sim::startPeer(1 * MS, [&] { cpu.run(); }); settle(20 * SEC); CHECK(cpu.halted && cpu.error.empty(), "runs to its end: %s", cpu.error.c_str()); return cpu.exitCode; }
};
static std::string env(const char *vars, const char *path) { return std::string(vars) + std::string("\0\0\1\0", 4) + path + std::string(1, 0); }
TEST(tsrs_lists_each_resident_program_with_all_its_memory) {
  TsrRig r; uint16_t sh = r.program(0x10, 0, 0);
  r.block(sh, 0x63);                                             // COMMAND.COM's data: not a program
  r.tsr(0x36, sh, env("PATH=A:\\;C:\\", "A:\\UTIL\\hello.COM"));
  uint16_t big = r.tsr(0x100, sh, env("", "B:X.EXE")); r.block(big, 0x0F);   // no variables; a second block of its own
  uint16_t gap = r.at; CHECK(r.run() == 0, "ERRORLEVEL 0");
  CHECK(r.cpu.screen == "HELLO.COM        960 bytes\r\nX.EXE           4448 bytes\r\n" + r.totals(5408, gap), "got:\n%s", r.cpu.screen.c_str());
}
TEST(tsrs_takes_the_name_from_the_block_header_when_the_environment_is_gone) {
  TsrRig r; uint16_t sh = r.program(0x10, 0, 0);
  r.text(r.program(0x36, sh, 0x1005) - 1, 8, std::string("espprn\0", 7));   // an old environment address, now somebody else's block
  r.text(r.program(0x49, sh, 0) - 1, 8, "LONGNAME");              // 8 characters, no 0: the program's own CD 20 follows
  uint16_t other = r.block(0x7777, 4); r.text(other, 0, env("A=1", "C:\\WRONG.COM"));
  r.text(r.program(0x0F, sh, other) - 1, 8, "A\x88\xE7");         // junk, as ROM 1.072 leaves it
  r.program(0x0F, sh, 0);                                        // nothing at all
  uint16_t gap = r.at; r.run();
  CHECK(r.cpu.screen == "ESPPRN           880 bytes\r\nLONGNAME        1184 bytes\r\n(no name)        256 bytes\r\n(no name)        256 bytes\r\n" + r.totals(2576, gap), "got:\n%s", r.cpu.screen.c_str());
}
static std::string mcbName(ComRig &p) { std::string s; for (int i = 8; i < 16; i++) s += (char)p.cpu.peek8((uint16_t)(p.resSeg - 1), (uint16_t)i); return s; }
TEST(our_resident_programs_free_the_environment_and_leave_their_name) {
  HistRig h;
  CHECK(mcbName(h) == std::string("4DIP\0", 8), "4DIP: '%s'", mcbName(h).c_str());
  CHECK(h.cpu.freedSegs.size() == 1, "4DIP gives one block back: its environment");
}
TEST(tsrs_counts_past_64_kb_and_reports_none_or_a_damaged_chain) {
  { TsrRig r; uint16_t sh = r.program(0x10, 0, 0); r.at = 0x3100;   // after TSRS: one program of 100,000 bytes
    r.cpu.poke16(0x1000, 3, 0x0FFE); r.at = 0x1FFF; r.block(Cpu8086::COM_SEG, 0x1000); r.cpu.poke16(Cpu8086::COM_SEG, 0x16, sh);
    r.program(6249, sh, 0); r.cpu.poke8(r.lastMcb, 0, 'Z'); r.finish();
    CHECK(r.cpu.screen.find("100000 bytes\r\nTotal used    100000 bytes") != std::string::npos, "got:\n%s", r.cpu.screen.c_str()); }
  { TsrRig r; r.program(0x10, 0, 0); uint16_t gap = r.at; CHECK(r.run() == 0 && r.cpu.screen == r.totals(0, gap), "none: '%s'", r.cpu.screen.c_str()); }
  { TsrRig r; r.program(0x10, 0, 0); r.program(0x10, 0x1001, 0); r.cpu.poke8(r.at, 0, 'X');
    CHECK(r.finish() == 1 && r.cpu.screen.find("damaged") != std::string::npos, "damaged: '%s'", r.cpu.screen.c_str()); }
}

// ───────────────────────── 6h. ISFRAGD.COM: which files are stored in more than one piece ─────────────────────────
// The real binary in the 8086 emulator, reading a FAT12 image through INT 25h. The images are built here by hand, not by our
// Fat12Image code, so a shared mistake in both would show.
struct FatImg {
  int bps, spc, res = 1, nfats = 2, spf, rootN, total; std::vector<uint8_t> d;
  FatImg(int sectors, int bytesPerSector = 512, int sectorsPerCluster = 1) : bps(bytesPerSector), spc(sectorsPerCluster), total(sectors) {
    int clusters = sectors / spc; spf = ((clusters + 2) * 3 / 2 + bps - 1) / bps; rootN = 224 * 32 / bps;
    d.assign((size_t)sectors * bps, 0);
    d[11] = bps & 0xFF; d[12] = bps >> 8; d[13] = (uint8_t)spc; d[14] = res; d[16] = nfats; d[17] = 224 & 0xFF; d[18] = 224 >> 8;
    d[19] = sectors & 0xFF; d[20] = sectors >> 8; d[21] = 0xF8; d[22] = spf & 0xFF; d[23] = spf >> 8; d[510] = 0x55; d[511] = 0xAA;
    fat(0, 0xFF8); fat(1, 0xFFF);
  }
  size_t fatOff() const { return (size_t)res * bps; }
  size_t rootOff() const { return (size_t)(res + nfats * spf) * bps; }
  size_t clusterOff(int c) const { return (size_t)(res + nfats * spf + rootN + (c - 2) * spc) * bps; }
  void fat(int c, int v) {
    for (int f = 0; f < nfats; f++) {
      uint8_t *p = d.data() + fatOff() + (size_t)f * spf * bps + c + c / 2;
      if (c & 1) { p[0] = (p[0] & 0x0F) | ((v & 0x0F) << 4); p[1] = v >> 4; } else { p[0] = v & 0xFF; p[1] = (p[1] & 0xF0) | ((v >> 8) & 0x0F); }
    }
  }
  void chain(std::initializer_list<int> cs) {                    // clusters in this order, the last one ends the file
    int prev = -1; for (int c : cs) { if (prev >= 0) fat(prev, c); prev = c; } fat(prev, 0xFFF);
  }
  void entry(size_t dirOff, int slot, const char *name11, int attr, int cluster, uint32_t size = 100) {
    uint8_t *e = d.data() + dirOff + (size_t)slot * 32; memset(e, 0, 32); memcpy(e, name11, 11); e[11] = attr;
    e[26] = cluster & 0xFF; e[27] = cluster >> 8; memcpy(e + 28, &size, 4);
  }
};
struct IsfRun { std::string screen, err; int exitCode = -1, drive = -1; bool halted = false; };
static IsfRun isfragd(const FatImg &img, const char *tail = "") {
  IsfRun r; sim::reset();
  auto bin = tool("isfragd/ISFRAGD.COM"); if (bin.empty()) { r.err = "ISFRAGD.COM missing: run TOOLS/isfragd/build.sh"; return r; }
  Cpu8086 cpu(bin); cpu.disk = img.d; cpu.setTail(tail);
  sim::startPeer(1 * MS, [&] { cpu.run(); });
  settle(20 * SEC);
  r.screen = cpu.screen; r.exitCode = cpu.exitCode; r.halted = cpu.halted; r.drive = cpu.lastDrive; r.err = cpu.error;
  return r;
}
TEST(isfragd_lists_only_the_files_in_more_than_one_piece) {
  FatImg im(360);
  im.entry(im.rootOff(), 0, "A       RUN", 0x20, 2); im.chain({2, 3, 4});                 // one run
  im.entry(im.rootOff(), 1, "B       TXT", 0x20, 5); im.chain({5, 7});                    // 5, gap, 7: two runs
  im.entry(im.rootOff(), 2, "LONGNAMEDAT", 0x20, 9); im.chain({9, 10, 20, 21, 30});       // three runs, 8.3 name without a dot trimmed
  im.entry(im.rootOff(), 3, "EMPTY   TXT", 0x20, 0, 0);                                   // no clusters at all
  IsfRun r = isfragd(im);
  CHECK(r.err.empty() && r.halted, "ran: %s", r.err.c_str());
  CHECK(r.screen == "C:\\B.TXT  2 parts\r\nC:\\LONGNAME.DAT  3 parts\r\n2 of 3 files\r\n", "screen '%s'", r.screen.c_str());
  CHECK(r.exitCode == 1, "ERRORLEVEL 1 when something is fragmented (%d)", r.exitCode);
}
TEST(isfragd_says_so_when_nothing_is_fragmented_and_finds_folders_and_the_drive_argument) {
  FatImg im(360);
  im.entry(im.rootOff(), 0, "GAMES      ", 0x10, 10); im.chain({10});                      // folder with three files
  im.entry(im.clusterOff(10), 0, ".          ", 0x10, 10); im.entry(im.clusterOff(10), 1, "..         ", 0x10, 0);
  im.entry(im.clusterOff(10), 2, "X       RUN", 0x20, 11); im.chain({11, 12, 13});
  im.entry(im.clusterOff(10), 3, "Y       RUN", 0x20, 14); im.chain({14});
  im.entry(im.rootOff(), 1, "Z       BIN", 0x20, 20); im.chain({20, 21});
  IsfRun r = isfragd(im, "a:");
  CHECK(r.err.empty() && r.halted && r.drive == 0, "drive A: read (%d) %s", r.drive, r.err.c_str());
  CHECK(r.screen == "No fragmented files, 3 files\r\n" && r.exitCode == 0, "screen '%s' exit %d", r.screen.c_str(), r.exitCode);
  im.fat(11, 14); im.fat(14, 0xFFF); im.chain({11, 12, 14});                              // X.RUN now 11, 12, 14: two runs
  im.chain({14});                                                                         // (Y.RUN shares 14: harmless here)
  r = isfragd(im, "B:");
  CHECK(r.drive == 1 && r.screen.find("B:\\GAMES\\X.RUN  2 parts\r\n") == 0, "subfolder path and drive B: (%d) '%s'", r.drive, r.screen.c_str());
}
TEST(isfragd_goes_on_in_the_folder_it_came_from_and_through_folders_longer_than_a_sector) {
  FatImg im(360);
  im.entry(im.rootOff(), 0, "DIR        ", 0x10, 30);                                      // 16 entries per sector: the folder has two
  im.chain({30, 31});
  for (int i = 0; i < 16; i++) { char n[12]; snprintf(n, sizeof n, "F%02d     DAT", i); im.entry(im.clusterOff(30), i, n, 0x20, 40 + i); im.fat(40 + i, 0xFFF); }
  im.entry(im.clusterOff(31), 0, "LATE    DAT", 0x20, 60); im.chain({60, 62});             // in the folder's second sector
  im.entry(im.rootOff(), 1, "AFTER   DAT", 0x20, 70); im.chain({70, 72});                  // in the root, after the folder
  IsfRun r = isfragd(im);
  CHECK(r.screen == "C:\\DIR\\LATE.DAT  2 parts\r\nC:\\AFTER.DAT  2 parts\r\n2 of 18 files\r\n", "screen '%s'", r.screen.c_str());
}
TEST(isfragd_skips_deleted_entries_labels_and_works_with_small_card_sectors) {
  FatImg im(256, 128);                                                                     // a 32 KB card: 128-byte sectors
  im.entry(im.rootOff(), 0, "GONE    TXT", 0x20, 2); im.d[im.rootOff()] = 0xE5; im.chain({2, 4});
  im.entry(im.rootOff(), 1, "MYCARD     ", 0x08, 8); im.chain({8, 10});                         // volume label (with a chain, so reading it as a file would show)
  im.entry(im.rootOff(), 2, "REAL    TXT", 0x20, 6); im.chain({6, 7, 9});
  IsfRun r = isfragd(im);
  CHECK(r.screen == "C:\\REAL.TXT  2 parts\r\n1 of 1 files\r\n", "screen '%s'", r.screen.c_str());
}
TEST(isfragd_survives_damaged_disks) {
  FatImg im(360);
  im.entry(im.rootOff(), 0, "LOOP    DAT", 0x20, 2); im.fat(2, 3); im.fat(3, 2);              // 2 -> 3 -> 2 -> ...
  im.entry(im.rootOff(), 1, "SELF    DIR", 0x10, 10); im.chain({10});
  im.entry(im.clusterOff(10), 0, "SELF       ", 0x10, 10);                                   // a folder that contains itself
  im.entry(im.rootOff(), 2, "WILD    DAT", 0x20, 50); im.fat(50, 500); im.fat(500, 600); im.fat(600, 0xFFF);   // 500 is past the last cluster (342) but inside the FAT we read
  IsfRun r = isfragd(im);
  CHECK(r.err.empty() && r.halted, "ended: %s", r.err.c_str());
  CHECK(r.screen.find("C:\\LOOP.DAT  ") == 0 && r.screen.find("C:\\WILD.DAT  2 parts\r\n") != std::string::npos, "loop reported, chain off the disk ends: '%s'", r.screen.c_str());
  FatImg zero(360); std::fill(zero.d.begin(), zero.d.end(), 0);
  r = isfragd(zero); CHECK(r.halted && r.screen == "Not a FAT12 disk\r\n" && r.exitCode == 2, "all zero: '%s' %d", r.screen.c_str(), r.exitCode);
  FatImg cut(360); cut.d.resize(512 * 5);                                                  // FAT is there, the folder is cut off
  r = isfragd(cut); CHECK(r.halted && r.screen == "Cannot read the disk\r\n" && r.exitCode == 2, "short image: '%s' %d", r.screen.c_str(), r.exitCode);
  r = isfragd(im, "/?"); CHECK(r.halted && r.screen.find("ISFRAGD [d:]") == 0 && r.exitCode == 2, "usage: '%s'", r.screen.c_str());
  // FAT sizes past 64 KB: sectors per FAT x bytes per sector must not wrap to a small number, or the FAT read runs over the program
  // itself (a wrapped FATs x sectors per FAT is harmless: that check refuses the disk before the value is used)
  FatImg big(360); big.d[16] = 1; big.d[22] = 128; big.d[23] = 0; big.d[19] = 200; big.d[20] = 0;     // 128 x 512 = 64 KB: wraps to 0
  r = isfragd(big); CHECK(r.err.empty() && r.halted && r.screen == "Not a FAT12 disk\r\n" && r.exitCode == 2, "FAT of 64 KB: '%s' %d %s", r.screen.c_str(), r.exitCode, r.err.c_str());
  FatImg wide(360); wide.d[16] = 2; wide.d[22] = 0x00; wide.d[23] = 0x80; wide.d[19] = 200; wide.d[20] = 0;            // 2 FATs x 32768 sectors: wraps to 0
  r = isfragd(wide); CHECK(r.err.empty() && r.halted && r.screen == "Not a FAT12 disk\r\n" && r.exitCode == 2, "FATs x sectors per FAT past 64 K: '%s' %d %s", r.screen.c_str(), r.exitCode, r.err.c_str());
}
// /V: the version and nothing else, ERRORLEVEL 0 (4DIP and TSRS: above; BOOT: with its restart test; BIOSVER: below).
TEST(tools_print_their_version_with_slash_v) {
  FatImg im(360); IsfRun i = isfragd(im, "/V");
  std::string want = versionLine("ISFRAGD", "TOOLS/isfragd/ISFRAGD.ASM");
  CHECK(i.screen == want && i.exitCode == 0, "ISFRAGD /V: '%s' (want '%s')", i.screen.c_str(), want.c_str());
}
// DIP-DOS leaves the extension in the tail when a program is typed with it ("ISFRAGD.COM CHESS.RUN" -> " .COM CHESS.RUN"):
// every program that reads arguments must skip it, or it takes ".COM" for its first argument (4DIP and BOOT: with their tests).
TEST(programs_typed_with_their_extension_skip_it_in_the_tail) {
  FatImg im(360);
  im.entry(im.rootOff(), 0, "CHESS   RUN", 0x20, 2); im.chain({2, 4});
  IsfRun r = isfragd(im, ".COM CHESS.RUN");
  CHECK(r.screen == "C:\\CHESS.RUN  2 parts\r\n1 of 1 files\r\n", "ISFRAGD.COM CHESS.RUN: '%s'", r.screen.c_str());
  r = isfragd(im, ".COM");
  CHECK(r.screen == "C:\\CHESS.RUN  2 parts\r\n1 of 1 files\r\n", "ISFRAGD.COM: '%s'", r.screen.c_str());
}
TEST(isfragd_checks_only_the_named_files_with_wildcards_and_says_when_none_match) {
  FatImg im(360);
  im.entry(im.rootOff(), 0, "CHESS   RUN", 0x20, 2); im.chain({2, 4});                      // two runs
  im.entry(im.rootOff(), 1, "CHEST   RUN", 0x20, 6); im.chain({6, 7});                      // whole
  im.entry(im.rootOff(), 2, "OTHER   TXT", 0x20, 9); im.chain({9, 11});                     // two runs, not asked for
  im.entry(im.rootOff(), 3, "CHESS      ", 0x20, 13); im.chain({13, 15});                   // no extension: not CHESS.RUN
  IsfRun r = isfragd(im, " b: chess.run");
  CHECK(r.drive == 1 && r.screen == "B:\\CHESS.RUN  2 parts\r\n1 of 1 files\r\n" && r.exitCode == 1, "one name, drive B: (%d) '%s' %d", r.drive, r.screen.c_str(), r.exitCode);
  r = isfragd(im, "CHEST.RUN");   CHECK(r.screen == "No fragmented files, 1 files\r\n" && r.exitCode == 0, "whole file: '%s'", r.screen.c_str());
  r = isfragd(im, "*.RUN");       CHECK(r.screen == "C:\\CHESS.RUN  2 parts\r\n1 of 2 files\r\n", "*.RUN: '%s'", r.screen.c_str());
  r = isfragd(im, "CHES?.R*");    CHECK(r.screen == "C:\\CHESS.RUN  2 parts\r\n1 of 2 files\r\n", "CHES?.R*: '%s'", r.screen.c_str());
  r = isfragd(im, "CHESS");       CHECK(r.screen == "C:\\CHESS  2 parts\r\n1 of 1 files\r\n", "no extension means a blank one: '%s'", r.screen.c_str());
  r = isfragd(im, "NOPE.RUN");    CHECK(r.screen == "No such file\r\n" && r.exitCode == 2, "not found: '%s' %d", r.screen.c_str(), r.exitCode);
}

TEST(biosver_prints_its_version_with_slash_v) {
  auto bin = tool("biosver/BIOSVER.COM");
  sim::reset(); Cpu8086 cpu(bin); cpu.setTail(".COM /v");
  for (size_t i = 0; i < 11; i++) cpu.poke8(0xE000, (uint16_t)(0x2EF0 + i), (uint8_t)"BIOS 1.072$"[i]);
  cpu.run();
  std::string want = versionLine("BIOSVER", "TOOLS/biosver/BIOSVER.A86");
  CHECK(cpu.halted && cpu.exitCode == 0 && cpu.screen == want, "BIOSVER.COM /v: '%s' (want '%s'), ERRORLEVEL %d", cpu.screen.c_str(), want.c_str(), cpu.exitCode);
}
// ── BIOSVER.COM: the BIOS version as ERRORLEVEL ──
static int biosver(const std::string &rom, std::string *screen = nullptr) {
  auto bin = tool("biosver/BIOSVER.COM"); if (bin.empty()) return -1;
  sim::reset(); Cpu8086 cpu(bin);
  for (size_t i = 0; i < rom.size(); i++) cpu.poke8(0xE000, (uint16_t)(0x2EF0 + i), (uint8_t)rom[i]);
  cpu.run();
  if (screen) *screen = cpu.screen;
  return cpu.halted && cpu.error.empty() ? cpu.exitCode : -2;
}
TEST(biosver_reports_known_versions_and_an_error_for_others) {
  CHECK(biosver("BIOS 1.052$") == 52 && biosver("BIOS 1.056$") == 56 && biosver("BIOS 1.072$") == 72, "the old versions, 1.072: %d", biosver("BIOS 1.072$"));
  CHECK(biosver("BIOS 1.130$") == 130 && biosver("BIOS 1.133$") == 133, "the new versions");
  CHECK(biosver("1.5 V, 1.07x$ 1.1$ 11.072$") == 72, "text that only looks like a version is passed over");
  CHECK(biosver("BIOS 1.090$") == 254, "a version nobody listed: got %d", biosver("BIOS 1.090$"));
  CHECK(biosver("BIOS 1.308$") == 254 && biosver("BIOS 1.255$") == 254, "never cut to 8 bits (308 = 52): got %d", biosver("BIOS 1.308$"));
  CHECK(biosver("no version") == 255, "not found: got %d", biosver("no version"));
}
TEST(biosver_prints_the_version) {
  std::string out;
  CHECK(biosver("1.5 V BIOS 1.072$", &out) == 72 && out == "BIOS 1.072\r\n", "1.072: '%s'", out.c_str());
  CHECK(biosver("BIOS 1.090$", &out) == 254 && out == "BIOS 1.090\r\n", "an unknown version is printed too: '%s'", out.c_str());
  CHECK(biosver("no version", &out) == 255 && out == "BIOS version not found\r\n", "not found: '%s'", out.c_str());
}

// A readme that gives its program's size ("644 bytes, not resident") must give the real one: a rebuild changes it and nothing else
// would notice (TSRS.TXT said 526 bytes for a 644-byte file).
TEST(tool_readmes_state_the_real_file_size) {
  int checked = 0;
  for (const char *rel : {"biosver/BIOSVER", "isfragd/ISFRAGD", "4dip/4DIP", "tsrs/TSRS", "boot/BOOT"}) {
    auto b = tool((std::string(rel) + ".TXT").c_str()); std::string txt(b.begin(), b.end());
    size_t at = txt.find(" bytes, not resident");
    if (at == std::string::npos) continue;                          // this readme gives no size
    size_t st = at; while (st > 0 && (isdigit((unsigned char)txt[st - 1]) || txt[st - 1] == ',')) st--;
    std::string num; for (size_t i = st; i < at; i++) if (txt[i] != ',') num += txt[i];
    size_t real = tool((std::string(rel) + ".COM").c_str()).size();
    CHECK(!num.empty() && (size_t)atol(num.c_str()) == real, "%s.TXT says %s bytes, %s.COM has %zu", rel, num.c_str(), rel, real);
    checked++;
  }
  CHECK(checked >= 2, "only %d readmes give a size", checked);
}
// Each readme quotes its program's /V line: the number there must be the source's VERSION, or a bump leaves it behind.
TEST(tool_readmes_quote_the_version_in_the_source) {
  const struct { const char *txt, *src; } progs[] = {
    {"biosver/BIOSVER", "biosver/BIOSVER.A86"}, {"isfragd/ISFRAGD", "isfragd/ISFRAGD.ASM"}, {"4dip/4DIP", "4dip/4DIP.ASM"},
    {"tsrs/TSRS", "tsrs/TSRS.ASM"}, {"boot/BOOT", "boot/BOOT.ASM"}};
  for (auto &p : progs) {
    std::string name = strrchr(p.txt, '/') + 1, src = std::string("TOOLS/") + p.src;
    std::string want = versionLine(name, src).substr(0, versionLine(name, src).size() - 2);   // the /V line, without CR LF
    auto b = tool((std::string(p.txt) + ".TXT").c_str()); std::string txt(b.begin(), b.end());
    CHECK(!sourceVersion(src).empty() && txt.find(want) != std::string::npos, "%s.TXT does not say '%s'", p.txt, want.c_str());
  }
}
