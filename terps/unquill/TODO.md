# UnQuill: code structure TODO

Findings from a read-through of the code on branch `quill` (2026-12-01, at
d46395032). Line numbers are from that commit. The items are ordered roughly
by how much they would help. Do the "Safety net first" items before any of the
moves, so that each later step can be checked for unchanged output.

## 0. Safety net first

- [x] **No tests or check target.** Done: `test/Makefile` builds
      `test/unquill_cli` (the interpreter on `cli_glk.c`, with SPATTERLIGHT,
      so pictures, glyph images and beeps show up as hashes) and
      `make -C test check` runs `test/run_tests.sh`. `test/manifest.tsv`
      pins 15 games by sha256 (`.sna`, `.z80`, `.tzx`, `.t64`; early and
      later databases; Illustrator games; a Swedish game; fonts; beeps) and
      holds the sha256 of each transcript. The games are looked for in
      `$UNQUILL_GAMES` or in `test/games/`, which git ignores and
      `make -C test collect FROM=folder` fills; `make -C test update`
      rewrites the transcript hashes.
      Two CPC games are pinned too: The Big Sleaze side A (`.cdt`,
      compressed text) and Lords of Magic (`.dsk`).
      Gaps: the part-2 games
      (`vbc2`, `robin2`, `sleaze2`) stop at their request for the part-1
      position. Seeding the run folder with a saved position would let them
      play on.
- [x] **The CLI build recipe in `cli_glk.c:9-21` is stale.** Moved into
      `test/Makefile`. The `cli_glk.c` header now describes the harness.
- [x] **Build with `-Wall -Wextra` in that target.** `make -C test warnings`
      compiles every source with `-Wall -Wextra -Werror`, with and without
      SPATTERLIGHT; `make check` runs it first. The 6 warnings are fixed
      (`initgame()` lost its unused `zxptr`).

Found while making the goldens:

- [x] **Shore Leave (`Shore Leave.tzx`, 2007) died with "Invalid address
      requested"** at its first ANYKEY. Its tape leaves the UDG system
      variable at 0, so the early database's system messages were looked
      for at 0x00A8. The read below `mem_base` longjmped into the "later
      game" retry, which then failed too. An early database's UDGs sit at a
      fixed 0x3DE bytes before its header, so that is the fallback now. It
      has its own script.

## 1. Split `unquill.c` (2773 lines, about eight unrelated jobs)

- [x] Done. `unquill.c` keeps `glk_main`, `zmem`/`zword`/`dec32`, startup
      and argument handling, `die`/`glk_printf` and the transcript toggle
      (554 lines). The rest moved, unchanged but for `static`:

      | File | Contents |
      |---|---|
      | `load.c` (+ `load.h`) | `load_z80`, `load_tzx`, `load_t64`, `zx_signature`, `early_layout_fits`, `show_zx_loadscreen` |
      | `screen.c` | description capture, `screen_row` layout, `status_begin`/`status_end`, `message()` |
      | `font.c` | the game's character set: `font_init`, `select_font`, `font_rows`, `font_glyph` |
      | `glyphs.c` | the TIFF writer, glyph/drop-cap/colour-cell pictures and their non-Spatterlight stubs |
      | `output.c` | `opch32`, `opgfx`, the `pad_*` padding tracker, `probe()`, `sysmess_has_letters` |
      | `input.c` | `do_pause`, `getch`, `myreadline`, `input_count` |

      What the display files share (capture state, `screen_row`,
      `SCREEN_COLS`, the font symbols, `draw_colour_cells`) is declared in
      `display.h`. The `gli_*` settings are declared once in `unquill.h`,
      as is `die()`. The `.sna`/CPC/VICE branch is still in `glk_main`; it
      moves to `load.c` with the §3 split.
- [x] `tables.c` is now `text.c`. Its `#if 0` `listgfx` is still there
      (see §2).

## 2. Globals and the header

- [x] The globals are defined in `globals.c`. `unquill.h` keeps one
      commented `extern` list, grouped as the database header and the game
      state, with `TURNLO`…`NUMCAR` written once. The `QuillDB`/`QuillState`
      structs are left for the steps that need them: `parse_header` (§3) and
      the state copying (§4).
