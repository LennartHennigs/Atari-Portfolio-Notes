; tail.inc — where a program's arguments start, and /V (NASM, %include "../tail.inc"; included by ISFRAGD.ASM, 4DIP.ASM, TSRS.ASM and
; BOOT.ASM; the same file is in the Portfolio WiFi Bridge repository, keep the two alike). DIP-DOS on ROM 1.072 leaves the extension in the
; command tail when a program is typed with it: "ISFRAGD.COM X.RUN" -> " .COM X.RUN" at 81h (seen on the wire in Portfoliator).
; BIOSVER.A86 (A86) has its own /V.
; Needs from the includer: msg_version db 'NAME ', VERSION, '$' (printed by /V, followed by tail_author).
%ifndef TAIL_INC
%define TAIL_INC
; tail_start: SI = the first argument: past the blanks, such a ".EXT" and the blanks after it (or at the CR). An argument /V (any
; case) alone prints "NAME 1.0 - L. Hennigs" and ends the program, ERRORLEVEL 0. Changes only SI and the flags; DS = the PSP.
; The blanks come first: DOS puts one before the ".COM" as before any argument (the first try, a ".COM" right at 81h, passed the
; host tests and failed on the ROM).
tail_start:
        push    ax
        push    dx
        mov     si, 81h
        call    skip_blanks
        cmp     byte [si], '.'          ; a '.' here is the program's extension ...
        jne     .args
        cmp     byte [si+1], '\'        ; ... unless it is a path: .\ALIASES.TXT, ..\X (4DIP's file name)
        je      .args
        cmp     byte [si+1], '.'
        je      .args
.ext:   inc     si                      ; past ".COM", up to the next blank, tab or the CR (all <= 20h)
        cmp     byte [si], ' '
        ja      .ext
        call    skip_blanks
.args:  cmp     byte [si], '/'
        jne     .ret
        mov     al, [si+1]
        or      al, 20h
        cmp     al, 'v'
        jne     .ret
        cmp     byte [si+2], ' '        ; /V alone, not the start of a longer word
        ja      .ret
        mov     dx, msg_version
        mov     ah, 9
        int     21h
        mov     dx, tail_author
        mov     ah, 9
        int     21h
        mov     ax, 4C00h
        int     21h
.ret:   pop     dx
        pop     ax
        ret
tail_author     db      ' - L. Hennigs', 13, 10, '$'

; skip_blanks: SI past spaces and tabs
skip_blanks:
        cmp     byte [si], ' '
        je      .next
        cmp     byte [si], 9
        jne     .done
.next:  inc     si
        jmp     skip_blanks
.done:  ret
%endif
