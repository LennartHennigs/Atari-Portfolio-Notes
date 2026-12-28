; 4DIP.COM - a small resident command stack and command aliases for the DOS prompt.
;
;   4DIP [aliasfile]     install; run again: remove it (the INT 21h vector back, its memory freed: history and aliases are gone)
;
; Hooks INT 21h AH=0Ah (buffered line input: COMMAND.COM and every program that asks DOS for a line) and reads the keys
; itself with INT 16h. Keys: Tab / Shift-Tab complete the last word to a file name (4DOS style), Up / Down walk the last 10 lines (up to 31 characters each, 10 x 32 bytes; a ring: Up past the oldest line shows the newest, Down on the empty line shows the oldest), Backspace, Esc (clears
; the line), Enter. There is no cursor movement inside the line. Ctrl-C and other control keys are ignored.
;
; Aliases: the file named on the command line is read once at install (up to ALIAS_MAX bytes) and stays in memory as it is:
;     dd dir a:\r\n
;     ll dir /w\r\n
; one "name replacement" per line (CR LF; a 1Ah or 0 ends the table). The first word of the entered line, if it equals a
; name (case does not matter, 1-8 characters), is replaced; the rest of the line is kept. The history keeps what was typed.
; Aliases apply to every program that reads a line through INT 21h AH=0Ah, not only to COMMAND.COM. Input redirected from a file
; (PROGRAM < FILE) is left to DOS.
;
; Assemble: TOOLS/4dip/build.sh (nasm). Tried by hand in Portfoliator with the real ROM 1.072 (alias, alias + arguments, Up / Down
; order, Backspace, Esc) and in the host 8086 emulator (make -C test). Not run on a real Portfolio.

%define VERSION '1.0'         ; this program's version: bump it with every change (shown by /V)
        cpu     8086
        org     100h

SLOT_SHIFT      equ     5               ; a history slot is 32 bytes: up to 31 characters and CR
SLOTS           equ     10
ALIAS_MAX       equ     512
PAT_MAX         equ     72              ; Tab: the search pattern (the word, '*' and maybe ".*", a 0)

        jmp     install

; ── the resident part ────────────────────────────────────────────────────────
int21:
        jmp     short i21
        db      '4D'                    ; signature: an installed copy is recognised by it
i21:
        cmp     ah, 0Ah
        je      ours
chain:  jmp     far [cs:old21]
to_dos: pop     bx
        pop     dx
        pop     ax
        jmp     chain
ours:
        push    ax
        push    dx
        push    bx
        mov     bx, dx
        cmp     byte [bx], 2            ; a buffer that holds no character: DOS does it
        jb      to_dos
        push    dx
        xor     bx, bx                  ; input from a file (DEBUG < SCRIPT.TXT): DOS reads it
        mov     ax, 4400h
        int     21h
        mov     al, dl
        pop     dx
        jc      to_dos
        and     al, 81h                 ; a device, and the keyboard (ROM 1.072: 80D3h; a file: 0040h)
        cmp     al, 81h
        jne     to_dos
        push    cx
        push    si
        push    di
        push    bp
        push    ds
        push    es
        mov     ax, ds
        mov     es, ax                  ; ES:DI = the caller's buffer: max, count, text
        push    cs
        pop     ds                      ; DS = our data
        mov     di, dx
        xor     bx, bx                  ; BX = characters typed so far
        mov     byte [pos], 0
        mov     byte [tab_on], 0

key:    xor     ah, ah
        int     16h                     ; AL ascii, AH scan code
        mov     byte [tab_dir], 1
        cmp     al, 9
        je      tab                     ; Tab: the next file name
        mov     byte [tab_dir], -1
        cmp     ax, 0F00h
        je      tab                     ; Shift-Tab: the one before
        mov     byte [tab_on], 0        ; any other key ends a Tab cycle
        cmp     al, 0Dh
        je      enter
        cmp     al, 8
        je      bs
        cmp     al, 1Bh
        je      esc
        or      al, al
        jz      ext
        cmp     al, 0E0h
        je      ext
        cmp     al, 20h
        jb      key
        call    append
        jmp     key

ext:    cmp     ah, 48h
        je      up
        cmp     ah, 50h
        je      down
        jmp     key

bs:     or      bx, bx
        jz      key
        call    back1
        jmp     key
esc:    call    erase
        jmp     key

up:     cmp     byte [count], 0
        je      key
        mov     al, [pos]
        inc     al
        cmp     al, [count]
        jbe     .u
        mov     al, 1                   ; past the oldest line: round to the newest
