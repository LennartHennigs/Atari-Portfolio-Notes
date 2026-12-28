; TSRS.COM - list the programs that stay in memory (TSRs) and the memory each one uses.
;
; Then the total and the free memory (what is free when TSRS has ended).
;
;   TSRS
;
; Walks the DOS memory chain (INT 21h AH=52h: first block; a 16-byte header per block: 'M' or 'Z' = last, owner, paragraphs). A block
; that belongs to itself holds a program; all blocks with that owner are its memory, headers included. Not listed: COMMAND.COM (its
; own parent) and TSRS. The name comes from the end of the program's environment, as in DOS 3 (the DIP-DOS of ROM 1.072 does it too).
; A program that gave its environment back: from its block header, offset 8, where DOS 4 keeps it (ESPPRN and 4DIP write it there).
; ERRORLEVEL: 0 ok, 1 = the memory chain is damaged.
;
; Assemble: TOOLS/tsrs/build.sh (nasm). Tested in the host 8086 emulator (make -C test) and in Portfoliator with ROM 1.072.
; Not run on a real Portfolio.

%define VERSION '1.0'         ; this program's version: bump it with every change (shown by /V)
        cpu     8086
        org     100h

HDR     equ     10h             ; a block's contents start here, seen from its header
NAMEW   equ     13              ; width of the name column

start:
        cld
        call    tail_start              ; /V: the version and end (tail.inc)
        mov     ah, 52h
        int     21h
        mov     ax, [es:bx-2]
        mov     [first], ax
        mov     es, ax
block:  call    check
        mov     bx, cs
        mov     dx, [es:1]              ; the owner; 0 = free
        or      dx, dx
        jz      isfree
        cmp     dx, bx                  ; TSRS: free again when it ends
        jne     notfree
isfree: mov     ax, [es:3]
        inc     ax
        add     [free], ax
        jmp     short next
notfree:
        mov     ax, es
        inc     ax
        cmp     ax, dx                  ; owner = the block itself: a program
        jne     next
        cmp     ax, [es:HDR+16h]        ; its own parent: COMMAND.COM
        je      next
        push    es
        mov     [prog], ax
        call    name
        call    size
        add     [total], ax
        call    number
        pop     es
next:   call    advance
        jnc     block

        mov     bx, m_used
        mov     ax, [total]
        call    line
        mov     bx, m_free
        mov     ax, [free]
        call    line
        xor     al, al
quit:   mov     ah, 4Ch
        int     21h

; line: our text at BX, then AX paragraphs as bytes.
line:   push    ax
        push    ds
        pop     es
        call    print
        pop     ax
        jmp     number

; check: ES must be a block header; else leave with ERRORLEVEL 1.
check:  mov     al, [es:0]
        cmp     al, 'M'
        je      ck_ret
        cmp     al, 'Z'
        je      ck_ret
damaged:
        mov     dx, m_damaged
        mov     ah, 9
        int     21h
        mov     al, 1
        jmp     quit
ck_ret: ret

; advance: ES = the next block. CF = there is none.
advance:
        cmp     byte [es:0], 'Z'
        stc
        je      ck_ret
        mov     ax, es
        inc     ax
        add     ax, [es:3]
        jc      damaged                 ; past the end of memory
        mov     es, ax
        ret                             ; CF clear

; size: AX = paragraphs of all blocks of [prog], headers included. Changes ES.
size:   xor     dx, dx
        mov     es, [first]
sz:     call    check
        mov     ax, [prog]
        cmp     ax, [es:1]
        jne     sz_next
        add     dx, [es:3]
        inc     dx
sz_next:
        call    advance
        jnc     sz
        mov     ax, dx
        ret

; name: print the name of the program whose header is ES.
name:   mov     [header], es
        mov     ax, [es:HDR+2Ch]        ; the environment: only if the program still owns it
        dec     ax
        mov     es, ax
        mov     ax, [prog]
        cmp     ax, [es:1]
        jne     nm_none
        mov     bx, HDR
nm_var: cmp     byte [es:bx], 0         ; over the variables: each ends with 0, the list with one more
        je      nm_end
