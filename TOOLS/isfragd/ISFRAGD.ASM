; ISFRAGD.COM - list the files of a drive that are stored in more than one piece (fragmented).
;
;   ISFRAGD [d:] [name]  check every file of the drive (default: the current one), subfolders included;
;                        a name (CHESS.RUN, *.RUN, C*.R?N) only the files of that name, in any folder
;
; Prints "D:\DIR\NAME.EXT  3 parts" for each file whose clusters are not one run, then a summary. ERRORLEVEL: 0 = none fragmented,
; 1 = at least one, 2 = could not read the disk. A .RUN file (INT 21h AH=4Bh AL=80h) needs consecutive clusters: this tells which
; files do not have them (docs/portfolio-reference.md, "Technical Reference Guide"). Read only: INT 25h, nothing is written.
; FAT12 only (cards and ESPDISK images); sectors of 128, 256 or 512 bytes. Not resident, no link to the bridge.
;
; Assemble: TOOLS/isfragd/build.sh (nasm). Tested in the host 8086 emulator (make -C test). Not run on a real Portfolio.

%define VERSION '1.0'         ; this program's version: bump it with every change (shown by /V)
        cpu     8086
        org     100h

FATBUF  equ     2000h           ; the whole FAT (at most 12 sectors of 512 bytes = 6,144 bytes, enough for 4,084 clusters)
FATMAX  equ     6144
SECBUF  equ     3800h           ; one sector
PATH    equ     3A00h           ; "D:\DIR\" while walking
DEPTHMAX equ    12              ; subfolder levels (a damaged disk can point a folder at itself)

start:
        cld
        mov     ah, 19h                 ; the current drive
        int     21h
        mov     [drive], al
        call    tail_start              ; the first argument, after a " .COM" (tail.inc)
skip:   call    skip_blanks             ; the argument starts here
        cmp     byte [si], 0Dh          ; no argument
        je      go
        cmp     byte [si+1], ':'
        jne     name
        mov     al, [si]
        and     al, 0DFh
        sub     al, 'A'
        cmp     al, 25
        ja      usage
        mov     [drive], al
        add     si, 2
        jmp     skip                    ; blanks, then the name
name:   cmp     byte [si], '/'          ; "/?"
        je      usage
        mov     byte [filtered], 1
        mov     di, filt                ; NAME.EXT -> 11 bytes, '*' = '?' for the rest of the part; no extension = blank
        mov     cx, 8
        call    field
        cmp     byte [si], '.'
        jne     ext
        inc     si
ext:    mov     cx, 3
        call    field
go:     xor     dx, dx                  ; sector 0: the BPB
        mov     bx, SECBUF
        call    rdsec
        mov     si, SECBUF
        mov     ax, [si+11]             ; bytes per sector: 128, 256 or 512
        mov     [bps], ax
        cmp     ax, 128
        jb      notfat
        cmp     ax, 512
        ja      notfat
        xor     ah, ah
        mov     al, [si+13]             ; sectors per cluster
        mov     [spc], ax
        or      ax, ax
        jz      notfat
        mov     ax, [si+14]
        mov     [res], ax
        mov     ax, [si+22]             ; sectors per FAT
        mov     [spf], ax
        mov     al, [si+16]
        xor     ah, ah
        mul     word [spf]
        add     ax, [res]
        mov     [rootsec], ax
        mov     ax, [si+17]             ; root entries (224 on a card)
        cmp     ax, 2047
        ja      notfat
        mov     cl, 5
        shl     ax, cl
        add     ax, [bps]
        dec     ax
        xor     dx, dx
        div     word [bps]
        mov     [rootn], ax
        add     ax, [rootsec]
        mov     [datastart], ax
        mov     ax, [si+19]             ; total sectors (0 = a big disk: not ours)
        or      ax, ax
        jz      notfat
        sub     ax, [datastart]
        jbe     notfat
        xor     dx, dx
        div     word [spc]
        cmp     ax, 4084
        ja      notfat
        add     ax, 2
        mov     [nclmax], ax            ; first cluster number that does not exist
        mov     ax, [spf]
        mul     word [bps]
        or      dx, dx                  ; a FAT of 64 KB or more would wrap to a small size and the read run over this program
        jnz     notfat
        cmp     ax, FATMAX
        ja      notfat
        xor     di, di                  ; the FAT, sector by sector
        mov     bx, FATBUF
lf:     mov     dx, [res]
        add     dx, di
        call    rdsec
        add     bx, [bps]
        inc     di
        cmp     di, [spf]
        jb      lf
        mov     al, [drive]
        add     al, 'A'
        mov     [PATH], al
        mov     byte [PATH+1], ':'
        mov     byte [PATH+2], '\'
        mov     byte [PATH+3], 0
        mov     word [pathlen], 3
        xor     ax, ax                  ; cluster 0 = the root folder
        call    scan
        cmp     byte [filtered], 0
        je      found
        cmp     word [total], 0
        jne     found
        mov     si, m_nofile            ; shortcut: a name is matched in every folder (no path), an empty file counts as not found
        jmp     fail