.u:     mov     [pos], al
load:   call    erase                   ; show the line "pos" back
        mov     al, [head]
        sub     al, [pos]
        jae     .sl
        add     al, SLOTS               ; wrapped below slot 0
.sl:    call    slot_addr
        mov     si, ax
.l:     lodsb
        cmp     al, 0Dh
        je      key
        call    append
        jmp     .l

down:   mov     al, [pos]
        or      al, al
        jnz     .d
        mov     al, [count]             ; on the empty line: round to the oldest
        or      al, al
        jz      key
        jmp     .s
.d:     dec     al
.s:     mov     [pos], al
        jnz     load
        call    erase
        jmp     key

; ── Tab, like 4DOS: the last word -> a file name (find first / next), again = the next, Shift-Tab = the one before, round ──
; The pattern is the word plus '*' (plus ".*" without a dot in its name part); what is typed up to the last '\' or ':' stays,
; the name after it is replaced. A folder gets no '\' (unlike 4DOS): DIP-DOS refuses CD NAME\ ("Invalid Directory", ROM 1.072).
; "." and ".." are skipped. Our own DTA; the caller's is given back.
tab:    cmp     byte [tab_on], 0
        jne     .step
        mov     bp, bx                  ; a new cycle: the word is everything after the last space (BP = index in the line)
.wb:    or      bp, bp
        jz      .wd
        cmp     byte [es:bp+di+1], ' '
        je      .wd
        dec     bp
        jmp     .wb
.wd:    mov     ax, bx
        sub     ax, bp
        cmp     ax, PAT_MAX - 4
        ja      .done                   ; longer than our pattern buffer: the key is ignored
        mov     [tab_ns], bp
        mov     byte [tab_dot], 0
        mov     si, pat                 ; SI = where the pattern goes
.cp:    cmp     bp, bx
        jae     .cpd
        mov     al, [es:bp+di+2]
        inc     bp
        mov     [si], al
        inc     si
        cmp     al, '.'
        jne     .nd
        mov     byte [tab_dot], 1
.nd:    cmp     al, '\'
        je      .ns
        cmp     al, ':'
        jne     .cp
.ns:    mov     [tab_ns], bp            ; the name starts after the last '\' or ':'
        mov     byte [tab_dot], 0
        jmp     .cp
.cpd:   mov     byte [si], '*'
        inc     si
        cmp     byte [tab_dot], 0
        jne     .z
        mov     word [si], '.*'
        add     si, 2
.z:     mov     byte [si], 0
        mov     byte [tab_on], 1
        xor     ax, ax                  ; Tab: the first match; Shift-Tab: the last
        cmp     byte [tab_dir], 1
        je      .n0
        dec     ax
.n0:    mov     [tab_n], ax
        jmp     .find
.step:  mov     al, [tab_dir]
        cbw
        add     [tab_n], ax
.find:  push    bx                      ; the caller's DTA, then ours
        push    es
        mov     ah, 2Fh
        int     21h
        mov     [old_dta], bx
        mov     [old_dta+2], es
        pop     es
        pop     bx
        mov     dx, dta
        mov     ah, 1Ah
        int     21h
        xor     bp, bp                  ; BP = how many names match
        call    f_first
.cnt:   jc      .counted
        inc     bp
        call    f_next
        jmp     .cnt
.counted:
        or      bp, bp
        jz      .restore                ; no match: the line stays
        mov     ax, [tab_n]             ; round: one step past either end at most
        or      ax, ax
        jns     .pos
        add     ax, bp
.pos:   cmp     ax, bp
        jb      .in
        sub     ax, bp
.in:    mov     [tab_n], ax
        mov     si, ax
        call    f_first
.walk:  or      si, si
        jz      .got
        dec     si
        call    f_next
        jmp     .walk
.got:   cmp     bx, [tab_ns]            ; the old name off the line, the new one on
        jbe     .put
        call    back1
        jmp     .got
.put:   mov     si, dta + 1Eh
.pl:    lodsb
        or      al, al
        jz      .restore
        call    append
        jmp     .pl
.restore:
        push    ds
        lds     dx, [old_dta]
        mov     ah, 1Ah
        int     21h
        pop     ds
.done:  jmp     key

; find first / next for the Tab pattern (files and folders); CF = no more. "." and ".." are skipped.
f_first:
        mov     dx, pat
        mov     cx, 10h
        mov     ah, 4Eh
        int     21h
        jmp     short f_chk