- [x] The disassembler leftovers are gone: the `list*`/`op*` prototypes,
      `inform_src`, `zcode_binary`, `copt`/`gopt`/`mopt`/`oopt`, `ofarg`,
      `verbose`, `indent`, `comment_out`, the `skip?` flags, `outfile`,
      `ucptr`, `mem_offset`, the unused `NIL`…`PLC` macros, and the `#if 0`
      `listgfx` (`illustrator.c` is the Illustrator reference). `nobeep` was
      never set, so it went too. `found`, `running` and `snapid` are locals
      of `glk_main`.
- [x] `static` now: `ffeq`, `cplscmp`, `matchword`, `doproc` (playgame.c),
      `expdict` (text.c) and `usage`. `autobj`, `listat`, `condtrue`,
      `runact` and `dec32` are used in a second file, so they stay exported.
- [x] The `draw_dropcap` comment is back on its own line.
- [x] `_POSIX_SOURCE` is gone, and with it the hand-written `mkstemps`
      declaration.
- [x] `VERSION`/`BUILDDATE` are gone. `usage()` names the formats UnQuill
      reads, and returns FALSE from `glkunix_startup_code` instead of
      calling `exit()`. The `-r` option, which did nothing, is gone.
- [x] The `gli_*` settings, `gcellw`/`gcellh` and
      `gli_add_resource_from_path` are declared once, in `unquill.h`.

## 3. `glk_main`

- [x] `glk_main` opens the window, then calls `load_game_file()` (load.c:
      by extension, with the .sna/CPCEMU/VICE reader now `load_snapshot()`),
      `find_database()` → `zxptr` (which also decides early or later),
      `parse_header(zxptr)` and `run_game()`. Two nested loops replace the
      `goto resume`. `parse_header` fills the globals: a `QuillDB` struct
      would touch every file for little gain, so it was left out.
- [x] **The setjmp/longjmp retry is gone.** Once Shore Leave was fixed
      (§0), no game in the suite took it. It could also restart a game
      mid-play with no message. An out-of-range `zmem()` is now a plain
      `die()` on every arch. `-l` still forces a later read.
- [x] The two signature scans are one `find_signature(mem, base)`, which
      reads the flat memory directly.
- [x] The duplicate "reads as an early game" comment is gone.
- [x] `read_whole_file()` does the fstat/malloc/fread for the .z80, .tzx
      and .T64 loaders. A failed .sna read is a `die()`, not `perror` +
      `exit`.
- [x] `playgame()` takes no argument; it uses `proctab`/`resptab` (from §6).

## 4. Game state copying: one shape, four copies — done

The state was copied in four places (undo, SAVE/LOAD, RAMsave and
initgame), each naming the sizes again.

- [x] The sizes have names in unquill.h: `NFLAGS`, `NOBJPOS`, `SAVE_OBJS`
      (the slice of object positions the original save format keeps) and
      `STATE_LEN`.
- [x] `pack_state()`/`unpack_state()` write and read that slice; SAVE, LOAD
      and RAMSAVE share them. RAMSAVE's "one is saved" byte at
      `ramsave[0x100]` is now its own `ramsaved`. The save file comes out
      byte for byte as before.
- [x] **Bug:** `savegame()` could `fclose` its stream twice. Saving and
      loading now go through `glk_stream_open_file` on the fref, so the
      stream is closed once, and the `#if 0` stdin prompts, `filename[255]`
      and `glkunix_fileref_get_filename` are gone. cli_glk.c has real file
      streams on fixed names for this.
- [x] Undo keeps its snapshots in a fixed ring of `MAX_UNDOS` instead of a
      malloc'd list that was walked to drop the oldest (the §6 item).
- [x] The bugsy1 script now moves between `#save` and `#restore` and looks
      after, so a restore that does nothing changes the transcript. (Before,
      the suite passed with saving broken.)

## 5. Condacts (`condact.c`) — done

- [x] `runact` used `goto`s into other cases (AUTOG → GET and so on).
      `do_get`, `do_drop`, `do_wear` and `do_remove` now serve both the
      plain and the AUTOx forms.