found:  mov     ax, [frag]
        or      ax, ax
        jnz     some
        mov     si, m_none
        call    puts
        jmp     summed
some:   call    putdec
        mov     si, m_of
        call    puts
summed: mov     ax, [total]
        call    putdec
        mov     si, m_files
        call    puts
        mov     ax, [frag]
        cmp     ax, 1
        jb      quit
        mov     ax, 1
quit:   mov     ah, 4Ch                 ; ERRORLEVEL 0 or 1
        int     21h
usage:  mov     si, m_usage
        jmp     fail
notfat: mov     si, m_notfat
fail:   call    puts
        mov     ax, 4C02h
        int     21h

; CX slots at DI from the name at SI, up to '.', blank or CR (left at SI); upper case, '*' fills the rest with '?', the rest is padded with blanks
field:  lodsb
        cmp     al, '.'
        je      f_end
        cmp     al, ' '
        je      f_end
        cmp     al, 0Dh
        je      f_end
        jcxz    field                   ; part full: more characters are ignored
        cmp     al, '*'
        jne     f_c
        mov     al, '?'
        rep stosb
        jmp     field
f_c:    cmp     al, 'a'
        jb      f_p
        cmp     al, 'z'
        ja      f_p
        and     al, 0DFh
f_p:    stosb
        dec     cx
        jmp     field
f_end:  dec     si
        mov     al, ' '
        rep stosb
        ret

; scan the folder whose first cluster is in AX (0 = the root) and everything below it
; frame: [bp-2] cluster, [bp-4] sector in the cluster (in the root: sector number), [bp-6] entry, [bp-8] path length before this entry
scan:   push    bp
        mov     bp, sp
        sub     sp, 8
        push    bx
        push    cx
        push    dx
        push    si
        push    di
        inc     byte [depth]
        cmp     byte [depth], DEPTHMAX
        ja      out
        mov     [bp-2], ax
        mov     word [bp-4], 0
nsec:   mov     word [bp-6], 0
load:   mov     ax, [bp-2]
        or      ax, ax
        jnz     sub
        mov     ax, [bp-4]
        cmp     ax, [rootn]
        jae     out
        add     ax, [rootsec]
        jmp     rd
sub:    mov     ax, [bp-4]
        cmp     ax, [spc]
        jb      insc
        mov     ax, [bp-2]              ; the next cluster of the folder
        call    fatget
        cmp     ax, 2
        jb      out
        cmp     ax, 0FF8h
        jae     out
        mov     [bp-2], ax
        mov     word [bp-4], 0
insc:   mov     ax, [bp-2]
        sub     ax, 2
        mul     word [spc]
        add     ax, [datastart]
        add     ax, [bp-4]
rd:     mov     dx, ax
        mov     bx, SECBUF
        call    rdsec
ent:    mov     ax, [bp-6]
        mov     cl, 5
        shl     ax, cl
        cmp     ax, [bps]
        jae     nextsec
        mov     si, SECBUF
        add     si, ax
        mov     al, [si]
        or      al, al                  ; 00 = no more entries
        jz      out
        cmp     al, 0E5h                ; deleted
        je      nexte
        mov     al, [si+11]
        test    al, 8                   ; volume label
        jnz     nexte
        test    al, 10h
        jnz     isdir
        call    chkfile
nexte:  inc     word [bp-6]
        jmp     ent
nextsec: inc    word [bp-4]
        jmp     nsec
isdir:  cmp     byte [si], '.'          ; "." and ".."
        je      nexte
        mov     ax, [si+26]
        cmp     ax, 2
        jb      nexte
        cmp     ax, [nclmax]
        jae     nexte
        mov     ax, [pathlen]
        mov     [bp-8], ax
        mov     di, PATH
        add     di, ax
        call    fmtname
        mov     byte [di], '\'
        inc     di
        mov     byte [di], 0
        sub     di, PATH
        mov     [pathlen], di
        mov     ax, [si+26]
        call    scan
        mov     bx, [bp-8]              ; back to the folder we are in
        mov     [pathlen], bx
        mov     byte [PATH+bx], 0
        inc     word [bp-6]
        jmp     load                    ; the sector buffer was used by the subfolder: read this one again
out:    dec     byte [depth]
        pop     di
        pop     si
        pop     dx
        pop     cx
        pop     bx
        mov     sp, bp
        pop     bp
        ret

; the file in the entry at SI: count the runs of its cluster chain, report it when there is more than one
chkfile: push   ax
        push    bx
        push    cx
        push    dx
        xor     bx, bx                  ; the name against the filter
