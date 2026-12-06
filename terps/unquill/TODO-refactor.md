# UnQuill: refactoring and structure TODO (second pass)

Review of `terps/unquill` at bf5d922d5 (branch `quill`), 2026-12-06. No code
was changed. `TODO.md` holds the first pass (sections 0–9, all done) and the
tape, disk and walkthrough history; this file only lists what is open now.

Line numbers are as of bf5d922d5. Items are ordered by value within each
section; the sections are ordered by how much each would help.

Decisions from the first pass that this file does not reopen:

- No `QuillDB`/`QuillState` structs for the database header and the game
  state (TODO.md §2, §3).
- `uchar`/`ushort` stay; no `<stdint.h>` (§9).
- Indentation is clang-format's (§9).

Every item below must keep `make -C terps/unquill/test test` (check, walk,
pictures) unchanged. A new source file goes in `test/Makefile` `SRC` and in
the Xcode project.

Sizes now, for reference:

| file | lines | | file | lines |
|---|---|---|---|---|
| load.c | 1980 | | glyphs.c | 874 |
| cpcfind.c | 1154 | | unquill.c | 840 |
| illustrator.c | 1081 | | parts.c | 711 |
| playgame.c | 1072 | | condact.c | 688 |
| output.c | 1048 | | font.c | 589 |
| screen.c | 1003 | | c64find.c | 566 |
| vises.c | 876 | | text.c | 557 |

---

## 1. `load.c` (1980 lines): one file for every container format

`load.c` grew from "the .sna, .z80, .tzx, .T64 and .D64 loaders" (its header
comment, which is now out of date) to ten formats plus two unpackers, a
BASIC parser and the database checks.

- [x] **Split by medium.** A split that follows the section comments already
      in the file:
      - `load_zxtape.c`: `tape_block`, `tape_header`, `basic_code_loads`,
        `basic_chars`, `scan_tape_parts`, `zx_loader_stubs`, `zx_lumpsoft`,
        `zx_unpack` and its three byte tables, `tzx_rebuild_custom`,
        `zx_text_starts`, `load_zx_tape` (lines 469–1328, about 860 lines).
      - `load_disk.c`: `mf3_take`, `dsk_other`, `load_dsk`, `mgt_file`,
        `load_mgt`, `trd_set_chars`, `load_trd` (1617–1898).
      - `load_c64.c`: `c64_load_prg`, `c64_add_part`, `load_t64`,
        `petscii_name`, `load_d64` (190–422).
      - `load.c` keeps `load_game_file`, `load_snapshot`, `load_z80`,
        `read_whole_file`, `say`, `tell_part`, `struct parts`, the signature
        scan and `find_database`.
      - `show_zx_loadscreen` (113–188) is display code; it belongs beside
        `draw_location_graphic` or in a small `loadscreen.c`, with
        `zxloadscreen` behind a `loadscreen_keep(const uchar *)` setter
        (three loaders malloc and memcpy it by hand: 96, 1142, 1810).
      *Done, with the tape file called `load_tape.c` (it has `load_cdt`
      too) and the buffer functions of the tape list in `zxfind.c` (§2), so
      `load_tape.c` keeps only `load_zx_tape` and `load_cdt`. `loadscreen.c`
      has `loadscreen_keep`, and the three loaders call it. What the loader
      files share is in `loaders.h`; `load.h` stays the interface for the
      rest. load.c is 442 lines.*
- [x] **`load_zx_tape` is 282 lines with about 40 locals** (1047–1328) and a
      `goto tzx_found`. The loop body handles five kinds of block. Make the
      locals a `struct zx_tape` and give each kind a function: `tape_program`
      (a new BASIC loader), `tape_code_block` (the standard CODE case,
      1163–1247, itself 85 lines with the "clear another program's bytes",
      "hold back" and "moved" rules), `tape_stub_block`, `tape_loose_block`.
      The tail (1269–1315) is "choose the image": a function that returns 0
      or 1 removes the `goto` and the three-fold `free` + `die`.
      *Done: `struct tape` (load_tape.c, since moved to zxfind.c) with
      `tape_program`, `tape_loader`, `tape_data`, `tape_code_block`,
      `tape_put` and `tape_image`; `load_zx_tape` is 70 lines, no `goto`,
      one `free` path.*
- [x] **`scan_tape_parts` and `load_zx_tape` walk the tape twice with two
      copies of the header/data state machine** (781–824 and 1104–1267).
      One walker that calls back with `(program number, header type, load
      address, payload)` would serve both.
      *Done, as an iterator rather than a callback: `struct zx_tape_walk`,
      `zx_tape_walk_begin` and `zx_tape_next` (zxfind.c) give each block's
      kind with its header's type, address and the program number.*
- [x] **`struct parts` is used by four loaders, and two do it by hand.**
      `load_mgt` (1794–1820) counts `found`/`wanted` itself and sets
      `tape_parts`, `tape_part`, `parts_medium`; `load_zx_tape` sets them
      from `scan_tape_parts`. Both could go through `parts_begin`/`parts_add`
      /`parts_end`. `parts_add` copies `arch`, `mem_base`, `mem_size` and
      three `cpc_*` flags one by one (272–277) and `parts_end` copies them
      back (287–292): see §4, the runner traits struct, which would make
      that one struct assignment.
      *Done: `load_mgt` goes through `parts_begin`/`parts_add`/`parts_end`
      (and so drops a copy of a snapshot, as the others do; no file in
      findcheck has one). `load_zx_tape` keeps its own: its parts are
      programs on the tape, which it reads up to the wanted one.*
- [x] **"Consistent as early or as later" is written out six times:**
      `!zx_quill_consistent(..., 1) && !zx_quill_consistent(..., 0)` at
      1241, 1649, 1672, 1690, 1891 and (looped) 536 and 877. One
      `zx_db_fits(buf, len, sigoff, base)` in the same file as
      `zx_quill_consistent`. *Done: `zx_db_fits` in zxfind.c, used by
      `load_zx_tape`, `dsk_other` (twice), `zx_mf3_unpack` and `load_trd`.
      The two loops (`zx_place_code`, `zx_lumpsoft`) keep `late` because
      they score each reading with `zx_text_starts`.*
- [x] **"Take a 64K image" has three shapes.** `zx_take` (1580), `cpc_take`
      (1568), the tail of `load_zx_tape` (1318–1321, the same as `zx_take`)
      and `load_snapshot`'s CPC and C64 branches all set `arch`, `mem_base`,
      `mem_size`, `dbver` and copy memory. The numbers 0x5C00/0xA400,
      0x1B00/0xA500, 0x800/0xA500 appear in each. One table of
      `{arch, mem_base, mem_size, dbver}` per machine and one `take_image()`.
      *Done: `machines[]` and `set_machine()` in load.c, used by
      `load_game_file`, `load_snapshot` (with each snapshot's file offset)
      and `take_image(arch, img)`, which replaces `zx_take`/`cpc_take`. The
      C64 programs of load_c64.c keep `mem_base` 0 and `mem_size` 0xFFFF,
      unlike a VICE snapshot's 0x800/0xA500; findcheck pins both.*
- [x] **The format dispatch is an if-chain on the extension** (1909–1928),
      `usage()` in unquill.c lists the extensions again, parts.c has its own
      `same_extension`/`is_snapshot` (378–393), and babel's claim code lists
      them a third time. One table `{ ".tzx", load_tzx, "tape" }` would feed
      `load_game_file` and `usage()`.
      *Done: `formats[]` in load.c drives `load_game_file`, and
      `list_formats()` prints it for `usage()`. parts.c's `same_extension`
      is another question (a set of parts may mix .sna and .z80) and
      stays; babel's claim code is babel's.*
- [x] **Byte order helpers are redefined locally:** `W16` (load.c 480,
      cpcfind.c 31 and 68), `W` (load.c 958, cpcfind.c 1033), `img_word`
      (cpcfind.c 170), `safe_word` (c64find.c 21), `probe_word` (load.c
      1345), and `x | y << 8` inline in about thirty places. One
      `static inline unsigned le16(const uchar *p)` in a shared header.
      *Done: `W16` and both `W`s are gone, and the inline forms in the
      finders, load_disk.c and playgame.c are codescan.h's `le16` (or
      `le24`, new, for TZX lengths). `img_word`, `safe_word` and
      `probe_word` stay: each is a bounded read that gives -1 outside its
      buffer, not a byte-order helper. wedge.c's one `prg[0] | prg[1] << 8`
      is left; it does not include codescan.h.*
- [x] **`probe_byte`/`probe_word`/`probe_in_ram`** (1338–1355) are "zmem
      that returns -1 instead of dying". unquill.c's runner scans need the
      same thing and work round it with `zxmemory + (a - mem_base)`. Export
      them from one place (see §3) under a name that does not clash with
      output.c's `probe()`, which is something else entirely.
      *Done otherwise: the runner scans read zxmemory through `code_at`,
      bounded by `MEM_END`, since zxmemory is the 64K image, so only load.c
      needs these. Renamed `peek_byte`/`peek_word`/`peek_in_ram`.*
