# CLAUDE.md — Atari Portfolio Notes

Files for setting up an Atari Portfolio (`CONFIG.SYS`, `AUTOEXEC.BAT`, Atari's `UPDATES/`), small DOS programs for it (`TOOLS/`), and
a lab that runs them on the real Portfolio ROM in an emulator (`lab/`). The notes themselves are in the wiki (`wiki/`, a separate git
repo, ignored here). The Portfolio WiFi Bridge (esp-pofo, `~/Documents/Arduino/portfolio`) is a separate project; its own Portfolio
programs (TERMINL, ESPDISK, MOUNT, ...) stay there. These tools came from it in 12/2026 with their tests.

## Where things are

| Path | What |
|---|---|
| `TOOLS/<name>/` | one folder per program: source, the built `.COM` (tracked), readme `<NAME>.TXT`, `build.sh` (`--check`: the `.COM` equals a fresh build) |
| `TOOLS/boot/` | `BOOT.COM`: warm restart (as Ctrl-Alt-Del), `BOOT /C` cold (`C:` is formatted); writes DOS's disk buffers out first |
| `TOOLS/4dip/` | `4DIP.COM`, resident: command history (Up / Down), aliases from a file, Tab completion of file names at the DOS prompt (INT 21h AH=0Ah hook) |
| `TOOLS/tsrs/` | `TSRS.COM`: the resident programs, their memory, the free memory (walks DOS's memory chain) |
| `TOOLS/isfragd/` | `ISFRAGD.COM`: files stored in more than one piece (a `.RUN` file needs consecutive clusters); ERRORLEVEL 0 / 1 / 2 |
| `TOOLS/biosver/` | `BIOSVER.COM` (A86): prints the BIOS version, ERRORLEVEL = the version (72 = 1.072; 254 unknown, 255 not found), for `AUTOEXEC.BAT` |
| `TOOLS/tail.inc`, `nasm-com.sh`, `a86-build.sh` | where the arguments start and `/V` (shared include; the bridge repo has the same file: keep them alike); the NASM and A86 build steps |
| `test/` | host tests: the real `.COM` files in an 8086 emulator (`cpu8086.h`, `sim.h`/`sim.cpp`, taken from the bridge repo), `tests_tools.cpp`, reverse tests in `mutate.py` |
| `lab/` | `setup-lab.sh` (Portfoliator at the pinned commit, its MCP server, the ROMs from `roms/`), `make-card.sh` (`lab/build/tools.rom` card and `tools.img` disk with every tool, the readmes in `\TXT`, `lab/boot/`), `rig.mjs` (scripts: boot, keys, screen), `mcp/boot-plugin.mjs` |
| `UPDATES/` | Atari's programs (not ours, not under the MIT licence) |

## Commands

```bash
make -C test                  # host tests (~1 s after the build)
make -C test sync             # every .COM equals what its source assembles to (nasm; BIOSVER: A86 under DOSBox-X, A86_DIR)
make -C test mutate           # reverse tests: every entry must say "caught" (~1 min; one part: cd test && python3 -I mutate.py 4DIP)
TOOLS/<name>/build.sh         # rebuild one program
lab/setup-lab.sh              # the lab, once (ROM files in roms/, gitignored; PORTFOLIATOR_REPO may be a local clone)
lab/make-card.sh              # lab/build/tools.rom + tools.img
claude mcp add pofo-lab -e POFO_MCP_PLUGIN="$PWD/lab/mcp/boot-plugin.mjs" -- node "$PWD/lab/portfoliator/tools/mcp/server.mjs"
```

The MCP tools (`pofo_boot`, `pofo_type`, `pofo_screen`, ...) appear in a new session; `pofo_boot` with `card` = `lab/build/tools.rom`
runs the card's `AUTOEXEC.BAT` (BIOSVER, 4DIP with `ALIASES.TXT`).

## Rules

- **Test first, then prove the test**: write the test, see it fail, then the code; add an entry to `test/mutate.py` with the bug the
  test must catch and run it ("caught"; "SURVIVED" = the test is too weak, "STALE" = the entry needs the new text).
- Every program has a readme `<NAME>.TXT`: what it does, how to call it, limits, what it was tested on. Plain ASCII, lines of at most
  72 characters, last line `MM/YYYY - L. Hennigs` after a blank line. Update it with the program.
- Version: `%define VERSION '1.0'` at the top (A86: in `msg_version`, marked `; VERSION`). Bump it with every change to the program and
  the `1.0` in its readme's `/V` line; `NAME /V` prints `NAME 1.0 - L. Hennigs` (tests check both).
- Arguments: `call tail_start` (`../tail.inc`), never a bare `mov si, 81h`: DIP-DOS passes `ISFRAGD.COM X` as the tail ` .COM X`.
- An interrupt hook gives back every register the original call keeps; a resident program frees its environment and writes its name
  into its memory block header (offset 8) so that TSRS can name it.
- After a rebuild that changes a size, update the readme (`tool_readmes_state_the_real_file_size`).
- Everything is tested in the host emulator and on ROM 1.072 in Portfoliator, not on a real Portfolio: say which one a result is from.
- Never commit ROM files, Portfoliator, `lab/build/` or anything from `UPDATES/` changed by us.