- [x] **Bug:** AUTOW and AUTOR with a noun that is no object read
      `objpos[255]`, one past the end. They now answer as AUTOG and AUTOD do
      (system message 8).
- [x] The opcode arithmetic at the top of the loop is now `act_map_early[]`
      and `act_map_c64[]` over an `ACT_` enum. (It was checked against the
      old arithmetic for every byte: they differ only for bytes 246-254 in
      early and C64 games, which used to wrap round to INVEN, QUIT and so on
      and are now invalid actions.) Early games have no CLS either.
- [x] The shifted system message numbers are `sysmess_id(SM_…)` over a table
      for each version.
- [x] `LOC_DESTROYED`, `LOC_WORN`, `LOC_CARRIED` and `is_carried_or_worn()`
      in unquill.h.
- [x] PAUSE 13 ends through `glk_exit()`; ANYKEY's `fflush(stdout)` is gone.
- [x] `EQ`/`GT`/`LT` read their two bytes with `++ccond` like the rest.

## 6. The play loop (`playgame.c`) — done

- [x] `playgame()` is now a short loop over `describe_location()`,
      `tick_flags_on_describe()`/`tick_flags_each_turn()` (with the flags'
      meanings in a comment), `read_command()`, `handle_meta()` (which
      returns `LINE_PARSE`, `LINE_AGAIN` or `LINE_LEAVE`) and `try_move()`.
      The commented-out `if (verb < 20)` block is gone.
- [x] One `read_line()` answers the `*F`/`*O` diagnostics, at the end-game
      prompt too (it used to skip those lines without answering them).
- [x] `meta_command(line, allow_bare)` replaces `is_undo_command`, and
      `#help` is printed from the `meta_words` table, aliases in brackets.
- [x] The undo history is a fixed ring (done in §4).
- [x] `matchword()` copies up to four characters, pads them and skips to the
      next word; `vocab_word_is()` replaces `cplscmp`. It still looks up a
      run of spaces as a word of four spaces, as before.
- [x] `initgame`/`playgame` no longer take `zxptr` (done with §3).
- [x] `sysmess()` moved to text.c beside `oneitem()`; both print through
      `print_text_at()`. **Bug:** in early games, system message 0 started
      one byte early, at the last row of the last UDG. In Sub Sunk that byte
      happens to print nothing; in a game where it decodes to a character,
      "Everything is dark" would have had a stray one in front.

## 7. Output pipeline — done

- [x] The capture state is one `Capture cap` (display.h): `on`, the `text`
      and `raw` buffers, `glyphs` and `attr`. `message()` saves it, prints
      into a fresh one and puts it back. `probe()` still saves its four
      values by hand; a struct for four ints bought nothing.
- [x] One `strbuf` type with `sb_putc()` replaces `cap_putc`/`raw_putc`.
- [x] `opch32`'s `#if 0` exact-column branch is gone.
- [x] The wrap column is `SCREEN_COLS - 1` in `opch32` and `opgfx`.
- [x] `text_init()`, after the header is read, chooses `expch_spectrum`,
      `expch_cpc` or `expch_c64` and the terminator. The decoders lost the
      `ushort *n` parameter, which nothing ever read.
- [x] `clrscr()`'s commented-out debug line is gone.
- [x] `die()` and `glk_printf()` use `vsnprintf`.
- [x] `expch_c64` masked with 0x7F before testing for 127, so its "(c)"
      branch could not be reached. Blizzard Pass's print routine ($9AE1,
      disassembled in Ghidra from a VICE RAM dump) masks with 0x7F and draws
      only 0x20-0x5F: 127 and 0xFF draw nothing, as a patched location text
      showed in VICE. `expch_c64` now does the same, with 0x0D/0x8D as a
      line end and 0x9D (not 8) as cursor left. `expch_cpc` prints 127 as
      `opch32(0xA9)`, as the Spectrum does; no CPC game in the corpus has it.
      (Since replaced: see the CPC section.)

## 8. Input and events — done

