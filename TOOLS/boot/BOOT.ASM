; BOOT.COM - restart the Portfolio from the DOS prompt.
;
;   BOOT        warm start, as Ctrl-Alt-Del: RAM and drive C: stay, the clock runs on
;   BOOT /C     cold start: the ROM's start-up path; drive C: is formatted, the RAM is lost
;   BOOT /V     the version
;
; First DOS's disk buffers are written out (INT 21h AH=0Dh), so nothing still waiting for D: or C: is lost. Then the word at
; 0040:0072 says which restart the ROM takes and the program jumps to FFFF:0000, as a PC's: ROM 1.072's start-up code
; (E000:00B6) takes 1234h for Ctrl-Alt-Del (0040:0124 = 20h, warm) and anything else for a program's restart (10h, the cold path).
; Read in Portfoliator's disassembly of ROM 1.072; tried in Portfoliator and in the host 8086 emulator (make -C test), not on a real
; Portfolio. Assemble: TOOLS/boot/build.sh (nasm).

%define VERSION '1.0'         ; this program's version: bump it with every change (shown by /V)
        cpu     8086
        org     100h

WARM    equ     1234h           ; 0040:0072 for Ctrl-Alt-Del's warm start

start:
        cld
        call    tail_start              ; /V: the version and end (tail.inc); SI = the first argument
        mov     bx, WARM
        cmp     byte [si], 13
        je      restart                 ; no argument: warm
        cmp     byte [si], '/'
        jne     usage
        mov     al, [si+1]
        or      al, 20h
        cmp     al, 'c'
        jne     usage
        cmp     byte [si+2], ' '        ; /C alone (then a blank or the CR)
        ja      usage
        xor     bx, bx                  ; cold
restart:
        mov     ah, 0Dh                 ; write DOS's disk buffers out
        int     21h
        mov     ax, 40h
        mov     ds, ax
        mov     [72h], bx
        jmp     0FFFFh:0000h
usage:
        mov     dx, msg_usage
        mov     ah, 9
        int     21h
        mov     ax, 4C01h
        int     21h

msg_usage       db      'BOOT [/C]: restart, /C = cold (C: lost)', 13, 10, '$'
msg_version     db      'BOOT ', VERSION, '$'
%include "../tail.inc"
