#!/usr/bin/env python3
"""Reverse tests (mutation checks): put a known bug into a program in TOOLS/ and make sure the host tests notice.

Each entry changes one line of a program's source (or a few bytes of BIOSVER.COM: A86 runs only under DOSBox-X). The script copies
TOOLS/, test/ and lab/ into a temporary folder (one per worker), applies the bug there (the working tree is never touched), reassembles
the program, builds, runs only the named tests and expects at least one of them to FAIL. "SURVIVED" means a test is missing or too weak.

  make -C test mutate                 # all
  python3 -I test/mutate.py 4DIP      # only entries whose name or file contains this text

Add an entry with every new test: the bug the test is meant to catch. Moved here from the Portfolio WiFi Bridge repository with the programs.
"""
import os
import queue
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# (name, file, old text, new text, tests of which at least one must fail); for BIOSVER.COM old and new are bytes
MUTATIONS = [
    ("tail.inc: /V is not recognised", "TOOLS/tail.inc",
     "        cmp     al, 'v'", "        cmp     al, 'w'",
     ["tools_print_their_version_with_slash_v", "resident_tools_print_their_version_with_slash_v_and_stay_as_they_are"]),
    ("tail.inc: /V prints the name without the author", "TOOLS/tail.inc",
     "        mov     dx, tail_author\n        mov     ah, 9\n        int     21h\n", "",
     ["tools_print_their_version_with_slash_v"]),
    ("4DIP: /V while installed removes it (the remove check first)", "TOOLS/4dip/4DIP.ASM",
     "        call    tail_start              ; /V: the version and end, also while installed (tail.inc)\n", "",
     ["resident_tools_print_their_version_with_slash_v_and_stay_as_they_are"]),
    ("TSRS: no /V", "TOOLS/tsrs/TSRS.ASM",
     "        call    tail_start              ; /V: the version and end (tail.inc)\n", "",
     ["resident_tools_print_their_version_with_slash_v_and_stay_as_they_are"]),
    ("BIOSVER: /V is not recognised", "TOOLS/biosver/BIOSVER.COM",
     bytes([0x0C, 0x20, 0x3C, 0x76]), bytes([0x0C, 0x20, 0x3C, 0x77]), ["biosver_prints_its_version_with_slash_v"]),
    ("tail.inc: the extension DIP-DOS leaves in the tail is not skipped", "TOOLS/tail.inc",
     "        cmp     byte [si], '.'", "        cmp     byte [si], ','",
     ["programs_typed_with_their_extension_skip_it_in_the_tail", "fourdip_typed_with_its_extension_installs_without_an_alias_file"]),
    ("tail.inc: the blank DOS puts before the .EXT is not skipped first (the first fix, wrong on the ROM)", "TOOLS/tail.inc",
     "        mov     si, 81h\n        call    skip_blanks", "        mov     si, 81h",
     ["programs_typed_with_their_extension_skip_it_in_the_tail", "fourdip_typed_with_its_extension_installs_without_an_alias_file"]),
    ("tail.inc: .\\NAME is taken for an extension", "TOOLS/tail.inc",
     "        cmp     byte [si+1], '\\'", "        cmp     byte [si+1], '|'",
     ["fourdip_typed_with_its_extension_installs_without_an_alias_file"]),
    ("tail.inc: ..\\NAME is taken for an extension", "TOOLS/tail.inc",
     "        cmp     byte [si+1], '.'", "        cmp     byte [si+1], '!'",
     ["fourdip_typed_with_its_extension_installs_without_an_alias_file"]),
    ("tail.inc: only the dot of the extension is skipped", "TOOLS/tail.inc",
     "        ja      .ext", "        jb      .ext",
     ["programs_typed_with_their_extension_skip_it_in_the_tail", "fourdip_typed_with_its_extension_installs_without_an_alias_file"]),
    ("ISFRAGD: a FAT of 64 KB wraps to 0 and passes", "TOOLS/isfragd/ISFRAGD.ASM",
     "        or      dx, dx                  ; a FAT of 64 KB or more would wrap to a small size and the read run over this program\n        jnz     notfat\n", "",
     ["isfragd_survives_damaged_disks"]),
    ("ISFRAGD: a gap in the chain is not counted", "TOOLS/isfragd/ISFRAGD.ASM",
     "        je      cf_s\n        inc     cx", "        jmp     cf_s\n        inc     cx",
     ["isfragd_lists_only_the_files_in_more_than_one_piece"]),
    ("ISFRAGD: odd FAT entries are read wrongly", "TOOLS/isfragd/ISFRAGD.ASM",
     "        mov     cl, 4\n        shr     ax, cl", "        mov     cl, 3\n        shr     ax, cl",
     ["isfragd_lists_only_the_files_in_more_than_one_piece"]),
    ("ISFRAGD: the folder name stays in the path", "TOOLS/isfragd/ISFRAGD.ASM",
     "        mov     [pathlen], bx\n", "        nop\n        nop\n        nop\n        nop\n",
     ["isfragd_goes_on_in_the_folder_it_came_from_and_through_folders_longer_than_a_sector"]),
    ("ISFRAGD: deleted entries are listed", "TOOLS/isfragd/ISFRAGD.ASM",
     "        cmp     al, 0E5h                ; deleted\n        je      nexte", "        cmp     al, 0E5h\n        nop\n        nop",
     ["isfragd_skips_deleted_entries_labels_and_works_with_small_card_sectors"]),
    ("ISFRAGD: the volume label is read as a file", "TOOLS/isfragd/ISFRAGD.ASM",
     "        test    al, 8                   ; volume label\n        jnz     nexte", "        test    al, 8\n        nop\n        nop",
     ["isfragd_skips_deleted_entries_labels_and_works_with_small_card_sectors"]),
    ("ISFRAGD: the drive letter is off by one", "TOOLS/isfragd/ISFRAGD.ASM",
     "        sub     al, 'A'\n        cmp     al, 25", "        sub     al, 'B'\n        cmp     al, 25",
     ["isfragd_says_so_when_nothing_is_fragmented_and_finds_folders_and_the_drive_argument"]),
    ("ISFRAGD: 128-byte sectors are refused", "TOOLS/isfragd/ISFRAGD.ASM",
     "        cmp     ax, 128\n        jb      notfat", "        cmp     ax, 256\n        jb      notfat",
     ["isfragd_skips_deleted_entries_labels_and_works_with_small_card_sectors"]),
    ("ISFRAGD: a chain off the disk is followed", "TOOLS/isfragd/ISFRAGD.ASM",
     "        cmp     ax, [nclmax]\n        jae     fg_end", "        cmp     ax, 0FFFFh\n        jae     fg_end",
     ["isfragd_survives_damaged_disks"]),
    ("ISFRAGD: ERRORLEVEL stays 0", "TOOLS/isfragd/ISFRAGD.ASM",
     "        mov     ax, 1\nquit:", "        mov     ax, 0\nquit:",
     ["isfragd_lists_only_the_files_in_more_than_one_piece"]),
    ("ISFRAGD: a '*' does not widen to '?'", "TOOLS/isfragd/ISFRAGD.ASM",
     "        mov     al, '?'\n        rep stosb", "        mov     al, ' '\n        rep stosb",
     ["isfragd_checks_only_the_named_files_with_wildcards_and_says_when_none_match"]),
    ("ISFRAGD: every name matches", "TOOLS/isfragd/ISFRAGD.ASM",
     "        cmp     al, [si+bx]\n        jne     cf_end", "        cmp     al, [si+bx]\n        jne     cf_n",
     ["isfragd_checks_only_the_named_files_with_wildcards_and_says_when_none_match"]),
    ("ISFRAGD: a name that matches nothing is not reported", "TOOLS/isfragd/ISFRAGD.ASM",
     "        cmp     word [total], 0\n        jne     found", "        cmp     word [total], 0\n        jmp     found",
     ["isfragd_checks_only_the_named_files_with_wildcards_and_says_when_none_match"]),
    ("4DIP: installs without saying so", "TOOLS/4dip/4DIP.ASM",
     "        mov     dx, m_installed\n        mov     ah, 9\n        int     21h", "        mov     dx, m_installed\n        nop\n        nop\n        nop\n        nop",
     ["fourdip_reads_a_line_and_changes_no_register"]),
    ("4DIP: a second run leaves INT 21h on the freed copy", "TOOLS/4dip/4DIP.ASM",
     "        lds     dx, [es:old21]\n        mov     ax, 2521h\n        int     21h\n        pop     ds\n        mov     ah, 49h",
     "        lds     dx, [es:old21]\n        nop\n        nop\n        nop\n        nop\n        nop\n        pop     ds\n        mov     ah, 49h",
     ["fourdip_reads_a_line_and_changes_no_register"]),
    ("4DIP: a second run keeps the memory", "TOOLS/4dip/4DIP.ASM",
     "        mov     ah, 49h\n        int     21h\n        mov     dx, m_removed", "        nop\n        nop\n        nop\n        nop\n        mov     dx, m_removed",
     ["fourdip_reads_a_line_and_changes_no_register"]),
    ("4DIP: Shift-Tab steps forward", "TOOLS/4dip/4DIP.ASM",
     "        mov     byte [tab_dir], -1", "        mov     byte [tab_dir], 1",
     ["fourdip_tab_completes_the_last_word_and_cycles_like_4dos"]),
    ("4DIP: Tab offers . and ..", "TOOLS/4dip/4DIP.ASM",
     "        cmp     byte [dta + 1Eh], '.'\n        je      f_next", "        cmp     byte [dta + 1Eh], '.'\n        nop\n        nop",
     ["fourdip_tab_completes_the_last_word_and_cycles_like_4dos"]),
    ("4DIP: Tab keeps its own DTA", "TOOLS/4dip/4DIP.ASM",
     "        lds     dx, [old_dta]\n        mov     ah, 1Ah\n        int     21h", "        lds     dx, [old_dta]\n        nop\n        nop\n        nop\n        nop",
     ["fourdip_tab_gives_the_dta_and_registers_back"]),
    ("4DIP: another key does not end the Tab cycle", "TOOLS/4dip/4DIP.ASM",
     "        mov     byte [tab_on], 0        ; any other key ends a Tab cycle\n", "",
     ["fourdip_tab_completes_the_last_word_and_cycles_like_4dos"]),
    ("4DIP: Tab past the last match does not round", "TOOLS/4dip/4DIP.ASM",
     ".pos:   cmp     ax, bp\n        jb      .in\n        sub     ax, bp", ".pos:   cmp     ax, bp\n        jb      .in\n        nop\n        nop",
     ["fourdip_tab_completes_the_last_word_and_cycles_like_4dos"]),
    ("4DIP: Tab replaces the drive and folder typed", "TOOLS/4dip/4DIP.ASM",
     ".ns:    mov     [tab_ns], bp", ".ns:    nop\n        nop\n        nop\n        nop",
     ["fourdip_tab_completes_the_last_word_and_cycles_like_4dos"]),
    ("4DIP: DX comes back changed", "TOOLS/4dip/4DIP.ASM",
     "        pop     bx\n        pop     dx\n        pop     ax\n        iret", "        pop     bx\n        pop     ax\n        pop     ax\n        iret",
     ["fourdip_reads_a_line_and_changes_no_register"]),
    ("4DIP: takes keys although the input is a file", "TOOLS/4dip/4DIP.ASM",
     "        cmp     al, 81h\n        jne     to_dos\n", "        cmp     al, 81h\n",
     ["fourdip_leaves_input_from_a_file_to_dos"]),
    ("4DIP: writes past the caller's buffer", "TOOLS/4dip/4DIP.ASM",
     "        dec     dl\n        cmp     bl, dl\n", "        cmp     bl, dl\n",
     ["fourdip_reads_a_line_and_changes_no_register"]),
    ("4DIP: the ring does not wrap below slot 0", "TOOLS/4dip/4DIP.ASM",
     "        jae     .sl\n", "        jmp     .sl\n",
     ["fourdip_up_and_down_walk_the_last_ten_lines_round"]),
    ("4DIP: an alias matches the start of a longer name", "TOOLS/4dip/4DIP.ASM",
     "        je      found\n", "        jmp     found\n",
     ["fourdip_replaces_the_first_word_by_its_alias"]),
    ("4DIP: a longer alias overwrites the rest of the line", "TOOLS/4dip/4DIP.ASM",
     "        ja      .back\n", "        nop\n        nop\n",
     ["fourdip_replaces_the_first_word_by_its_alias"]),
    ("4DIP: the environment stays allocated", "TOOLS/4dip/4DIP.ASM",
     "        mov     es, [2Ch]               ; the environment is not needed\n        mov     ah, 49h\n        int     21h\n", "", ["our_resident_programs_free_the_environment_and_leave_their_name"]),
    ("4DIP: no name in the block header", "TOOLS/4dip/4DIP.ASM",
     "        mov     cx, 4                   ; \"4DIP\"\n", "        mov     cx, 1\n", ["our_resident_programs_free_the_environment_and_leave_their_name"]),
    ("BOOT.TXT: the readme keeps an old version", "TOOLS/boot/BOOT.TXT",
     "BOOT 1.0 - L. Hennigs", "BOOT 0.9 - L. Hennigs", ["tool_readmes_quote_the_version_in_the_source"]),
    ("TSRS.TXT: the readme keeps an old size", "TOOLS/tsrs/TSRS.TXT",
     "644 bytes, not resident", "526 bytes, not resident", ["tool_readmes_state_the_real_file_size"]),
    ("BOOT: the warm start flag is not 1234h", "TOOLS/boot/BOOT.ASM",
     "WARM    equ     1234h", "WARM    equ     1235h", ["boot_restarts_warm_or_with_slash_c_cold_after_writing_the_disk_buffers"]),
    ("BOOT: /C restarts warm", "TOOLS/boot/BOOT.ASM",
     "        xor     bx, bx                  ; cold\n", "", ["boot_restarts_warm_or_with_slash_c_cold_after_writing_the_disk_buffers"]),
    ("BOOT: the disk buffers are not written first", "TOOLS/boot/BOOT.ASM",
     "        mov     ah, 0Dh                 ; write DOS's disk buffers out\n        int     21h\n", "", ["boot_restarts_warm_or_with_slash_c_cold_after_writing_the_disk_buffers"]),
    ("BOOT: /CX taken for /C", "TOOLS/boot/BOOT.ASM",
     "        cmp     byte [si+2], ' '        ; /C alone (then a blank or the CR)\n        ja      usage\n", "", ["boot_restarts_warm_or_with_slash_c_cold_after_writing_the_disk_buffers"]),
    ("TSRS: COMMAND.COM is listed", "TOOLS/tsrs/TSRS.ASM",
     "        cmp     ax, [es:HDR+16h]        ; its own parent: COMMAND.COM\n        je      next\n", "", ["tsrs_lists_each_resident_program_with_all_its_memory"]),
    ("TSRS: only the program's own block is counted", "TOOLS/tsrs/TSRS.ASM",
     "        cmp     ax, [es:1]\n        jne     sz_next\n", "        mov     bx, es\n        inc     bx\n        cmp     ax, bx\n        jne     sz_next\n",
     ["tsrs_lists_each_resident_program_with_all_its_memory"]),
    ("TSRS: an environment that belongs to somebody else names the program", "TOOLS/tsrs/TSRS.ASM",
     "        cmp     ax, [es:1]\n        jne     nm_none\n", "", ["tsrs_takes_the_name_from_the_block_header_when_the_environment_is_gone"]),
    ("TSRS: junk in the block header is shown", "TOOLS/tsrs/TSRS.ASM",
     "        call    namech\n        jc      nm_unknown\n", "", ["tsrs_takes_the_name_from_the_block_header_when_the_environment_is_gone"]),
    ("TSRS: sizes are cut to 64 KB", "TOOLS/tsrs/TSRS.ASM",
     "        shr     dx, cl\n", "        xor     dx, dx\n", ["tsrs_counts_past_64_kb_and_reports_none_or_a_damaged_chain"]),
    ("TSRS: a damaged chain is not noticed", "TOOLS/tsrs/TSRS.ASM",
     "        cmp     al, 'Z'\n        je      ck_ret\ndamaged:", "        cmp     al, al\n        je      ck_ret\ndamaged:", ["tsrs_counts_past_64_kb_and_reports_none_or_a_damaged_chain"]),
    ("BIOSVER: only the low byte of the version is compared", "TOOLS/biosver/BIOSVER.COM",
     bytes([0x3B, 0x1C]), bytes([0x3A, 0x1C]), ["biosver_reports_known_versions_and_an_error_for_others"]),
    ("BIOSVER: an unknown version looks like not found", "TOOLS/biosver/BIOSVER.COM",
     bytes([0xB0, 0xFE]), bytes([0xB0, 0xFF]), ["biosver_reports_known_versions_and_an_error_for_others"]),
    ("BIOSVER: 1.130 is not in the list", "TOOLS/biosver/BIOSVER.COM",
     bytes([72, 0, 130, 0]), bytes([72, 0, 131, 0]), ["biosver_reports_known_versions_and_an_error_for_others"]),
    ("BIOSVER: the version is printed from one byte too far", "TOOLS/biosver/BIOSVER.COM",
     bytes([0x4F, 0xB9, 0x05, 0x00]), bytes([0x90, 0xB9, 0x05, 0x00]), ["biosver_prints_the_version"]),
    ("BIOSVER: no message when the version is not found", "TOOLS/biosver/BIOSVER.COM",
     b"BIOS version not found", b"BIOS version not foun$", ["biosver_prints_the_version"]),
]