nm_skip:
        inc     bx
        js      nm_none                 ; 32 KB and no end: not an environment
        cmp     byte [es:bx-1], 0
        jne     nm_skip
        jmp     nm_var
nm_end: inc     bx
        cmp     byte [es:bx], 0         ; no variables at all: two zeros
        jne     nm_cnt
        inc     bx
nm_cnt: cmp     word [es:bx], 1         ; one string follows: the program's path
        jne     nm_none
        inc     bx
        inc     bx
nm_part:
        mov     dx, bx                  ; the part after the last \ or :
nm_ch:  mov     al, [es:bx]
        inc     bx
        cmp     al, '\'
        je      nm_part
        cmp     al, ':'
        je      nm_part
        or      al, al
        jnz     nm_ch
        mov     bx, dx
        jmp     print
nm_none:
        mov     es, [header]            ; no environment: the name in the block's header (DOS 4 fills it, a TSR may do it itself):
        mov     bx, 8                   ; up to 8 characters, a 0 after a shorter one. Older DOS leaves junk there: letters, digits, - and _ only
        mov     cx, bx
nm_hd:  mov     al, [es:bx]
        cmp     al, 0
        je      nm_hdok
        call    namech
        jc      nm_unknown
        inc     bx
        loop    nm_hd
nm_hdok:
        cmp     bx, 8 + 2               ; one character is junk too
        jb      nm_unknown
        mov     bx, 8
        mov     cx, bx                  ; 8 characters at most, then blanks
        call    pr
        mov     cx, NAMEW - 8
        push    ds
        pop     es
        mov     bx, m_blank
        jmp     pr
nm_unknown:
        push    ds
        pop     es
        mov     bx, m_noname

; print: the text at ES:BX up to its 0, filled with blanks to NAMEW columns; a program's name in capitals.
print:  mov     cx, NAMEW
pr:     mov     dl, [es:bx]
        inc     bx
        or      dl, dl
        jnz     pr_ch
        dec     bx                      ; stay on the 0
        mov     dl, ' '
pr_ch:  mov     ax, es                  ; our own texts stay as they are
        mov     si, ds
        cmp     ax, si
        je      pr_out
        cmp     dl, 'a'
        jb      pr_out
        cmp     dl, 'z'
        ja      pr_out
        sub     dl, 20h
pr_out: mov     ah, 2
        int     21h
        loop    pr
        ret

; namech: CF = AL is not a letter, a digit, '-' or '_'. Changes AL.
namech: cmp     al, '-'
        je      nc_ok
        cmp     al, '_'
        je      nc_ok
        cmp     al, '0'
        jb      nc_ret                  ; CF set
        cmp     al, '9'
        jbe     nc_ok
        or      al, 20h
        cmp     al, 'a'
        jb      nc_ret
        cmp     al, 'z' + 1
        cmc
        ret
nc_ok:  clc
nc_ret: ret

; number: AX paragraphs as bytes, right-aligned, and the end of the line.
number: mov     dx, ax                  ; DX:AX = AX * 16
        mov     cl, 12
        shr     dx, cl
        mov     cl, 4
        shl     ax, cl
        mov     bx, 10
        mov     di, m_num + 6
nu:     mov     si, ax
        mov     ax, dx
        xor     dx, dx
        div     bx
        xchg    ax, si                  ; SI = the high quotient
        div     bx
        add     dl, '0'
        mov     [di], dl
        dec     di
        mov     dx, si
        mov     cx, ax
        or      cx, dx
        jnz     nu
nu_pad: cmp     di, m_num
        jb      nu_out
        mov     byte [di], ' '
        dec     di
        jmp     nu_pad
nu_out: mov     dx, m_num
        mov     ah, 9
        int     21h
        ret

%include "../tail.inc"
msg_version     db 'TSRS ', VERSION, '$'
m_noname        db '(no name)'
m_blank         db 0
m_used          db 'Total used', 0
m_free          db 'Free', 0
m_num           db '        bytes', 13, 10, '$'
m_damaged       db 'Memory chain damaged.', 13, 10, '$'
total   dw      0
free    dw      0
first   equ     $                       ; behind the program: nothing to load
prog    equ     $ + 2
header  equ     $ + 4
