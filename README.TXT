ATARI PORTFOLIO NOTES

Files for setting up an Atari
Portfolio. Notes and links are in
the wiki:
https://github.com/LennartHennigs/
Atari-Portfolio-Notes/wiki

FILES
  CONFIG.SYS    FILES, BUFFERS, COUNTRY
  AUTOEXEC.BAT  runs BIOSVER, then
                UPDT107 and PORTDIV
                on old BIOS only
  UPDATES\      Atari's update programs
                (UPDT104, UPDT107) and
                PORTDIV.COM
  TOOLS\        small helper programs
                for the Portfolio

TOOLS (each in its folder, with its
readme NAME.TXT)
  BIOSVER.COM   BIOS version as
                ERRORLEVEL
  4DIP.COM      command history,
                aliases and Tab
                completion at the
                DOS prompt
  TSRS.COM      resident programs
                and free memory
  ISFRAGD.COM   files stored in more
                than one piece
  BOOT.COM      restart: warm, or
                BOOT /C cold

Copy the files to drive A: (the
memory card) with the parallel
interface.

For AUTOEXEC.BAT, put BIOSVER.COM,
UPDT107.COM and PORTDIV.COM in the
root of drive A:.

Not everything here has been tested
on a real Portfolio. See the wiki.
