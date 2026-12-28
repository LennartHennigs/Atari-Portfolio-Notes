# Atari Portfolio Notes

Files for setting up an Atari Portfolio: default `CONFIG.SYS` and `AUTOEXEC.BAT`, Atari's update programs and `PORTDIV.COM` (`UPDATES/`), and small DOS programs for the Portfolio (`TOOLS/`, each with its source and a readme):

| Program | What it does |
|---|---|
| `BIOSVER.COM` | Prints the BIOS version and sets ERRORLEVEL to it, so `AUTOEXEC.BAT` can tell old BIOS from new |
| `4DIP.COM` | Command history (Up / Down), aliases and Tab completion of file names at the DOS prompt, like 4DOS (resident) |
| `TSRS.COM` | Lists the resident programs, the memory each one uses and the free memory |
| `ISFRAGD.COM` | Lists the files stored in more than one piece (a `.RUN` file must be in one) |
| `BOOT.COM` | Restarts the Portfolio: warm like Ctrl-Alt-Del, `BOOT /C` cold |

`NAME /V` prints each program's version. They are tested in an 8086 emulator (`make -C test`) and on the real ROM 1.072 in the [Portfoliator](https://github.com/delysio/portfoliator) emulator (`lab/`), not on a real Portfolio.


The notes, links and how-tos are in the [wiki](https://github.com/LennartHennigs/Atari-Portfolio-Notes/wiki).

## License

MIT for the files written here (`TOOLS/`, `CONFIG.SYS`, `AUTOEXEC.BAT`, the READMEs); the programs in `UPDATES/` are Atari's and not covered. See [LICENSE](LICENSE).