- [x] Messages go three ways: `say()` (to the game window, quiet when
      `load_quiet`), `fprintf(stderr, ...)` (338, 411, 1471, 1955; not
      quiet) and `glk_printf`. `load_t64` says ".t64 C64 Quill game loaded"
      on stderr where every other loader uses `say()`. Pick one for
      "loaded" lines and one `note()` for diagnostics.
      *Done: `note()` (unquill.c) for diagnostics on stderr, used by
      load.c and condact.c; the C64 loaders' "loaded" lines go to the game
      window as the others' do (three goldens and findcheck.txt changed by
      exactly those lines). `die`, `glk_printf` and `note` take `const char
      *` and have `format(printf)` (§8).*
- [x] `show_zx_loadscreen` ends with `fprintf(stderr, ...); exit(1)` (181),
      the only `exit()` left outside cli_glk.c; unquill.c has the same
      window-open failure. One `open_main_window()` that dies through
      `die()`.
      *Done: `open_main_window()` in unquill.c, which says so on stderr
      and calls `glk_exit()` (`die()` would print to no window).*
- [x] `C64_HEADER 0x804` (load.c 301), a bare `0x804` in `find_database`
      (1940), and in gamefix.c `C64_DB 0x0804` with `C64_HEADER 0x0805`
      (the same name, another value). Name them once in c64find.h.
      *Done: `C64_DB` in c64find.h, used by c64find.c, the loaders,
      `find_database` and gamefix.c (whose `C64_HEADER` is `C64_DB + 1`).*
- [x] Small: `parts[16]` and `held[16]` in `load_zx_tape` should use
      `TAPE_PARTS_MAX`/a named constant; `mgt_file` computes the directory
      entry address that `load_mgt` computes again (1757, 1797); the long
      comment at 826–838 describes `load_zx_tape` but sits above
      `zx_lumpsoft`. *Done: `TAPE_PARTS_MAX` (from zxfind.h's
      `ZX_TAPE_PARTS_MAX`), `zx_mgt_entry()`, and the comment went with
      `load_zx_tape` to load_tape.c.*

## 2. `cpcfind.c` (1154 lines) is no longer about the CPC

It holds `zx_quill_consistent` (the Spectrum database check, used ten times
from load.c), the CPC tape and disk search, the CP/M directory reader,
Zenobi's 128K +3 build (`z128_*`) and the TR-DOS boot unpacker
(`trd_lz_unpack`, `trd_boot_image`). It and c64find.c are also built without
`unquill.h` (each has its own `typedef unsigned char uchar`), because
`babel/quill.c` includes both headers for `cpc_file_has_quill` and
`c64_file_has_quill`. Any move or rename here has to keep that build.

- [x] **Name the layer.** There are two kinds of file in this directory:
      "finders" that take a buffer and return an image, with no globals and
      no Glk (cpcfind.c, c64find.c, and most of the tape code in load.c),
      and the interpreter. Say so in a short comment in each finder, and
      move the pure functions out of load.c into the finder layer:
      `zx_signature`, `find_signature`, `holds_signature`,
      `zx_quill_consistent`, `zx_text_starts`, `tape_block`, `tape_header`,
      the BASIC scanners, `zx_unpack`, `zx_lumpsoft`, `mf3` unpacking,
      `mgt_file`. Then a `zx_file_has_quill()` for babel comes almost free,
      and the finders can be unit-tested without a game running. *Done:
      zxfind.c's header comment says what the layer is, and all of those
      moved there with a `zx_` prefix (`zx_find_signature`,
      `zx_holds_signature`, `zx_tape_block`, `zx_tape_header`,
      `zx_basic_code_loads`, `zx_basic_chars`, `zx_tape_parts`,
      `zx_place_code` for `tzx_rebuild_custom`, `zx_mf3_unpack`,
      `zx_mgt_file`). *`zx_file_has_quill()` written 2026-12-07:* the
      tape assembly (`struct tape` and its functions) moved from
      load_tape.c to zxfind.c as `zx_tape_image()`, with the loading screen
      handed back instead of kept; `dsk_other`'s Spectrum files became
      `zx_plus3_file()` and `load_trd`'s catalogue `zx_trd_image()`; PAW's
      test is `zx_is_paw()`. Babel's quill.c dropped its own Spectrum
      scans (about 370 lines) for these and links decompressz80's
      z80snap.c for .z80, which its own decoder misread (the first block's
      page taken for the machine). Measured against findcheck.txt's 1539
      files: Babel used to agree with UnQuill on 1486, missing 48 and
      claiming 5 UnQuill rejects; now on all but the two Robyn Hode A06
      tapes, the Quill editor with an unfinished database, which Babel
      leaves out on purpose (`zx_db_fits`). On 1768 other systems' files,
      10 changed, each now as UnQuill has it.*
- [x] **Split:** `zxfind.c` (the Spectrum signature and consistency checks,
      tape walking, unpackers, +3/MGT/TR-DOS files) and `cpcfind.c` (CDT,
      AMSDOS, CP/M directory). `trd_boot_image` and `z128_*` are Spectrum
      code and go to `zxfind.c`. *Done: `zx_quill_consistent`, `img_put`
      and `trd_boot_image` moved; babel builds zxfind.c too (makefile
      `c64_objs`, Xcode babel target). `z128_*` followed later: the CP/M
      reader it uses is common_utils/dsk_image.h's, so zxfind.c includes
      that, and `cpc_dsk_find` calls `zx_z128_image()` for a +3 disk's
      entries. Its unpacker reads `zx_mf3_unpack`'s runs backwards, in
      place, so the two loops stay apart.*
- [x] **Two TZX block walkers.** `tape_block` in load.c (554–625) and the
      switch inside `cpc_cdt_find` (cpcfind.c 333–515, 183 lines, with
      `goto done`) both know the block ids 0x10–0x35 and their lengths. One
      `tzx_next(raw, len, &pos, &block)` that returns the id, the data and
      the pilot/timing fields the CPC side needs.
      *Done: `tzx_next()` in zxfind.c, with `struct tzx_block` (id,
      params, data, dlen). `zx_tape_block` reads .tap itself and calls it
      for .tzx; `cpc_cdt_find` reads the turbo timings from `params`. The
      Spectrum side now passes over 0x15, 0x19 and 0x5A blocks as the CPC
      side did, instead of stopping at them (findcheck unchanged).*
- [x] **Two masked code matchers.** `zx_code_is` (load.c 947) and `code_is`
      (cpcfind.c 1017) are the same function. With §3's pattern matcher
      there would be one. *Done: both are gone; see §3.*
- [x] **Three unpackers by hand** (`zx_unpack`, `trd_lz_unpack`,
      `z128_unpack`), plus `cpc_unrun`, `cpc_unrun_b000`, `cpc_unrun_xn`
      and c64find.c's mover/intro passes. They have nothing to share in
      their inner loops, but they do share a frame: "recognise the stub by
      a masked pattern, read its operands, run it on the 64K image with
      bounds checks". A file `unpackers.c` with one table
      `{ name, recognise, run }` would make adding the next one a local
      change, and each could have a test input.
      *Done in part, and the rest left on purpose: only the three CPC
      packers are tried the same way (`img`, the file's exec address, one
      after another), and they now are a table `cpc_unpackers[] = { name,
      run }` walked by `cpc_unpack()`. The others are each called from
      one place with their own inputs (`zx_unpack` a CODE block,
      `trd_lz_unpack` a TR-DOS entry, `z128_unpack` a stream to an end
      address, the C64 passes a PRG), so a common `{ recognise, run }`
      would be a forced fit, and a separate unpackers.c would be one more
      object in Babel's build for no sharing. They stay beside their
      finders.*
- [x] `cpc_cdt_find` at 183 lines: the per-block work (header block, data
      block, speed-lock block) wants functions as in §1's `load_zx_tape`.
      *Done: its state is in `struct tape`; `tape_sync_fix`,
      `tape_keep`, `tape_header` (returning the Colour of Magic data block
      found inside one, which `tape_block` then reads, in place of the
      `goto block`), `tape_record` and `tape_block`, with `bit_at` and
      `bytes_from_bit` for the two bit-shifted copies. `cpc_cdt_find` is
      40 lines, without a goto.*
- [x] The `W16`/`INIMG` macro pair is defined twice 40 lines apart (31–49,
      68–110) for two functions; make them static inline functions taking
      the buffer. *Done: `in_image()` and codescan.h's `le16`.*

## 3. Runner detection is spread over five files

A Quill game is a database plus a runner, and UnQuill now reads a lot from
the runner's machine code: whether it has PAUSE extras, extra nouns, a clock,
which INK form, RAM save in PAUSE, compressed text, where the system messages
are, where the C64 save routine is. Each test is a hand-written byte scan in
whatever file needed it first:

| what | where |
|---|---|
| `early_runner_sysbase`, `countdown_runner_clock`, `early_runner_clock`, `find_pause_functions`, `has_extra_nouns`/`find_extra_nouns` | unquill.c |
| `early_text_init` (Keler, Firelance packing; system message sites), `runner_has` | text.c 81–124 |
| `has_runner_inks`, `has_ram_pause`, `cpc_runner` | load.c 1479–1517 |
| `cpc_has_ink_pen` | cpcfind.c 129 |
| `c64_save_addr` | playgame.c |
| `trd_set_chars` (LD HL,nn; LD (CHARS),HL) | load.c 1842 |
| `pick_action_numbering`, `bad_action_entries` | load.c 1419–1472 |
| `strumpf_table`, `vises_detect`, `ill_present` | illustrator.c, vises.c |
| `zx_loader_stubs`, `zx_lumpsoft`, packer stubs | load.c |

- [x] **One masked pattern matcher.** The general form is already in
      `countdown_runner_clock` (a `short tick[]` with -1 for "any byte").
      `int code_find(const uchar *mem, size_t len, const short *pat, size_t
      n)` and `code_at(...)` would replace `runner_has`, `zx_code_is`,
      `code_is`, the `memcmp` loops in `has_runner_inks`, `has_ram_pause`,
      `trd_set_chars`, `zx_loader_stubs`, and the scans in unquill.c that
      index `zxmemory + (a - mem_base)` directly. Patterns become data with
      the disassembly in a comment beside them, as `early_text_init` already
      does well. *Done: `codescan.h` (header only, so babel's build of the
      finders keeps working) has `ANY`, `PAT_LEN`, `le16`, `code_at`,
      `code_find` and `code_has`. Converted: all of the above, plus
      `early_runner_sysbase`, both clock scans, `find_pause_functions`,
      `has_extra_nouns`, `cpc_has_ink_pen`, `cpc_unrun_b000`, `cpc_unrun_xn`,
      `trd_lz_*`, `trd_boot_image`, c64find.c's `c64_code_at` and playgame.c's
      `c64_save_addr`. `vises_detect` and the mf3 marker scan stay as
      `memcmp` (fixed bytes at a fixed place). findcheck unchanged.*
- [x] **`runner.c`**: move the detection functions above into one file with
      one entry, `runner_detect()`, called once after `parse_header`. Today
      the order of the calls (some in `load_*`, before the database is
      found; some in `parse_header`; `early_text_init` from `text_init`;
      `find_extra_nouns` re-reading the game file) is only visible by
      reading four files. *Done: runner.c has the sysbase, clock, packing,
      PAUSE and extra-noun scans behind `runner_detect(db)` (called from
      `load_database` between `parse_header` and `fix_known_games`), and the
      CPC traits as `runner_cpc()`, called from `runner_detect` on the
      64K image (the loaders called it until zxmemory was one). It clears
      `zx_clock`, `early_pack`, `early_dict`, `early_sys_sites` and
      `runner_wraps` first. Left where they are: the loaders' own scans
      (`trd_set_chars`, `pick_action_numbering`, packers, stubs), the
      picture engines' and `c64_save_addr`, which goes with the save
      format.*
- [x] **`find_extra_nouns` re-opens and re-reads the whole game file**
      through `infile` to look at memory below `mem_base` that the loader
      threw away. The loaders all build a 64K image first (`img`) and then
      copy the part above `mem_base` into `zxmemory`. If `zxmemory` simply
      were the 64K image for every machine (it already is for the C64, and
      `sizeof zxmemory` is 64K), `mem_base`/`mem_size` would only mark what
      is valid, `zmem` would lose its subtraction, the `p - mem_base`
      arithmetic in `find_signature`, `cpc_found`, `dsk_other` and the
      runner scans would go, `load_snapshot` would not need to read the CPC
      runner into a separate `low[]` buffer, and the re-read would not be
      needed. This is the largest single simplification open in the loader;
      it touches `zmem`, the loaders' last step, `find_signature`'s `base`
      parameter and the image dumps the tests take (check
      `run_pictures.sh` and `--dump` users first).
      *Done in two steps. First zxmemory held each byte at its own address,
      with only `[mem_base, MEM_END)` filled (`MEM_END` in unquill.h);
      `find_signature` lost `base` and `parts_add` takes the header's
      address. Then the loaders copy their whole image (the .z80 and .sna
      their RAM from 0x4000, a CPC snapshot from 0), so `runner_detect`
      reads the CPC runner itself and `struct parts` no longer keeps it;
      `find_extra_nouns` and the snapshot's `low[]` are gone. `zmem` still
      refuses addresses below `mem_base`, and -i hashes from `mem_base`,
      so the findcheck lines did not change. No test or dump read
      zxmemory by offset; babel/quill.c has its own.*
- [x] `zmem()`'s upper bound is checked for the CPC and C64 but not for the
      Spectrum (unquill.c 820), and `print_text_at` (text.c 204) repeats
      the same arch test to stop at the end of memory. With a 64K image the
      check is one comparison for all three. *Done: `addr >= MEM_END`.*

## 4. Globals: the runner's traits, and state that is never reset

The first pass decided against database and game-state structs. This is a
narrower case, which that decision did not cover.

