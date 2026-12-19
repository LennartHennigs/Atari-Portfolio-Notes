# TODO

Open items for the wiki (`wiki/Home.md`, a separate git repo, ignored here via `.git/info/exclude`)
and this repository. Cross-check of 2026-12-19 against the esp-pofo project and pofowiki.
Nothing is verified on a real Portfolio unless it says so.
`[x]` = in `wiki/Home.md` in the working tree, **not committed or pushed yet**.

## Needs an answer from you

- [ ] Intro date: "late 2022" but signed "03/22". Probably 03/23.
- [ ] Overclock line: "6.6,144M" is garbled. +33 % of 4.9152 MHz is 6.5536 MHz. Check the real crystal value.
- [ ] Which assembler were the Portfolio add-ons written with? Name it under "Programming Tools" (only A86 is listed).
- [ ] Which BIOS needs `UPDT104.COM` and which `UPDT107.COM`? The wiki AUTOEXEC uses `UPDT107` only.

## Wiki: errors fixed

- [x] `AUTOEXEC.BAT` ran `UPDATE`/`PORTDIV` on every BIOS (1.130 must not); now uses `BIOSVER.COM` and the real file name `UPDT107`.
- [x] "Contents on the SD Card" -> Power Basic Card.
- [x] Typos: Ctrl, Transferring, FDISK sentence, stray bullet, "as mentioned above", "an Intel", "a Memory full", "information is", "applications such", "brick the size of", "files are", "(Kindle)", 1.052 comment.
- [x] "only two data lines" -> 4-wire bit-serial link.
- [x] Pi steps: `wiringpi=2.50` is the newest package in the Raspberry Pi archive; newer OS releases have none; WiringPi 3.x at `WiringPi/WiringPi` (untested with `rpfolio`).

## Wiki: open errors

- [ ] BIOS tables: 1.056 now has a row, 1.133 is still not in the model table. "Known Bugs" says update programs for "1.04, 1.072, 1.130", while the BIOS table says 1.052.
- [ ] Older parts of `Home.md` still have ~120 markdownlint warnings (blank lines around lists/headings, trailing spaces, extra H1s). Fixing them reformats the page.

## Wiki: from pofowiki

- [x] Model table: keyboard column, BIOS "1.052, 1.056 or 1.072" for HPC-004, HPC-004-512 row, HPC-011 512 KB marked unconfirmed.
- [x] RAM line and video link (`youtube.com/watch?v=e7jp3VnlqmM`, not watched).
- [ ] Keyboards HPC-007 to HPC-010 are Riebisch's "plausible" additions on pofowiki, unverified.

## Wiki: additions

- [x] Drive B:, transfer-server quirks, clock and interrupts, display, emulators, programming tools (A86, Typecast-Pofo, libPofo, BIOSVER).
- [x] Links: idealine downloads, *Undocumented Atari Portfolio* and the story book, both by x86vet.
- [x] Atari's notice (`UPDATES/UPDT107.TXT`): `UPDATE.COM` prevents the division-by-zero message and data loss; `PORTDIV.COM` is a Centennial Software Systems (1990) divide-fault handler.
- Dropped by decision: alternatives to the Pi, the voltage note.

## BIOSVER.COM (`TOOLS/`)

- [ ] Test on BIOS 1.052, 1.056, 1.130, 1.133 and on a real Portfolio. Only 1.072 in an emulator so far.
- [ ] 1.056: the AUTOEXEC runs the update there. Does it need it?

## esp-pofo repo (not here)

- [ ] `CLAUDE.md` says "DB25 female"; the wiki's Pi guide uses a male breakout and the PCB footprint is male. Confirm the connector you bought.
- [ ] `TODO.md`: ROM quirks checked only on BIOS 1.072 in the emulator (the recorded HPC-004 may be 1.052/1.056); 512 KB models untested.
- [ ] `tools/biosver/` in esp-pofo is a copy of `TOOLS/BIOSVER.*` here; keep one as the master.
- [ ] `LennartHennigs/transfolio` fork: timestamp 20 years off (`tm_year + 1900 - 2000`) and seconds not halved. Fix after a hardware `DIR` check confirms the 1980 base.

## This repo

- [ ] `README.md` links to `.../AtariPortfolio/wiki` (old repo name). Point it at `Atari-Portfolio-Notes/wiki`.