f_next: mov     ah, 4Fh
        int     21h
f_chk:  jc      f_ret
        cmp     byte [dta + 1Eh], '.'
        je      f_next
        clc
f_ret:  ret

; ── Enter: end the line, remember it, expand an alias ───────────────────────
enter:  mov     byte [es:di+bx+2], 0Dh
        mov     [es:di+1], bl
        or      bx, bx
        jz      alias_done
        cmp     bx, 31
        ja      alias                   ; too long for a slot: run it, do not keep it
        mov     al, [head]
        call    slot_addr
        mov     si, ax                  ; the slot
.cp:    mov     al, [es:di+bx+2]        ; the line and its CR, last byte first
        mov     [si+bx], al
        dec     bx
        jns     .cp
        mov     al, [head]
        inc     al
        cmp     al, SLOTS
        jb      .hd
        xor     al, al
.hd:    mov     [head], al
        cmp     byte [count], SLOTS
        jae     alias
        inc     byte [count]

alias:                                  ; the first word -> CX characters (1-8)
        lea     si, [di+2]
        xor     cx, cx
.w:     mov     al, [es:si]
        cmp     al, 20h
        je      .wd
        cmp     al, 0Dh
        je      .wd
        inc     si
        inc     cx
        jmp     .w
.wd:    jcxz    .none
        cmp     cx, 8
        jbe     .ok
.none:  jmp     alias_done
.ok:
        mov     si, aliases
.nl:    mov     al, [si]                ; the next table line
        or      al, al
        jz      alias_done
        cmp     al, 1Ah
        je      alias_done
        cmp     al, 20h
        ja      .cmp
        inc     si                      ; CR, LF, space between lines
        jmp     .nl
.cmp:   xor     bx, bx
.cm:    cmp     bx, cx
        je      .eq
        mov     al, [si+bx]
        mov     ah, [es:di+bx+2]
        or      al, 20h
        or      ah, 20h
        cmp     al, ah
        jne     .next
        inc     bx
        jmp     .cm
.eq:    cmp     byte [si+bx], 20h       ; the name in the table ends here
        je      found
.next:  lodsb
        or      al, al
        jz      alias_done
        cmp     al, 1Ah
        je      alias_done
        cmp     al, 0Ah
        jne     .next
        jmp     .nl

found:  add     si, bx
.sp:    inc     si                      ; SI = the replacement
        cmp     byte [si], 20h
        je      .sp
        mov     bx, si
.rl:    mov     al, [bx]                ; its length -> DX
        cmp     al, 20h
        jb      .rd
        inc     bx
        jmp     .rl
.rd:    mov     dx, bx
        sub     dx, si
        xor     ax, ax
        mov     al, [es:di+1]
        sub     ax, cx
        mov     bp, ax                  ; BP = the rest of the line after the word
        add     ax, dx                  ; AX = the new length
        mov     bl, [es:di]
        xor     bh, bh
        dec     bx
        cmp     ax, bx
        ja      alias_done              ; does not fit: run the line as typed
        push    ax
        push    si
        lea     si, [di+2]              ; move the rest of the line to make or close the gap
        add     si, cx
        lea     bx, [di+2]
        add     bx, dx
        mov     cx, bp
        push    es
        pop     ds
        push    di
        mov     di, bx
        cmp     di, si
        ja      .back
        cld
        rep     movsb
        jmp     .moved
.back:  add     si, cx
        dec     si
        add     di, cx
        dec     di
        std
        rep     movsb
        cld
.moved: pop     di
        push    cs
        pop     ds
        pop     si                      ; the replacement goes in front of it
        pop     ax
        push    di
        add     di, 2
        mov     cx, dx
        rep     movsb
        pop     di
        mov     [es:di+1], al
        mov     bx, ax
        mov     byte [es:di+bx+2], 0Dh

alias_done:
        mov     al, 0Dh
        call    putc
        pop     es
        pop     ds
        pop     bp
        pop     di
        pop     si
        pop     cx
        pop     bx
        pop     dx
        pop     ax
        iret

; ── history slot AL -> its address in AX. Changes CL ──
slot_addr:
        xor     ah, ah
        mov     cl, SLOT_SHIFT
        shl     ax, cl
        add     ax, ring
        ret

; ── screen ───────────────────────────────────────────────────────────────────
append: mov     dl, [es:di]             ; AL -> end of the line (and on screen) if there is room
        dec     dl
        cmp     bl, dl
        jae     pc_ret
        mov     [es:di+bx+2], al
        inc     bx