cf_m:   mov     al, [bx+filt]
        cmp     al, '?'
        je      cf_n
        cmp     al, [si+bx]
        jne     cf_end
cf_n:   inc     bx
        cmp     bx, 11
        jb      cf_m
        mov     ax, [si+26]
        cmp     ax, 2                   ; empty file or a damaged start
        jb      cf_end
        cmp     ax, [nclmax]
        jae     cf_end
        inc     word [total]
        mov     cx, 1
        mov     dx, 4096                ; a damaged FAT can loop
cf_l:   mov     bx, ax
        call    fatget
        cmp     ax, 2
        jb      cf_done
        cmp     ax, 0FF8h
        jae     cf_done
        inc     bx
        cmp     ax, bx
        je      cf_s
        inc     cx
cf_s:   dec     dx
        jnz     cf_l
cf_done: cmp    cx, 1
        je      cf_end
        inc     word [frag]
        mov     di, PATH
        add     di, [pathlen]
        call    fmtname
        mov     byte [di], 0
        push    si
        mov     si, PATH
        call    puts
        mov     si, m_gap
        call    puts
        mov     ax, cx
        call    putdec
        mov     si, m_parts
        call    puts
        pop     si
        mov     bx, [pathlen]
        mov     byte [PATH+bx], 0
cf_end: pop     dx
        pop     cx
        pop     bx
        pop     ax
        ret

; AX = cluster -> AX = the FAT entry (0FFFh when the cluster does not exist)
fatget: push    bx
        push    cx
        cmp     ax, [nclmax]
        jae     fg_end
        mov     cx, ax
        mov     bx, ax
        shr     bx, 1
        add     bx, ax
        mov     ax, [bx+FATBUF]
        test    cl, 1
        jz      fg_even
        mov     cl, 4
        shr     ax, cl
        jmp     fg_x
fg_even: and    ah, 0Fh
        jmp     fg_x
fg_end: mov     ax, 0FFFh
fg_x:   pop     cx
        pop     bx
        ret

; the 8.3 name of the entry at SI as "NAME.EXT" at DI (DI moves past it; SI stays)
fmtname: push   si
        push    cx
        mov     cx, 8
        rep movsb
fn_t1:  cmp     byte [di-1], ' '
        jne     fn_e
        dec     di
        jmp     fn_t1
fn_e:   cmp     byte [si], ' '
        je      fn_x
        mov     byte [di], '.'
        inc     di
        mov     cx, 3
        rep movsb
fn_t2:  cmp     byte [di-1], ' '
        jne     fn_x
        dec     di
        jmp     fn_t2
fn_x:   pop     cx
        pop     si
        ret

%include "../tail.inc"

; read logical sector DX of the drive into DS:BX (INT 25h leaves the flags on the stack); a failure ends the program
rdsec:  push    bx
        push    cx
        push    dx
        push    si
        push    di
        push    bp
        mov     al, [drive]
        mov     cx, 1
        int     25h
        pop     ax
        pop     bp
        pop     di
        pop     si
        pop     dx
        pop     cx
        pop     bx
        jc      rd_err
        ret
rd_err: mov     si, m_read
        jmp     fail

puts:   push    ax
        push    dx
ps_l:   lodsb
        or      al, al
        jz      ps_x
        mov     dl, al
        mov     ah, 2
        int     21h
        jmp     ps_l
ps_x:   pop     dx
        pop     ax
        ret

putdec: push    ax
        push    bx
        push    cx
        push    dx
        mov     bx, 10
        xor     cx, cx
pd_a:   xor     dx, dx
        div     bx
        push    dx
        inc     cx
        or      ax, ax
        jnz     pd_a
pd_b:   pop     dx
        add     dl, '0'
        mov     ah, 2
        int     21h
        loop    pd_b
        pop     dx
        pop     cx
        pop     bx
        pop     ax
        ret

msg_version: db  'ISFRAGD ', VERSION, '$'
m_usage: db     'ISFRAGD [d:][name] - lists the files stored in more than one piece', 13, 10, 0
m_notfat: db    'Not a FAT12 disk', 13, 10, 0
m_read: db      'Cannot read the disk', 13, 10, 0
m_nofile: db    'No such file', 13, 10, 0
m_gap:  db      '  ', 0
m_parts: db     ' parts', 13, 10, 0
m_none: db      'No fragmented files, ', 0
m_of:   db      ' of ', 0
m_files: db     ' files', 13, 10, 0

drive:  db      0
filtered: db    0
filt:   times 11 db '?'                 ; the name to check, '?' = any
depth:  db      0
bps:    dw      0
spc:    dw      0
res:    dw      0
spf:    dw      0
rootsec: dw     0
rootn:  dw      0
datastart: dw   0
nclmax: dw      0
pathlen: dw     0
total:  dw      0
frag:   dw      0