- [x] `wait_for_input(&ev, timer_ends)` is the one `glk_select` loop:
      Arrange/Redraw relay the pictures out, a timer tick flashes them or,
      for `do_pause`, ends the wait. `do_pause`, `getch` and `myreadline`
      call it.
- [x] `input_count` is documented at its definition in input.c and only
      `player_chose()` there adds to it, from `myreadline` and `yesno`,
      which moved from playgame.c to input.c.

## 9. Smaller notes — done

- [x] Indentation is one style: four-space steps, a tab for each eight
      columns, Allman braces (`.clang-format`; `.clang-format-ignore`
      leaves out zx_rom_font.h and test/). The pass took only clang-format's
      leading indentation and kept each line's inner spacing, so tabs before
      trailing comments and aligned tables stay; with all whitespace removed
      every file is the same as before it.
- [x] Skipped: `uchar`/`ushort` stay; `<stdint.h>` would touch every line
      and change nothing.
- [x] README starts with a section on this build: what it reads, the #
      commands, where the tests are, and that the manual page's disassembler
      options are gone.

## CPC tapes and disks — done

- [x] `.cdt` (TZX blocks) and `.dsk` (standard and extended, data, system
      and +3 formats) images load: the database is found in the AMSDOS
      file loaded at 0x0898 or 0x0E48 and runs from 0x1BD1. Of 163 CPC
      images in the corpus, 120 load.
- [x] `expch_cpc` follows the runner's print routine (Lords of Magic
      0x1981, Flook 0x1938): codes 0-9 set pen, paper and inverse, 0x0D
      ends the line, 0x14 pads the row, other codes below 0x20 move left.
      Codes above 164 are dictionary entries only in a compressed game,
      whose dictionary starts with 0x80 (The Big Sleaze's runner, 0x1742);
      elsewhere they are the CPC's graphics, drawn from the 6128 ROM's font
      (`cpc_font.h`).
- [x] The CPC's games pad every row by hand; the padding tracker ends a
      padded row only at the end of a sentence there. A message left
      mid-row ends its line before the prompt, which on the CPC starts with
      a row of spaces.
- [ ] Not done: pen and paper colours, user-defined characters (Sub
      Sunk's pictures), and the images that do not load: Dracula, Wolfman,
      the Rod Pike sets, Prison Blues, The Prisoner/El Prisionero, Mansion
      Kali, Torreoscura, the French cracks with the database at 0x0040,
      Robin of Sherlock's `.dsk`, some magazine compilations. The +3 Zenobi
      disks are left out on purpose.

## Spectrum tapes, +3 disks and early runners — done

- [x] `.tap` images load: the blocks of a `.tzx` without the block ids,
      a header being a 19-byte block with flag 0.
- [x] Spectrum +3 `.dsk` images load: each PLUS3DOS CODE file is placed at
      its address, and a file with no header (Corporal Stone's) as a
      headerless tape block is.
- [x] Bajke (English, Croatian and Slovenian): an early runner with system
      messages from sysbase and a clock. TURNS draws its status line
      (day, time, turns, score) in a one-row grid window at the top. The
      Slovenian release's longer system messages overwrite the signature,
      so the database is found from the runner's `LD DE,sig` (0x6775).
- [x] A backspace prints nothing and moves the column back; the early
      runners' cursor system message (28) is not printed.
- [ ] Not done: the Zenobi +3 disks (April 7th, Behold Atlantis, A Serpentine
      Tale, Bulbo, Curse of Calutha, Deek's Deeds) and Behind Closed Doors
      5 and 6 (disk and tape). They run a 128K runner that pages the game
      in from banks their own loaders lay out; their tapes and snapshots,
      where there are any, load. Bugsy's `.tap` is a repacked turbo tape;
      its `.tzx` loads. Side-2 and data tapes (Bored of the Rings, Bulbo,
      Cuddles, Astrologer's Crown, Harvesting Moon) hold no runner. Also
      failing: AMIGAAD, Beatle Quest's `.tzx`, Crystal Quest and A Tangled
      Tale (Pocket Money), Countdown, BROOK.Z80, Ayforia Kingdom's Russian
      `.tap`, and every `.mgt` and `.trd`.