putc:   mov     dl, al
        mov     ah, 2
        int     21h
pc_ret: ret
back1:  dec     bx                      ; one character off the line and the screen
        mov     al, 8
        call    putc
        mov     al, 20h
        call    putc
        mov     al, 8
        jmp     putc
erase:  or      bx, bx
        jz      .d
        call    back1
        jmp     erase
.d:     ret

; ── data ─────────────────────────────────────────────────────────────────────
old21   dd      0
head    db      0                       ; the slot the next line goes to
count   db      0                       ; lines kept, up to SLOTS
pos     db      0                       ; 0: the line being typed, n: n lines back
tab_on  db      0                       ; 1: the last key was Tab / Shift-Tab (the next one steps on)
tab_dir db      0                       ; +1 Tab, -1 Shift-Tab
tab_dot db      0                       ; the name part of the word has a '.'
tab_ns  dw      0                       ; where the name starts in the line (after the last '\' or ':' of the word)
tab_n   dw      0                       ; the match shown
old_dta dd      0                       ; the caller's DTA while we search
dta     times   43 db 0                 ; ours: attribute at 15h, name at 1Eh
pat     times   PAT_MAX db 0

; ── the history ring (SLOTS x 32 bytes); the install code runs from here and is overwritten by it later ──────────────────
ring:
install:
        call    tail_start              ; /V: the version and end, also while installed (tail.inc)
        mov     ax, 3521h
        int     21h
        cmp     word [es:bx+2], '4D'
        je      .remove                 ; the INT 21h vector points at an installed copy: this run removes it
        mov     [old21], bx
        mov     [old21+2], es
        mov     di, aliases             ; an empty table: a 0 byte
        cmp     byte [si], 0Dh          ; SI: the file name, from tail_start above (INT 21h AH=35h keeps it)
        je      .go
        mov     dx, si
.t:     lodsb
        cmp     al, 20h
        je      .e
        cmp     al, 0Dh
        jne     .t
.e:     mov     byte [si-1], 0
        mov     ax, 3D00h
        int     21h
        jc      .nofile
        mov     bx, ax
        mov     ah, 3Fh
        mov     cx, ALIAS_MAX
        mov     dx, aliases
        int     21h
        jc      .nofile
        mov     di, aliases
        add     di, ax
        mov     ah, 3Eh
        int     21h
.go:    mov     byte [di], 0
        inc     di
        mov     dx, int21
        mov     ax, 2521h
        int     21h
        mov     es, [2Ch]               ; the environment is not needed
        mov     ah, 49h
        int     21h
        mov     dx, di                  ; the end
        mov     ax, ds                  ; our name into the memory block's header, where DOS 4 keeps it (TSRS shows it)
        dec     ax
        mov     es, ax
        mov     di, 8
        mov     si, m_removed
        mov     cx, 4                   ; "4DIP"
        cld
        rep     movsb
        mov     [es:di], ch
        push    dx
        mov     dx, m_installed
        mov     ah, 9
        int     21h
        pop     dx
        int     27h
.remove:                                ; the old vector back, the resident copy's memory freed (ES = its segment: a .COM's PSP)
        push    ds
        lds     dx, [es:old21]
        mov     ax, 2521h
        int     21h
        pop     ds
        mov     ah, 49h
        int     21h
        mov     dx, m_removed
        mov     ah, 9
        int     21h
        mov     ax, 4C00h
        int     21h
.nofile:
        mov     dx, m_nofile
.say:   mov     ah, 9
        int     21h
        mov     ax, 4C01h
        int     21h
m_removed: db   '4DIP removed.', 13, 10, '$'
m_installed: db '4DIP v', VERSION, ' installed.', 13, 10, '$'
m_nofile:  db   '4DIP: alias file not found', 13, 10, '$'
live_end:                               ; everything above runs or is read after the alias file is loaded: it must stay below `aliases`
%if live_end - ring > SLOTS*32
%error "4DIP: the install code that runs after the alias file is read reaches into the alias table"
%endif
msg_version: db '4DIP ', VERSION, '$'   ; only before the alias file is read (/V): the table may overwrite it, and tail.inc
%include "../tail.inc"
        times   (SLOTS*32 > $ - ring) * (SLOTS*32 - ($ - ring)) db 0   ; the .COM file reaches at least to the table
aliases equ     ring + SLOTS*32         ; the alias file as it was read, then a 0 byte (over the install code's tail: see live_end)
