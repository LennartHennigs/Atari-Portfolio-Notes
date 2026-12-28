# TODO

Open items for the wiki (`wiki/Home.md`, a separate git repo, ignored here via `.git/info/exclude`)
and this repository. Cross-check of 2026-12-19 against the esp-pofo project and pofowiki.
Nothing is verified on a real Portfolio unless it says so.
`[x]` = in `wiki/Home.md`, committed but **not pushed yet**.

## Needs an answer from you

- [ ] Overclock line: "6.6,144M" is garbled. +33 % of 4.9152 MHz is 6.5536 MHz. Check the real crystal value.
- [ ] Which assembler were the Portfolio add-ons written with? Name it under "Programming Tools" (only A86 is listed).
- [x] `UPDT104` vs `UPDT107`: disassembly shows 107 is 104 plus the INT 24h and INT 13h patches; both patch only BIOS < 1.090. `UPDT107` fits all older BIOS. What each patch fixes is not analysed.

## Wiki: errors fixed

- [x] BIOS tables: 1.133 noted as unassigned to any model; "Known Bugs" now names `UPDT104`/`UPDT107` instead of version numbers. Which BIOS needs which is still unknown (see above).
- [x] Intro date set to 09/22. But the intro text says "late 2022"; with 09/22 that is a stretch. Is it 09/22, 03/23, or 12/22?
- [x] `Home.md` markdownlint: headings demoted (one H1), code-fence languages, `WiP` lines, split links. MD013 (line length) disabled in `wiki/.markdownlint.json`; lint is clean.
- [x] `AUTOEXEC.BAT` ran `UPDATE`/`PORTDIV` on every BIOS (1.130 must not); now uses `BIOSVER.COM` and the real file name `UPDT107`.
- [x] "Contents on the SD Card" -> Power Basic Card.
- [x] Typos: Ctrl, Transferring, FDISK sentence, stray bullet, "as mentioned above", "an Intel", "a Memory full", "information is", "applications such", "brick the size of", "files are", "(Kindle)", 1.052 comment.
- [x] "only two data lines" -> 4-wire bit-serial link.
- [x] Pi steps: `wiringpi=2.50` is the newest package in the Raspberry Pi archive; newer OS releases have none; WiringPi 3.x at `WiringPi/WiringPi` (untested with `rpfolio`).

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
- [ ] `LennartHennigs/transfolio` fork: timestamp 20 years off (`tm_year + 1900 - 2000`) and seconds not halved. Source: send side `src/transfolio.c:561`, receive side line 760 uses base 1980. Likely fix: `- 1980` and `tm_sec / 2`. The bug is confirmed on a real Portfolio.

## Check of the 20+ suggested changes (2026-12-19)

Items 1-18, 21-23 of the list are applied or tracked above; 19 and 20 were dropped by decision.
Still open from that check:

- [ ] Overclock line "6.6,144M" is still in `Home.md` (item 5, needs your answer).
- [ ] `FN+O` shortcut in `Home.md`: never checked against a source.
- [ ] HPC-004-512 video (`youtube.com/watch?v=e7jp3VnlqmM`) not watched; the 512 KB facts rest on pofowiki alone.
- [ ] Both repos are committed, not pushed. Rename the wiki branch `master` -> `main` first. The wiki push goes live at once.

## TOOLS

- [ ] **4DIP: edit inside the line** (added 2026-12-27): Left / Right (and Home / End / Del) at the prompt, insert mode only. Needs a cursor apart from the length (BX is both today), shifting the rest of the line on typing / Backspace and printing it again, then stepping back with 08h; Tab, history and Enter put the cursor at the end. Estimate ~150-250 B more, all resident (~1.8 KB). Limit: 08h does not go up a screen row on a wrapped line (INT 10h cursor positioning, ~60 B more). Check first that the Portfolio sends scan codes 4Bh / 4Dh for Left / Right.
- [ ] Not run on a real Portfolio: BOOT, 4DIP, TSRS, ISFRAGD and BIOSVER are tested in the host 8086 emulator (`make -C test`) and on ROM 1.072 in Portfoliator (`lab/`) only.