- [x] **A `Runner` (or `traits`) struct for the quirk flags.** These are
      separate `char` globals set by detection and read by the interpreter:
      `pause_functions`, `extra_nouns`, `cpc_ink_pen`, `cpc_runner_inks`,
      `cpc_ram_pause`, `runner_wraps` (defined in text.c 57), `zx_clock*`,
      `early_counts[]`, `koi7`, `vocab_lower`, `c64_saves` (defined in
      playgame.c), and text.c's static `early_pack`, `early_dict`,
      `early_sys_sites`. As one struct:
      - `reset_database()` clears it with one assignment. Today each flag is
        cleared where someone remembered: `early_text_init` sets
        `early_sys_sites = NULL` but never clears `early_pack` or
        `runner_wraps`, so after Firelance a different part loaded in the
        same session would still be read as packed. (No game in the suite
        does that, so this is a latent fault, not a failing test.)
        *`runner_detect` now clears these; the CPC traits are still only
        set, by the CPC loaders.*
      *Done: `struct runner runner` (unquill.h, defined in runner.c) holds
      the PAUSE extras, extra nouns, wraps, the clock, the early packing
      and system message sites, and a `struct cpc_runner cpc` that the
      loaders fill and `struct parts` keeps as one member.
      `runner_detect` clears all but `cpc` with one `memset`. Left out on
      purpose: `koi7` and `vocab_lower` (the font's, set by font.c),
      `early_counts` (the database's, set by the loader) and `c64_saves`
      (a user option).*
      - `struct parts` keeps the candidate's traits with one member instead
        of three (`ink_pen`, `runner_inks`, `ram_pause`), and the next trait
        added does not need `parts_add`/`parts_end` edited.
      - `parts_in()` and `named_part()` in unquill.c, which save and put
        back `infile`, `inname`, `tape_part` and `load_quiet` around a
        whole reload just to count parts, would have less to get wrong.
- [x] **A loader that returns its result.** `parts_in`/`named_part` exist
      because loading writes the globals. If `load_game_file` filled a
      `struct loaded { uchar *img; arch; mem_base; mem_size; dbver; parts;
      part; medium; traits; loadscreen; }` and a second step installed it,
      counting a file's parts would be a call with no side effects, and
      `load_quiet` could go.
      *Measured 2026-12-06, left open:* the loaders (load*.c and the
      finders, about 3,800 lines) write `arch`, `mem_base`, `mem_size`,
      `dbver`, `tape_part(s)`, `parts_medium` and `zxmemory` directly in
      load.c, load_c64.c and load_tape.c, besides their own scans (the
      wedge files, `trd_set_chars`, `pick_action_numbering`, the load
      screen). The one caller that gains is `parts_in`, which a rewrite of
      every loader buys little for; worth doing only together with a
      change to the loaders for another reason.
      *Done 2026-12-07:* the finder work for Babel (§2) had left the
      loaders about 1,100 lines that wrote the globals in few places
      (`take_image`, `set_machine`, `parts_end`, the C64's lay-down).
      `load_file(&game, f, name, part)` fills a `struct loaded` (load.h:
      image, machine, `parts`/`part`/`medium`, loading screen, the part's
      wedge files, the message) and changes nothing else;
      `loaded_install` makes it the game's, `loaded_tell` says what was
      loaded. The loaders take a `struct loading` (file, name, part
      wanted); `parts_add` takes the candidate image instead of reading
      zxmemory. `load_quiet`, `say`, `tell_part` are gone; `parts_in` is a
      load and a free, and `named_part` no longer reloads "the game, as it
      was" when it finds no file. `wedge_wants()` (wedge.c) picks the
      part's wedge files for the loader.
      It fixed a fault: counting the parts left each counted file's
      loading screen in the global, and the tape loader keeps the first
      it sees, so the next part's file showed the screen of a file
      counted before it (For Your Thighs Only and both Quest for the Holy
      Something releases showed part 1's screen on loading part 2; their
      three walkthrough sums were re-pinned). findcheck unchanged.
- [x] **File statics with no reset.** `initgame` and `reset_database` reset
      some modules and not others. Not reset on restart or on loading the
      next part:
      - output.c: the `edge_*`, `op_word*`, `op_prev*`, `learn_*` statics
        and the learned-words table (only `pad_reset` exists). The learned
        words of part 1 stay for part 2, which is probably wanted, but then
        it should be said; the `op_*`/`edge_*` carry-over is not.
      - text.c: `lance_capital`, `early_pack` (above).
      - screen.c: `screen_pending` (828); a pending CPC screen survives a
        restart.
      - input.c: `skip_pauses`.
      - parts.c: `position_kept`, `loaded_at`, `skipped`, `returned`.
      - illustrator.c: `ill_draw_h` and the pen state; vises.c has
        `vises_reset()` and is the model.
      Give each module `xxx_reset()` and call them all from one
      `reset_session()`/`reset_game()` pair, so "what does a restart clear"
      has one answer.
      *Audited instead; nothing was stale, so no resets were added. The
      learned words are not kept across parts: `learn_words()` clears the
      table on every load. text.c's `lance_capital`, `pend_*`, `spaced`,
      `colours_set` and `filling` are per text (`expch_reset`, and
      `lance_capital` at each text's start). input.c's `skip_pauses` is
      cleared every turn. output.c's `op_*`/`edge_*`/`pad_*` and screen.c's
      `screen_pending` follow the screen and `xpos`, which a restart doesn't
      clear either, and the prompt that ends a game flushes them. The pen
      state and `ill_draw_h` in illustrator.c are set for each picture.
      parts.c's statics are about chaining parts in a session and are meant
      to outlive a restart (`returned` is "once"). The runner's own traits
      are cleared by `runner_detect` (above).*
- [x] `globals.c` is 52 lines of definitions while `c64_saves`,
      `runner_wraps`, `input_count`, `statuswin`, `cap`, `cpc_inks` and
      `font_symbols` are defined in other files. Either globals.c holds the
      shared state or it does not exist; today it is half of it.
      *Done the other way round: globals.c is now said to be the loaded
      game (memory, header, part, and the state saves, undo and restart
      copy), and each of those others is one module's own, declared
      beside its functions with the module named, which they already
      were. `mainwin` moved to unquill.c (beside `open_main_window`) and
      `load_quiet` to load.c (declared in load.h), the two that were not
      the game's.*

## 5. `output.c` (1048 lines, 53 file statics): four subsystems

- [x] **Split into three files along the static clusters:**
      - `probe.c`: `probe()`, `probing`, the nine `probe_*` values. It
        measures a message without printing it.
      - `words.c`: the learned-words hash table (`words`, `word_flags`,
        `learn_*`, `word_hash`), the exception tables `edge_words`,
        `hyphen_joins`, `hyphen_dashes`, `hyphen_keeps`, and `hyphen_join`,
        `edge_word`, `hyphen_listed`, `compass`. Its interface is small:
        `words_learn(text)`, `hyphen_join(left, right, flags)`. screen.c's
        `screen_print_prose` already calls `hyphen_join` from outside.
      - `output.c` keeps `opch32`, `opgfx`, `op_flush`, the padding tracker
        and the raw log.
      *Done: probe.c and words.c. opch32 and opgfx hand a character to
      `probe_ch()`/`probe_gfx()` first; the probing branch's glyph-run save
      is `probe_glyph_mark()`/`probe_glyph_restore()`. `edge_words`,
      `edge_word`, `edge_joins` and `learn_ch` are words.c's public names;
      the edge holding state stays in output.c. Both files are in the Xcode
      target and test/Makefile.*
- [x] **`opch32` is about 180 lines** doing, in order: probing, capture,
      hyphen holding, backspace, space and line-feed folding, wrap, padding.
      Each is a candidate for a function returning "handled". `op_flush`'s
      seven-branch chain with comma expressions wants the same treatment.
      *Done: `edge_swallow`, `edge_end_held`, `edge_hold_hyphen`,
      `op_back_over`, `op_track_words` and `op_row_end`, called in the old
      order; opch32 is about 70 lines. op_flush's chain is
      `edge_flush_hyphen`, with braces in place of the comma expressions.*
- [x] **Each cluster as a struct** (`static struct { ... } pad, edge,
      learn;`) with one reset each, per §4. `probe()` saves and restores
      five globals by hand; with `xpos`, `op_space`, `op_linefeed`,
      `op_keep_space` in one `struct column` it is one copy. screen.c's
      `status_bar` (888–903) and `laid_out` (942, 987–989) and input.c's
      `yesno` (125–127) do the same save/restore or the same
      "`xpos = 0; op_space = 0; op_linefeed = 1`" three lines: an
      `op_at_line_start()` would name it.
      *Partly done: `struct column` holds xpos and the three flags as
      `op_column_save()`/`op_column_restore()` give them, used by probe()
      and status_bar (which now puts `op_keep_space` back too; nothing in
      the suite changed), and `op_at_line_start()` names the three lines in
      screen.c and input.c. The globals keep their names, used in many
      places.* *Done:* output.c's padding and row-end statics are `pad`
      and `edge`, words.c's probe of a word is `learn`, each one struct.
      No resets were added: §4's audit found none of them stale, and
      `pad_reset` clears only what a line feed ends, as before.
- [x] **The row-join rule exists twice.** `screen_print_prose` (screen.c
      578–653) re-implements for laid-out rows what the padding tracker and
      the edge code in output.c do for a stream: "a row runs on unless a
      sentence ended with three columns to spare, or the next word would
      have fitted", then the hyphen cases. Its comment says so ("as the
      padding tracker in output.c would have"). text.c's `c64_row_wrap`
      (36–48) is a third copy of the "would the next word have fitted"
      test. One `row_runs_on(prev_len, last_char, next_word_len, cols)` and
      one `join_hyphen(...)` used by all three would stop them drifting
      apart; the suite's transcripts would catch a slip.
      *Partly done: what the three really share is `word_would_fit(word,
      spare)` (c64_row_wrap's `used + 1 + word >= 40` is its negation) and
      `ends_sentence(ch)`, inlines in display.h used by all three. The rest
      differs on purpose: the padding tracker's blank-row, CPC and
      ':'-before-lower-case cases, screen_print_prose's `fed` and
      abbreviation, so there is no one `row_runs_on`. The hyphen cases of
      screen_print_prose and op_flush's `edge_flush_hyphen` are still two;
      they differ too (a drawn letter next; the line's end, "--").*
- [x] Character-class helpers are repeated: `is_letter`, `is_word_char`,
      `lower` in output.c, an inline copy of `is_word_char` in the probing
      branch of `opch32`, `row_word`'s `isalpha(c) || c >= 0xC0` in
      screen.c (554), `lance_char`'s own test in text.c. One set in
      display.h.
      *Partly done: `is_letter`, `is_word_char` and `ascii_lower` are static
      inlines in display.h, used by output.c, probe.c and words.c (the
      probing branch's inline copy went with it). screen.c's `row_word`,
      `row_prose` and `row_hyphen` and text.c's `lance_char` use them too;
      `isalpha` there was the same test, as UnQuill keeps the C locale.*
- [x] `edge_word`, `hyphen_listed` and `compass` each loop over a
      "left|right" list with their own case-insensitive compare. One
      `list_has(list, left, right)`.
      *Done differently: they are less alike than this says. `edge_word`
      compares case for case on purpose ("EN|TER" beside "en|ters") and
      takes no `*`; `compass` has plain words. What they shared, the
      folded compare, is `lower_is()`, used by `hyphen_listed` and
      `compass`; `edge_word` says why it is not.*
- [x] `hyphen_join` returns the literal `"\x97"`; `EM_DASH` exists.
      *Done: it returns `EM_DASH_STR`, defined beside `EM_DASH` in
      unquill.h.*
- [x] `WORDS_SLOTS 16384 × WORD_MAX 40` is a 640 KB table allocated for
      every game. A string pool with 4-byte offsets would be a tenth of
      that; only worth doing with the split.
      *Done: each slot is an offset into `word_pool`, a length and the
      flags (8 bytes, 128 KB in all, the flags' own table gone); the pool
      grows by doubling from 16 KB and holds only the words learned.*
- [x] `probe_glyph_run`, `probe_set_in`, `op_space`, `op_linefeed`,
      `op_keep_space` are written from screen.c, text.c and input.c as raw
      globals. After the split, accessors or the `struct column` above.
      *Done: nothing outside output.c and probe.c writes them now.
      `op_at_column()` (status_bar) and `op_text_from_column_0()`
      (oneitem) join `op_at_line_start()` and the column save/restore;
      `op_space` and `op_keep_space` are static. `op_linefeed`,
      `probe_glyph_run` and `probe_set_in` are only read elsewhere.*
- [x] The comment "Output a character of the game's text…" is about 500
      lines above `opch32`; `//` comments in `opch32`.
      *Done: the comment is above opch32 since the split, and the `//`
      comments are `/* */`.*

## 6. `screen.c` (1003 lines): layout rules and printing mixed

- [x] **Split the row classifier from the printer.** `cell_coloured`,
      `cell_inked`, `cell_paper`, `row_coloured`, `row_blank`, `row_prose`,
      `rows_page`, `row_has_coloured_graphic`, `screen_dropcap`,
      `screen_box`, `rows_dropcap`, `screen_prose_start`, `screen_laid_out`
      and `screen_layout` (156–531) are pure functions of rows: no Glk, no
      globals but `arch` and `cap.raw`. In a file of their own
      (`layout.c`) they could be tested directly on captured rows, which is
      where most of the screen bugs in TODO.md's history were.
      *Done:* layout.c holds them, with `abbreviation`, `row_hyphen`,
      `row_word`, `row_text_len` and the row open/close helpers, declared in
      display.h. `screen_layout` takes the raw buffer, its length and the
      plain colours as arguments, so only `screen_laid_out` reads `cap`.
      `voiceover()` moved to display.h's declarations with them, which
      ends its forward declaration. screen.c is 614 lines.
- [x] **`status_print_screen` (737–821)** decides, per row, between five
      outputs (prose head, framed initial, colour picture run, drop-cap row,
      plain row, prose tail) with `r`, `prose`, `head`, `printed`, `blanks`
      all mutated in the loop. A first pass that labels each row with a
      kind (an enum array), then a second that prints runs of the same
      kind, would separate "what is this row" from "how is it drawn" and
      make the labels dumpable in the raw log.
      *Done differently:* layout.c's `screen_plan()` finds the prose head
      and tail and whether the rows are a page, and `screen_span(r, skip)`
      says what row r starts (`ROWS_BLANK`, `_BOX`, `_PICTURE`, `_DROPCAP`,
      `_PLAIN`) and where the span ends. The printer walks the spans; a
      picture that can't be drawn asks again with its kind in `skip`, which
      keeps the old fallback order. A span is decided as the loop reaches
      it rather than in a first pass over all rows, because a framed
      initial's paragraph moves where the prose tail starts.
      `rows_kind_name()` names the kinds for layoutcheck.
- [x] **`screen_row_print`'s condition** (367–371) is a five-line boolean
      with an empty statement as its body, followed by an else-chain. Name
      the predicate (`cell_in_picture(row, i, last)`).
      *Done:* `cell_in_picture(row, i, last, plain)` and
      `row_picture_end(row, n, plain)` (the loop that found `last`) are in
      layout.c, with the comment on which cells are drawn; a drawn cell
      `continue`s instead of an empty statement.
- [x] **Capture swap is written three times:** `status_begin`,
      `status_bar` (887–923) and `laid_out` (957–983) each do "save `cap`,
      zero it, set `attr`, set `on`, print, flush, free both buffers,
      restore". `capture_push(&saved)`/`capture_pop(&saved)`.
      *Done:* `capture_push`, `capture_stop` and `capture_pop` in screen.c,
      used by `status_bar` and `laid_out`; `status_end` uses
      `capture_stop`. `status_begin` is not a swap (it reuses the
      description's buffers and saves nothing), so it stays as it is.
- [x] **Per-arch attribute decoding.** `cell_coloured`, `cell_inked`,
      `cell_paper`, `plain_attr` each start with `if (arch == ARCH_C64)`;
      glyphs.c's `cell_colours` (595) decodes the same attribute byte a
      fourth way, and glyphs.c has 16 `arch` tests in all. The attribute
      byte means three different things (Spectrum FBPPPIII, C64 reverse +
      ink, CPC pen/paper). Decode once into `{ ink, paper, bright,
      reversed }` with one function per machine chosen at `text_init`, as
      `expch` already is; the predicates then have no arch tests.
      *Done differently:* `cell_look(attr)` in layout.c decodes the byte
      into `{ ink, paper, bright }` as shown (inverse or reverse swapped),
      as the machine's colour numbers, with one arch test; a function
      pointer was not worth it for two cases. `cell_coloured` and
      `cell_inked` compare a cell's look with the plain colours', so the
      C64's rule ("only a reversed cell has a paper of its own") falls out
      of the paper being the screen's. `cell_paper` is gone. glyphs.c's
      `cell_colours` takes the look and keeps only the palette lookup per
      machine. A CPC attribute never has bit 7 set (its codes touch bits
      0–5), so swapping on it is the same on every machine. `plain_attr`
      still tests arch: what the plain colours are is per machine.
- [ ] `SCREEN_COLS` (screen.h) tests `arch` at each use; a variable set
      with the decoder above.
      *Not done:* `arch` is set by every loader and by the multi-part
      loads, and probe/screen code runs before `text_init`; a variable
      would need setting in each of those places (and in layoutcheck),
      against a macro that is never wrong. Left as it is.
      *2026-12-07:* since `struct loaded`, `arch` is set in two places
      only (`loaded_install`, layoutcheck), so a variable would be easy
      now; it would still be a second copy of `arch` to keep in step,
      for no gain over the macro. Still left as it is.
- [x] `voiceover()` has a forward declaration at 178 and its body at 326;
      move it up. It is one of seven `#ifdef SPATTERLIGHT` blocks, all of
      which read a `gli_*` setting: put them in one `settings.h`/`.c`
      (`setting_graphics()`, `setting_delays()`, `setting_voiceover()`,
      `setting_slowdraw()`) so the interpreter files have no ifdefs. The
      two adjacent `#ifdef`/`#ifndef` blocks in ACT_BEEP (condact.c) become
      a `beep(pitch, duration)` in input.c.
      *Done:* settings.c has `setting_graphics()`, `setting_delays()`,
      `setting_slowdraw()` and `voiceover()` (kept by that name: layout.c
      and layoutcheck's stub use it), each with what it is outside
      Spatterlight. input.c, illustrator.c and loadscreen.c lose their
      ifdefs; ACT_BEEP calls `beep(pitch, duration)` in input.c. The
      ifdef round `garglk_set_program_name` in unquill.c stays: it is not
      a setting.
- [x] `sb_putc` silently drops the character when `realloc` fails (53).
      Every other allocation failure in the loader dies. Pick one.
      *Done:* it dies, as the loader does.
- [x] Several comments in screen.c were re-wrapped by hand and now have
      ragged lines (335–343, 570–577, 843–848). *Done:* rewrapped; the
      first moved to `cell_in_picture`.

## 7. `playgame.c` (1072 lines): five jobs

- [x] **Split:**
      - `savefile.c`: `pack_state`/`unpack_state`, the Spectrum tape-block
        format (`SAVE_FILE_LEN`), the C64 format (`c64_save_addr`, `_sum`,
        `_pack`, `_fits`, `_unpack`), `savegame`, `loadgame`, `load_part`,
        `save_file_fits`. About 350 lines with one clear interface.
      - `undo.c`: the ring, `save_undo`, `apply_undo`.
      - `meta.c`: `meta_words`, `meta_command`, `handle_meta`,
        `print_meta_help`.
      - `clock.c`: `clock_tick`, `clock_after_tape`, `clock_frames`,
        `countdown_frames` from playgame.c, the two detection functions
        from unquill.c and `clock_status` from condact.c. The clock is now
        in three files, and its statics are declared inside the undo
        comment block.
      - `playgame.c` keeps the loop, the parser and `doproc`.
      *Done:* savefile.c (with `savefile.h`), undo.c, meta.c (which also
      has `read_line` and `end_game_prompt`) and clock.c, declared in
      `play.h`. The clock's detection was already in runner.c (§3), so
      clock.c has `clock_start` (from `initgame`), `clock_tick`,
      `clock_after_tape` and `clock_status`. The part-handoff statics
      (`kept_at`, `end_at_prompt`, `player_loaded`) went with `savegame`
      and `loadgame`, behind `save_parts_reset()` and `save_part_over()`;
      `in_process_table` is savefile.c's, set by the play loop. The
      end-of-game undo is `undo_fatal_move()`. playgame.c is 386 lines.
- [x] **Undo copies the state by hand** (`apply_undo`/`save_undo` copy
      `flags`, `objpos`, `maxcar1`, `alsosee`, `fileid` field by field)
      beside `pack_state`/`unpack_state`, and it does not keep what
      `font_pack_state` keeps (the font, the capacity) or `cpc_inks`. One
      `struct GameState` snapshot function used by undo, RAMSAVE and
      restart would close that gap. (This is the narrow part of the
      `QuillState` idea that pays for itself: three callers, and one of
      them is incomplete.)
      *Done for undo, which was the incomplete one: its snapshot keeps
      the font (`zx_chars`, put back by the new `font_set_chars`) and the
      CPC's inks too. RAMSAVE and SAVE keep only what the runner's do
      (`pack_state`), on purpose, and a restart starts everything afresh
      in `initgame`, so there is no shared struct for them to use.*
- [x] **Restart is written twice:** `alsosee = 1; fileid = 255; maxcar1 =
      maxcar` and the flag clearing in `initgame` (with a literal `36`
      where `NFLAGS` exists) and again in condact.c's restart path.
      *Done:* PAUSE 12 sets `estop`, after which `run_game` calls
      `initgame`, so condact.c's three lines went. The loop is `NFLAGS -
      1`: flag 36 was never cleared, and still isn't.
- [x] **`doproc` returns 0/1/2/3** and `runact` returns the same numbers in
      `cdone`. An enum (`ACT_CONTINUE`, `ACT_DONE`, `ACT_DESC`, `ACT_END`)
      shared by both.
      *Done:* `enum run_result` in unquill.h (`RUN_ON`, `RUN_DONE`,
      `RUN_DESC`, `RUN_END`; `ACT_` was taken by the action opcodes), also
      returned by `do_get`/`do_drop`/`do_wear`/`do_remove`.
- [x] `savegame` and `save_file_fits` each have the XOR checksum loop;
      `loadgame` has the "That is not a suitable save file / Press RETURN"
      block twice; `loadgame` keeps a function-static `cancelled_at` and
      calls `glk_exit()` itself. `glk_exit()` is called from four places
      (condact.c 431, playgame.c 575, unquill.c 126, 784, 797): one
      `quit_game()` so a later "close the transcript first" has one home.
      *Done:* `save_sum` and `not_suitable` in savefile.c; `quit_game` in
      unquill.c, which `die` uses too, and nothing else calls `glk_exit`.
      `cancelled_at` stays a function static: only `loadgame` reads it.
- [x] Part-handoff state is in two files: `kept_at`, `end_at_prompt`,
      `player_loaded`, `in_process_table` (playgame.c) and `position_kept`,
      `loaded_at`, `skipped`, `retried`, `returned` (parts.c). The rule
      "when does a part end" is split between them and unquill.c's
      `run_game`. See §8.
      *Done as far as §8 goes:* the "when does a part end" decisions
      after a game are now one function, partflow.c's `after_play`.
- [x] Wedge hooks (`wedge_note`, `wedge_room`, `wedge_loaded`,
      `wedge_objects`, `wedge_inventory`) are `if (wedge...)` special cases
      inside `describe_location`, `playgame` and `runact`. If a second
      game-specific runner extension appears, a small table of hooks
      (`describe`, `list_objects`, `inventory`) would be the way; for one
      game the ifs are fine. Noted so the second one is not added the same
      way.
      *Nothing to do while there is one such game.*
- [x] Line buffers are `char line[255]` with a literal 254 cap; `*F`/`*O`
      use `NFLAGS - 1` inline. Old "v0.7.5"/"v0.4.1" change notes in
      comments can go; git has them.
      *Done:* `LINE_LEN` in play.h, read with `sizeof line - 1`; the
      version notes went. `*F` keeps `NFLAGS - 1`: flag 36 is not shown,
      as before.

## 8. `unquill.c` (840 lines) and `parts.c` (711): multi-part games

- [x] **Move the part orchestration out of unquill.c.** `run_game`,
      `load_tape_part`, `load_wanted_part`, `offer_next_part`, `open_part`,
      `parts_in`, `named_part`, `load_next_part` are half the file and all
      about parts. parts.c holds the file-name side. Suggested: `parts.c`
      keeps names and folders (pure string and directory code:
      `is_later_name_at`, `part_folders`, `next_in`, `first_in`,
      `part_files`), and a new `partflow.c` holds the kept-position state
      and the "which part next" decisions from both files and playgame.c.
      *Done, first half:* partflow.c (with partflow.h) has `run_game`
      and the "which part next" decisions: `load_wanted_part`,
      `offer_next_part`, `open_part`, `parts_in`, `named_part`,
      `load_next_part`. `reset_database`, `reload_database` and
      `load_tape_part` stay in unquill.c, which `report_parts` uses too.
      The kept-position state (parts.c's `position_kept`, `loaded_at`,
      ..., savefile.c's `kept_at`, `end_at_prompt`, `player_loaded`)
      has not moved: it is read and written by the SAVE and LOAD code
      beside it, and moving it would only export it.
- [x] `load_next_part` has the same block twice ("`!strcmp(next, inname)`
      → free, print 'Part %d on the %s is loaded', `load_tape_part`") and a
      function-static `owned`.
      *Done:* `start_part`, and a file static `owned_name`.
- [x] `run_game`'s loop mixes `break`/`continue` with `END_*` codes; a
      switch on the code with one action per case.
      *Done:* `after_play` decides (`GAME_NEW`, `GAME_UNDO`, `GAME_AGAIN`,
      `GAME_QUIT`), and `run_game` is two plain loops.
- [x] parts.c's 60-line header comment is good, and is the only place the
      whole flow is described. Keep it with `partflow.c`.
      *Done:* it stays in parts.c, with the state it describes;
      partflow.c's header points to it.
- [x] **The top-of-file comment of unquill.c is the 1996 disassembler's**
      ("Pull Quill data from a .SNA file. Output to stdout.", fixed
      addresses that no longer hold). Replace with what the file does now;
      keep John Elliott's copyright block.
      *Done:* a paragraph on what the file does, then his database notes
      without the "I have assumed" fixed addresses and guesses at the CPC's
      codes. (The copyright block is in unquill.h.)
- [x] **`glkunix_arguments[]` lacks `-c` and `-p`** (added, with `-i`), which `getopt
      "cltp:"` and `usage()` have. `usage()` does not list `.dsk`, `.cdt`,
      `.d64`, `.mgt`, `.trd` (see the format table in §1).
      *Done: `usage()` lists the formats from §1's table.*
- [x] `parse_header` interleaves `dbver ? a : b` offsets and a `++zxptr`
      step. A table of header layouts (early, C64, later:
      `{ off_nobj, off_tables, ... }`) read by one loop would also serve
      `zx_quill_consistent`, `early_layout_fits`, `early_derived_counts`,
      `zx_text_starts` and gamefix.c's `C64_RESPTAB`/`C64_OBJMAP`/`C64_TOP`,
      which each know the header offsets on their own.
      *Done:* quillhdr.h has `struct quill_header`, the offset of each
      field from the header's first byte, and `quill_header(later)`, the
      early or the later layout; it includes nothing, for Babel's build of
      zxfind.c. parse_header, `zx_quill_consistent`, `zx_text_starts`,
      `early_layout_fits`, `early_derived_counts`, `bad_action_entries`,
      cpcfind.c's `tables_sound` and `text_score`, and gamefix.c's `C64_*`
      read it. Left: the CPC's compression byte, one before `dict` (said
      so where it is read), and the PAW test at `sig + 19` in
      `find_database`, which reads PAW's font addresses, not a Quill
      header.
- [x] Small: hand-rolled `strdup`; `dec32` uses `sprintf` into 6 bytes
      (`snprintf`); forward declarations of static functions in mid-file;
      an orphan comment "Read the game file and its database." above
      `find_pause_functions`; `die`, `glk_printf`, `put_str` take `char *`
      and have no `format` attribute (add `const` and
      `__attribute__((format(printf, 1, 2)))`, which makes
      `make warnings` check every call).
      *Done:* `strdup` (four places), `snprintf`, `put_str(const char *)`.
      The forward declarations and the orphan comment went with partflow.c;
      `die`, `glk_printf` and `note` already had their `format` attributes.

## 9. `condact.c` (688 lines)

- [x] **One table per condact** `{ name, operands }` for conditions and
      actions. Today the operand counts are known in four places:
      `runact`'s cases, `act_operands`, `cond_end` (hard-codes "13 and up
      take two"), and load.c's `bad_action_entries` (1439, the same 13
      again); dump.c has the names. The table would feed all five.
      *Done:* condact.h (header only, so cpcfind.c in Babel's build can
      use it) has the `COND_` and `ACT_` enums, `cond_operands()` and
      `act_operands_of(act, ink_pairs)`, used by `cond_end`, `act_operands`,
      dump.c, load.c's `bad_action_entries` and cpcfind.c's `tables_sound`
      (its `cpc_act_operands` is gone). The names are condact.c's
      `cond_name()`/`act_name()`.
- [x] Conditions are bare numbers 0–15 in `condtrue`; actions have the
      `ACT_` enum. Give conditions a `COND_` enum. gamefix.c defines its
      own `C_AT`, `C_PRESENT`, `A_GET`… (56–58) with raw C64 numbers;
      they could come from the same place.
      *Done:* gamefix.c uses `COND_` and `ACT_C64(ACT_GET)` etc.; the C64
      numbering is the later one without AUTOG..AUTOR, so `act_map_c64[]`
      went too.
- [x] `runact` is one 360-line switch. `ACT_PAUSE` nests a 70-line switch
      on the subfunction with a `ybrk` flag: `pause_extra(n)`. RAMSAVE and
      RAMLOAD are written twice (the CPC 255/254 path at 377–383 and
      subfunction 21 at 443–449): `ram_save()`/`ram_load()`.
      *Done:* `pause_function(n, &cdone)`, `ram_save()`, `ram_load()`.
- [x] System message numbers are literals (0, 6–22, 28) except the eight
      in the `SM_` enum; flags 25–30 are numbers apart from the six named
      ones; `noun < 200` in AUTOW/AUTOR; `TURNLO + 256 * TURNHI` three
      times (`turns()`). Name them.
      *Done:* the `SYS_` enum in unquill.h, `DARK`, `NOUN2`, `NOUN3`,
      `PAUSE_FN`, `SCORE` and `turns()`. Left as numbers: clock.c's flags
      26–29 and messages 16–20, which Bajke's and the countdown runners
      use for their own ends (its comments say which), the countdown flags
      2–10 in playgame.c and wedge.c's Time Thief flags. `noun < 200` is
      `WEARABLE`.
- [x] `dbver == 0`, `dbver > 0`, `dbver < 10`, `dbver == 5` are spread
      over condact.c (10), unquill.c (11), load.c (10). The three values
      mean "early Spectrum", "C64 numbering", "later". An enum
      (`DB_EARLY = 0, DB_C64 = 5, DB_LATER = 10`) keeps the ordering tests
      working and makes them readable; predicates (`has_autos()`,
      `has_cls()`) would be better where the test is about a feature.
      *Done with the enum:* every test is `== DB_EARLY`, `> DB_EARLY` or
      `< DB_LATER`. No predicates: the feature tests are all in
      `act_opcode`, whose maps say which actions each engine has.
- [x] `fprintf(stderr, ...)` for an invalid action or condition (2 places):
      through the same `note()` as §1.
      *Done.*

## 10. `unquill.h` and the headers

- [x] **`unquill.h` is the header for twelve modules.** About 110
      prototypes in one list, with the Glk-library externs (`gli_*`,
      `gcellw`, `tempdir`) and the globals. Every .c file includes
      everything, so a change to a picture function rebuilds the loader.
      Module headers exist for five (`display.h`, `load.h`, `vises.h`,
      `c64find.h`, `cpcfind.h`). Finish the set as files are split:
      `parts.h`, `savefile.h`, `picture.h` (illustrator + vises +
      strumpf), `font.h`, `wedge.h`, `runner.h`; `unquill.h` keeps the
      types, `zmem`/`zword`, the globals and `die`.
      *Done:* one header per module: `input.h`, `settings.h` (with the
      Glk library's `gli_*`, `gcellw`, `tempdir`), `text.h`, `wedge.h`,
      `picture.h` (illustrator.c; vises.h stays its own, and the Strumpf
      pictures are static in illustrator.c), `dump.h`, `parts.h`,
      `runner.h`, `font.h`, `glyphs.h`; `play.h` took playgame.c's and
      condact.c's (`run_result`), `load.h` `fix_known_games`. `unquill.h`
      keeps the types, `die`/`quit_game`/`note`/`glk_printf`,
      `zmem`/`zword`/`dec32`, `mainwin`, the SYS_ numbers, the
      architectures and the globals. Each .c includes the headers whose
      names it uses, checked by dropping each one in turn (with
      `-Wmissing-prototypes`) and keeping those it would not compile
      without; `screen.h` is named even where `glyphs.h` or `layout.h`
      bring it.
- [x] `display.h` mixes screen.c, output.c, font.c and glyphs.c
      declarations; split with §5 and §6.
      *Done:* gone, into `screen.h` (`strbuf`, `Capture`, `screen_row`,
      the attributes, `put_*`, `status_*`, `sysmess`), `layout.h`,
      `output.h`, `probe.h`, `words.h`, `font.h`, `glyphs.h` (with
      `cpc_inks`, which glyphs.c defines) and `chars.h` (`is_letter`,
      `word_would_fit`, `EM_DASH`, ...). layoutcheck.c includes the four
      it stands in for.
- [x] `unquill.h` includes stdio, stdlib, string, ctype, stdarg, time and
      unistd for everyone; parts.c then includes five of them again.
      *Done:* `unquill.h` includes stdio (`FILE`), stddef and glk.h; each
      .c names its own, `randomness.h` and `glkstart.h` too. The system
      headers that only compiled through another's (macOS's strings.h
      brings string.h) were kept.
- [x] `clock_after_tape`'s prototype sits in the middle of the globals
      block. *Done:* it is in play.h with the clock's others.
- [x] A `make check-headers` target (each header compiles on its own), as
      the Bocfel and Magnetic passes have.
      *Done:* every ../*.h included twice, with and without SPATTERLIGHT,
      with the flags of make warnings; `make check` runs it. It found
      loaders.h using `uchar` without unquill.h.

## 11. Pictures: `illustrator.c` (1081), `vises.c` (876), `glyphs.c` (874)

- [x] **Three picture engines, dispatched twice by hand.** `picture_render`
      (1015) and `draw_location_graphic` (1031) each test `vises_detect()`,
      then Strumpfovi, then the Illustrator; `vises_location_graphic` and
      `strumpf_location_graphic` are near-copies of the Illustrator tail
      (open window, render, set height, layout, blit). One
      `struct picture_engine { detect, render(loc, scr), height }` and one
      display path. Strumpfovi's renderer (853–1010) then moves to its own
      file, as vises.c is, and illustrator.c is the Illustrator plus the
      shared window code — or better, the window code (`pic_*`, 488–740)
      becomes `picwin.c` and each engine is pure "location → 6912-byte
      screen".
      *Done:* picwin.c has the window code, the FLASH and one
      `engines[]` table of `{ detect, render, height, framed }` (Vises,
      Strumpfovi, then the Illustrator as the default), which
      `picture_render` and `draw_location_graphic` both walk. Strumpfovi
      is strumpf.c; illustrator.c is the Illustrator alone, drawing into a
      screen it is handed (illustrator.h). `framed` keeps Strumpfovi's
      frame up at a location without a picture, as before.
- [x] `ill_render` is 129 lines of one switch; fine as an opcode
      interpreter, but its pen state is twelve file statics (97–104) that a
      `struct pen` would let `ill_render`'s recursion save and restore
      explicitly.
      *Done:* `static struct pen pen`, cleared with one `memset` per
      picture; the GOSUB scale (`ill_sc`) is its `sc`, the one field a
      GOSUB saves and restores (the rest carries on, as on the Spectrum).
- [x] vises.c keeps `static uchar vm[0x10000]`, a private 64K copy of
      memory, because `zxmemory` starts at 0x5C00. With §3's 64K image it
      could work on a copy only when it needs to write.
      *Done, the copy kept:* the engine writes the screen, PICNUM (0x5B23)
      and its state block (0xFFBE), all inside the game's memory, where a
      save or findcheck's memory hash would see them; copy-on-write would
      need a dirty map to save a 48K memcpy per picture. `load_memory` is
      one `memcpy` from the 64K image now, and the comment on `vm` says
      why it is a copy.
- [x] **glyphs.c is two files joined by `#ifdef SPATTERLIGHT … #else …
      #endif`** (160–836): the real drawing code and six stub functions
      for the CLI build. Put the stubs in `cli_glk.c` or a `glyphs_stub.c`
      listed in the test Makefile, and the `#ifdef` goes. Also separate:
      glyph shapes → Unicode (`glyph_rows`, `line_rows`, `rows_uni`,
      `glyph_uni`, `glyph_ascii`; pure), the image cache (`glyph_path`,
      `dropcaps[]`, `colour_memo[]`, the BMP writer `put16`/`put32`), and
      colours (`cpc_colour`, `cpc_inks`, `cpc_set_ink`, `C64Palette`,
      `cell_colours`), which belong with §6's attribute decoder.
      *Done:* four files. glyphs.c (577) is the pictures, all of it inside
      `#ifdef SPATTERLIGHT`; glyphs_stub.c the six stubs inside
      `#ifndef SPATTERLIGHT`, so the Makefile's wildcard needs nothing;
      glyph_shapes.c the shapes (`glyph_rows`, now in glyphs.h, the
      Unicode and ASCII stand-ins); colours.c and a new colours.h the
      palettes, `cpc_inks`, `cpc_set_ink`, `cpc_inks_reset` and
      `cell_colours`, which uses layout.c's `cell_look`. `cpc_inks` was
      only defined with SPATTERLIGHT, so a build without it didn't link;
      it does now. The image cache stays in glyphs.c, the one user.
- [x] Three FNV-style hashes: `fnv1a` (gamefix.c 114), `logic_hash`
      (parts.c 233), `memo_mix` (glyphs.c 498), plus `word_hash` in
      output.c and `fnv` in cli_glk.c. One `fnv1a(const uchar *, size_t)`
      in a shared place for the first three.
      *Done:* `fnv1a(h, p, n)` and `fnv1a_byte(h, b)` from `FNV1A_BASIS`,
      inline in unquill.h, for gamefix.c (`mem_hash`), parts.c's
      `logic_hash` and unquill.c's -i hashes (which had `fnv1a_more`).
      `memo_mix` and cli_glk.c's `fnv` are 64-bit, and the latter feeds
      the pinned picture hashes, so they stay; `word_hash` is gone.

## 12. `gamefix.c`, `text.c`, `font.c`, `wedge.c`, `dump.c`

- [x] **gamefix.c: the fix data is most of the file** (roughly lines
      215–470). Move the tables to `gamefix_data.h` (or one `.inc` per
      game), leaving the 80 lines of mechanism readable. The two tables
      (`additions[]` for C64 response entries, `fixes[]` for bytes) could
      be one: a fix is a hash plus a list of byte patches plus an optional
      list of new entries. `fix_bytes` re-reads `maxcar` after patching
      because the header was parsed first; calling `fix_known_games`
      before `parse_header` (it only needs `zxptr`, and `objmap` for the
      C64 hash range) would remove that special case.
      *Done:* the data is gamefixes.c, one `game_fixes[]` of `struct
      game_fix` (gamefix.h): machine, header, hash end, hash, bytes, and
      entries to add. The two C64 games are hashed from `C64_DB` to their
      objects' words like the rest (the end now fixed in the table).
      `fix_known_games` runs before `parse_header`; `add_entries` reads the
      header's fields itself, and the `maxcar` re-read is gone.
- [x] gamefixes.c's header comment says "TODO.md lists them" for the games
      left unrepaired; keep that true when TODO.md is next tidied.
      *True as of 2026-12-06: TODO.md's "Releases that a few bytes put
      right" names The Globe and Forest of Shadows as left alone. A
      reminder for whoever next tidies TODO.md, not work to do now.*
- [x] **text.c: the Spectrum decoder's state** (`pend_code`, `pend_left`,
      `pend_value`, `spaced`, `colours_set`, `filling`, 376–386) plus
      `lance_capital` as one struct reset by `expch_reset`.
      `expch_spectrum` is an if-chain on the code with the pending-operand
      logic in front; the pending part is its own function.
      *Done:* the six are the fields of one `static struct { ... } zx`,
      which `expch_reset` clears; `zx_pending` takes the value of a
      colour code or TAB. `lance_capital` went to earlytext.c, set by
      `lance_start`.
- [x] text.c's early packers (Keler, Firelance; 50–188) are a
      self-contained 140 lines that could be `earlytext.c` with the system
      message sites, leaving text.c as the three decoders.
      *Done:* earlytext.c (earlytext.h) has `keler_entry` and Firelance's
      `lance_*`, with `lance_start` for what `print_text_at` set by hand;
      they print through text.c's `text_char`, the chosen decoder. The
      system message sites stay in `sysmess_text`: eight lines that need
      `print_text_at`.
- [x] `clrscr()` lives in text.c (268); it belongs in screen.c.
      *Done:* after `screen_flush`, declared in screen.h.
- [x] `sysmess_text` walks the messages from `sysbase` with a bare
      `while (0xFF - zmem(addr++) != 0x1F)` (262) that has no end-of-memory
      stop on the Spectrum, where `print_text_at` has one for the other
      machines. See §3 on `zmem` bounds.
      *Done:* the walk stops at `MEM_END` and prints nothing, as
      `print_text_at` does, where it died in `zmem` before.
- [x] font.c mixes three things: the Spectrum font state (CHARS, PAUSE
      7/8, save state), recognising accented letters from glyph bitmaps
      (`mark_blobs`, `mark_kind`, `letter_marked`, `rows_letter`,
      `rows_quote`; pure, 230–470), and the KOI-7/Unicode mapping
      (`charset_detect`, `char_uni`, `uni_char`). The recogniser is the
      kind of code that wants a table-driven test of its own.
      *Done:* accents.c (accents.h) is the recogniser with no state:
      `accent_letter(glyph, font)`, given the game's `ACCENT_BASES`
      letters (it has the ROM's itself), and `accent_quote(glyph)`.
      charset.c (charset.h) has `koi7`, `vocab_lower`, `charset_detect`,
      `char_uni` and `uni_char`, asking font.c through the new
      `font_starts_own()` and `font_redefines(ch)` (which also replaces
      four "unlike the ROM's" memcmps). font.c keeps the fonts and the
      `glyph_letter`/`font_letter` wrappers. The test is `make
      accentcheck` (in `make test`): test/accentcheck.c links accents.c
      alone and re-reads `accents/glyphs.txt`, every distinct glyph the
      walkthroughs gave the recogniser (4881, 123 fonts, ~160 of them
      letters or quotes) with what it made of them. `make
      accent-collect` gathers it again through `UNQUILL_ACCENTLOG`
      (font.c's `accent_log`).
- [x] dump.c is small and fine; it would use §9's condact table.
      *Done with §9.*

## 13. Tests and build

- [x] `test/Makefile` lists `SRC` by hand; each split above adds to it and
      to the Xcode project. A `$(wildcard ../*.c)` minus `cli_glk.c` would
      keep the CLI build in step; the Xcode side stays manual.
      *Done:* `SRC := $(filter-out ../cli_glk.c,$(sort $(wildcard ../*.c)))`.
- [x] The finder layer (§2) has no direct tests: everything is tested
      through whole games. With the finders free of globals, a small
      `findcheck` (like Scott's formatcheck) could run each loader over the
      manifest and print `arch base size dbver parts` per file, which is
      much faster than the walkthroughs and pins exactly what the loader
      refactors in §1–§3 must not change. **Do this first**: it is the
      safety net for the three largest items.
      *Done:* `unquill_cli -i` prints, per part, the machine, `mem_base`/
      `mem_size`/`dbver`, the header, the runner traits and FNV-1a hashes
      of the memory (by address) and the loading screen; `findcheck.sh`
      runs it and `-t -p N` (dump sha256) over every game file under
      `games/` and `games-nonquill/` (1539 distinct files, ~25 s) against
      `test/findcheck.txt`. `make findcheck`, `make findcheck-update`;
      part of `make test`.
- [x] Likewise a `layoutcheck` for §6: feed captured raw rows (the raw log
      already has "begin"/"screen" marks) to the row classifier and print
      the kinds.
      *Done:* the raw log has no attributes or graphics, so
      `UNQUILL_LAYOUTLOG` (screen.c's `layout_log`) writes each screen laid
      out as `cap.raw` in hex, with the machine, plain colours, C64 paper,
      VoiceOver and each graphic's `glyph_uni`. `make layout-collect` runs
      the walkthroughs with it and `layoutcollect.py` keeps, per game, one
      screen for each sequence of row kinds: 3878 of the 7412 distinct
      screens, in `test/layout/screens.txt` (3.3 MB). `test/layoutcheck.c`
      links layout.c alone, with stubs for what it reads, and prints each
      screen's rows labelled `prose`/`blank`/`box`/`picture`/`dropcap`/
      `plain` (`+` for a span's later rows) against `layout/spans.txt`, in
      0.1 s. `make layoutcheck`, `make layoutcheck-update`; part of `make
      test`. `rows_set_in` moved from probe.c to layout.c for it.
- [x] `run_tests.sh`, `run_walkthroughs.sh` and `run_pictures.sh` (138,
      210, 210 lines) share their manifest reading, game lookup and
      parallel-job code by copy. One `lib.sh` sourced by the three.
      *Done:* test/lib.sh has `sums`/`sha`, `tab`, the `jobs` default,
      `list_game_files` (the folders or $UNQUILL_GAMES or games/, as
      absolute paths, so a relative folder now works for run_tests.sh
      too), `find_game` and `collect_games`. findcheck.sh sources it as
      well. The four scripts are 538 lines, from 704, plus lib.sh's 72.
- [ ] cli_glk.c (678 lines) is a Glk stub written for this interpreter.
      Scott, Plus, Taylor and Bocfel have their own. Out of scope here, but
      a shared headless Glk in `common_utils/test` would remove about 600
      lines from each.

## Suggested order

1. `findcheck` and `layoutcheck` (§13): the nets for what follows.
2. The pattern matcher and `runner.c` (§3), with the `Runner` traits struct
   and module resets (§4). Small, removes real duplication, and fixes the
   stale-flag fault.
3. `zxmemory` as a 64K image (§3). Decide this before splitting load.c,
   since it deletes code that would otherwise be moved.
4. Split load.c and cpcfind.c into the finder layer (§1, §2).
5. Split output.c and share the row-join rule (§5); then screen.c (§6).
6. playgame.c/unquill.c/parts.c regrouping (§7, §8) and the condact table
   (§9).
7. Headers (§10), pictures (§11), the rest (§12) as the files are touched.
