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
      `$UNQUILL_GAMES` or `~/Downloads`; `make -C test update` rewrites the
      transcript hashes.
      Gaps: no CPC game (no CPC snapshot to hand), and the part-2 games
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

## 5. Condacts (`condact.c`)

- [ ] **`runact` is a 330-line switch that uses `goto` into other cases**
      (`AUTOG` → `get0001`, and so on). Pull out `do_get(obj)`,
      `do_drop(obj)`, `do_wear(obj)` and `do_remove(obj)`, so that `GET`/`AUTOG`
      both call them. The `goto`s then go away, along with the "WARNING:
      contains gotos" comments.
- [ ] **The opcode translation is done by arithmetic at the top of the loop**
      (`condact.c:34-39`: `+9`, `=17`, `++`, `+4`). Replace it with one
      remap table for each database version
      (`static const uchar act_map_early[]`, `act_map_c64[]`), and give the
      opcodes an enum (`ACT_INVEN`, …, `ACT_BEEP`) in place of bare case
      numbers with comments.
- [ ] **System message numbers are shifted inline** as `sysmess(25 + (dbver
      ? 3 : 0))` in ten places, and as `19 + (dbver ? 2 : 0)` for SCORE. Write
      a `sysmess_id(SM_CANT_CARRY)` lookup, or an enum with a per-version
      table, as for the opcodes.
- [ ] Object locations 252, 253 and 254 are magic numbers throughout
      condact.c and playgame.c. Name them `LOC_DESTROYED`, `LOC_WORN` and
      `LOC_CARRIED`, and add `is_carried_or_worn()`.
- [ ] `PAUSE` subfunction 13 calls `printf` + `exit(2)` (`condact.c:200`),
      which bypasses Glk. Use `glk_exit()`. `ANYKEY` calls `fflush(stdout)`
      before `getch()`, a leftover from the stdio version.
- [ ] `condtrue`: the cases are one-liners that differ only in operator;
      that's fine. Fix only `EQ`/`GT`/`LT`, which advance `ccond` in a
      different style (`ccond+1`, `ccond+2`, `+= 2`) from the rest
      (`++ccond`).

## 6. The play loop (`playgame.c`)

- [ ] `playgame()` is 220 lines, with the meta-command switch inlined as a
      block holding a `leave` flag. Pull out:
      - `describe_location()`, the picture plus `status_begin`…`status_end`;
      - `tick_flags_on_describe()` / `tick_flags_each_turn()` for the flag
        2-10 decrements, which have magic numbers and are scattered across
        two places;
      - `read_command()`, the prompt plus the `*F`/`*O` diagnostics;
      - `handle_meta(line)`, which returns continue, leave or parse;
      - `try_move(verb)` for the connection-table walk.

      The commented-out `if (verb < 20)` block can go.
- [ ] The `*F`/`*O` diagnostics loop is written twice (`playgame.c:248` and
      `527-534`); the end-game one only skips the lines. Use one helper.
- [ ] **`is_undo_command` and `meta_command` parse the same syntax twice**
      (`playgame.c:131` and `186`). Make `is_undo_command(line, bare)` call
      `meta_command` (with an `allow_bare` flag).
- [ ] **The comment on `meta_words` claims that the table "also drives the
      #help listing"**, but `print_meta_help()` is a separate hard-coded list.
      Add a help string to each table entry and loop over it, or fix the
      comment.
- [x] **The undo history is a linked list.** (Done in §4.) Trimming its oldest entry walks
      the whole list on every turn once it is full (`playgame.c:91-98`). A
      fixed ring of `MAX_UNDOS` structs needs no malloc and no walk.
- [ ] `matchword()` decrements and then re-increments `*wordbeg` to "not
      consume" a space, and its last `return 0xFF` cannot be reached. Rewrite
      it as "copy up to 4 chars, pad, skip to the next word". `cplscmp`
      could be a loop.
- [x] `initgame`/`playgame` no longer take `zxptr` (done with §3).
- [ ] `sysmess()` for dbver 0 duplicates `oneitem()`'s decode loop. It
      differs only in how it finds the start, skipping N messages instead of
      a pointer table. Write `print_text_at(addr)`, which both call.

## 7. Output pipeline

- [ ] **Capture state is a set of file-static variables** (`status_capture`,
      `capbuf`/`caplen`/`capcap`, `rawbuf`/…, `cap_glyphs`, `cap_attr`), and
      `message()` saves and restores all ten by hand (`unquill.c:2392-2444`).
      Gather them into a `Capture` struct. `message()` then becomes "push a
      fresh capture, print, pop". `probe()` does the same for `xpos`,
      `op_space`, `op_linefeed` and `cap_attr`: the same pattern again.
- [ ] `capbuf` and `rawbuf` each have their own grow-and-append function
      (`cap_putc`/`raw_putc`). Write one `strbuf` type with `sb_putc`.
- [ ] `opch32` keeps the original exact-column output in an `#if 0` branch
      (`unquill.c:2549`). Delete it; git has it.
- [ ] The wrap columns are hard-coded as `31`/`39` in `opch32`
      (`unquill.c:2589-2590`) and as `31` in `opgfx` (`2661`), even though
      `SCREEN_COLS` exists. Use `SCREEN_COLS - 1`.
- [ ] `expch` dispatches on `arch` once per character, to
      `expch_cpc`/`expch_c64`, which take an unused `n`. A function pointer
      set once at load time would remove the checks and the unused
      parameter.
- [ ] `oneitem` has a commented-out `cch = ~term` and a terminator chosen by
      arch (`0x1F` on the Spectrum, 0 elsewhere). Make the terminator part of
      the per-arch text decoder above.
- [ ] `clrscr()` has a commented-out debug line.
- [ ] `die()` and `glk_printf()` use `vsprintf` into fixed buffers. Use
      `vsnprintf`.

## 8. Input and events

- [ ] `do_pause`, `getch` and `myreadline` each run their own `glk_select`
      loop, with the same `Arrange/Redraw → pic_relayout()` and `Timer →
      pic_flash_advance()` handling. Factor out one
      `handle_background_event(&ev)`.
- [ ] Whether a key counts as input (`input_count`, used only by
      `loadgame()`'s cancel guard) is a global incremented in three files
      (`yesno`, `myreadline`, …). Keep it, but document it at its single
      definition and increment it in only one input helper.

## 9. Smaller notes

- [ ] Mixed indentation: tabs, 2, 4 and 8 spaces, sometimes in a single
      function (`runact`, `doproc`, `playgame`). Do one whitespace-only commit
      with `clang-format` (or the repo's style), in a separate commit, after
      the test target exists, so later diffs stay readable.
- [ ] `uchar`/`ushort` typedefs could become `<stdint.h>` `uint8_t`/
      `uint16_t`. This is optional and touches every line, so bundle it with
      the format pass or skip it.
- [ ] `README` describes the 2005 command-line disassembler options (`-tx`,
      `-g`, and so on), which the Glk build no longer has. Add a short
      Spatterlight-specific README section, or a pointer to this file.