COPY = ["TOOLS", "test", "lab"]

REBUILD = {"TOOLS/isfragd/ISFRAGD.ASM": ["sh", "build.sh"],
           "TOOLS/4dip/4DIP.ASM": ["sh", "build.sh"],
           "TOOLS/tsrs/TSRS.ASM": ["sh", "build.sh"],
           "TOOLS/boot/BOOT.ASM": ["sh", "build.sh"],
           "TOOLS/tail.inc": ["sh", "-c", "sh isfragd/build.sh >/dev/null && sh 4dip/build.sh >/dev/null && sh tsrs/build.sh >/dev/null && sh boot/build.sh >/dev/null"]}

# -O0: most of the time goes into compiling one changed file
ENV = dict(os.environ, CXXFLAGS="-std=c++17 -O0 -w")
JOBS = min(5, max(1, (os.cpu_count() or 2) // 2))


def run(cmd, cwd):
    return subprocess.run(cmd, cwd=cwd, env=ENV, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")


def copy_tree(tmp):
    for d in COPY:
        shutil.copytree(os.path.join(REPO, d), os.path.join(tmp, d),
                        ignore=shutil.ignore_patterns("tools_tests*", "build", "*.o", "portfoliator", "node_modules"))


def put(tmp, rel, data):
    """Write a source file and drop what was built from it: make compares whole seconds and would keep objects that are too old."""
    with open(os.path.join(tmp, rel), "wb") as f:
        f.write(data)
    built = os.path.join(tmp, "test/build")
    for d in os.listdir(built) if os.path.isdir(built) else []:
        if d.endswith(".d") and "/" + os.path.basename(rel) in open(os.path.join(built, d)).read():
            for p in (os.path.join(built, d[:-2] + ".o"), os.path.join(tmp, "test/tools_tests")):
                if os.path.exists(p):
                    os.remove(p)
    return run(REBUILD[rel], os.path.dirname(os.path.join(tmp, rel))) if rel in REBUILD else None


def build(tmp, jobs=2):
    return run(["make", "-s", f"-j{jobs}", "-C", "test", f"REPO={tmp}", "tools_tests"], tmp)


def run_test(tmp, test):
    return run(["./tools_tests", test], os.path.join(tmp, "test")).stdout


def check(tmp, entry):
    """One mutation in the copy tmp: (caught?, the line to print)."""
    name, rel, old, new, tests = entry
    if isinstance(old, str):                           # TERMINL.COM entries are byte patches (A86 + DOSBox-X are not needed)
        old, new = old.encode(), new.encode()
    with open(os.path.join(tmp, rel), "rb") as f:
        orig = f.read()
    if orig.count(old) != 1:
        return False, f"STALE     {name}: the text to change is not in {rel} exactly once; update test/mutate.py"
    try:
        r = put(tmp, rel, orig.replace(old, new))
        if r and r.returncode:
            return False, f"BROKEN    {name}: does not assemble\n{r.stdout}"
        r = build(tmp)
        if r.returncode:
            return False, f"BROKEN    {name}: does not compile"
        failed = [t for t in tests if f"[ FAIL ] {t}" in run_test(tmp, t)]
        if failed:
            return True, f"caught    {name}  ({', '.join(failed)})"
        return False, f"SURVIVED  {name}: none of {', '.join(tests)} failed"
    finally:
        put(tmp, rel, orig)


def worker(root, n, groups):
    """Takes groups (the entries of one source file) until none is left. Its own copy of the tree, so workers never meet."""
    tmp, missed = os.path.join(root, str(n)), 0
    if not os.path.isdir(tmp):                         # worker 0 goes on in the tree main() has already built
        copy_tree(tmp)
    while True:
        try:
            group = groups.get_nowait()
        except queue.Empty:
            return missed
        for entry in group:
            ok, line = check(tmp, entry)
            print(line)
            missed += not ok


def main():
    sys.stdout.reconfigure(line_buffering=True)        # each result as it comes, also into a log file
    want = sys.argv[1] if len(sys.argv) > 1 else ""
    todo = [m for m in MUTATIONS if want in m[0] or want in m[1]]
    if not todo:
        print(f"no entry has '{want}' in its name or file")
        return 1
    with tempfile.TemporaryDirectory() as root:
        clean = os.path.join(root, "0")            # first: every named test passes alone on the good code, else "caught" means nothing
        copy_tree(clean)
        r = build(clean, JOBS)
        tests = sorted({t for m in todo for t in m[4]})
        with ThreadPoolExecutor(JOBS) as pool:
            bad = [r.stdout] if r.returncode else [t for t, out in zip(tests, pool.map(lambda t: run_test(clean, t), tests)) if f"[  OK  ] {t}" not in out]
        if bad:
            print("the tests do not pass on the unchanged code (or do not exist):", *bad, sep="\n  ")
            return 1
        by_file = {}
        for m in todo:
            by_file.setdefault(m[1], []).append(m)
        groups = queue.Queue()
        for g in sorted(by_file.values(), key=len, reverse=True):
            groups.put(g)
        jobs = min(JOBS, len(by_file))
        with ThreadPoolExecutor(jobs) as pool:
            missed = sum(pool.map(lambda n: worker(root, n, groups), range(jobs)))
    print(f"\n{len(todo)} mutations, {len(todo) - missed} caught, {missed} not")
    return 1 if missed else 0


if __name__ == "__main__":
    sys.exit(main())
