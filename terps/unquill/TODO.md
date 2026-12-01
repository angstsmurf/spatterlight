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

- [ ] **Shore Leave (`Shore Leave.tzx`, 2007) dies with "Invalid address
      requested"** right after its intro. The golden records this; fix it
      separately and update the golden.

## 1. Split `unquill.c` (2773 lines, about eight unrelated jobs)

`illustrator.c` was split out already. The remaining file mixes the
following, which could each be a file of their own. Every one of them has a
clean section header already, so the cuts are mechanical. Each new file needs
a pbxproj entry (see the xcode-new-header memory).

| New file | Contents now in `unquill.c` | Lines |
|---|---|---|
| `load.c` | `load_z80`, `load_tzx` + `tzx_rebuild_custom` + `zx_quill_consistent`, `load_t64` + `c64_*`, the `.sna`/CPC/VICE branch of `glk_main`, `zx_signature`, `early_layout_fits` + `probe_*`, `show_zx_loadscreen` | 255-897, 920-1003 |
| `screen.c` | description capture (`capbuf`/`rawbuf`, `put_ch`, `put_str`, `put_line_break`, `opattr`), `screen_row` layout and printing, `status_begin`/`status_end`, `message()` | 1206-1678, 2381-2444 |
| `font.c` | the game's character set: `font_init`, `select_font`, `font_rows`, `font_glyph` | 1680-1802 |
| `glyphs.c` | TIFF writer, glyph/drop-cap/colour-cell pictures and the `#else` stubs (the whole `#ifdef SPATTERLIGHT` block) | 1804-2335 |
| `output.c` | `opch32`, `opgfx`, the `pad_*` padding tracker, the `probe()` machinery | 2337-2671 |
| `input.c` | `do_pause`, `getch`, `myreadline`, `input_count` | 2673-2773 |

What stays in `unquill.c` is `glk_main`, `zmem`/`zword`, startup and argument
handling, `die`/`glk_printf`, and the transcript toggle.

- [ ] Also rename `tables.c`. It holds no tables: it is the text decoder
      (`oneitem`, `expch*`, `expdict`) plus a 150-line `#if 0` `listgfx`. Call
      it `text.c`.

## 2. Globals and the header

- [ ] **`unquill.h` defines its globals under `#ifdef MAINMODULE` and repeats
      them as `extern` in the `#else`.** The two lists have drifted. For
      example, `skipf` exists only in the definition list, and the `TURNLO`…
      `NUMCAR` macros are written twice. Move the definitions to a
      `globals.c` and keep one `extern` list. Better still, gather them into
      structs:
      - `QuillDB` for the header: `vocab`, `dict`, `loctab`, `objtab`,
        `msgtab`, `sysbase`, `udgbase`, `conntab`, `postab`, `objmap`,
        `proctab`, `resptab`, `nobj`, `nloc`, `nmsg`, `nsys`, `maxcar`,
        `dbver`, `arch`.
      - `QuillState` for the mutable state: `flags`, `objpos`, `maxcar1`,
        `alsosee`, `fileid`, `estop`. Undo, save and RAMsave would then
        copy one struct instead of three hand-kept lists, which already
        differ (see §4).
- [ ] **Dead declarations left from the disassembler.** Several symbols are
      declared but never defined or used:
      - functions: `listitems`, `listwords`, `listcond`, `listconn`, `listpos`,
        `listmap`, `listudgs`, `listfont`, `opword`, `opcond`, `opact`,
        `opcact`, `inform_src`, `zcode_binary`;
      - globals: `copt`, `gopt`, `mopt`, `ofarg`, `verbose`, `indent`,
        `comment_out`, every `skip?` flag;
      - write-only: `found` (it could be a local), `outfile`, `oopt`, `ucptr`,
        `mem_offset`.

      Remove them all. `listgfx` exists only inside `#if 0` (`tables.c:166`);
      delete it, or move it to a doc as the Illustrator opcode reference,
      since `illustrator.c` is now that reference.
- [ ] Prototypes for `static`-able functions are exported for no reason. Make
      them `static` where only one file uses them: `ffeq`, `cplscmp`,
      `matchword`, `autobj`, `listat` and `doproc` (all in playgame.c),
      `condtrue`/`runact` (condact.c), and `dec32`.
- [ ] Garbled comment at `unquill.h:79`: the trailing "two of them stacked,
      hanging down" belongs to `draw_dropcap` on the line above.
- [ ] `#define _POSIX_SOURCE` in the header hides `mkstemps`, so
      `unquill.c:1823` declares it by hand. Drop `_POSIX_SOURCE`, or define
      `_DARWIN_C_SOURCE` in the one file that needs it.
- [ ] `VERSION "0.8.5/tor"`/`BUILDDATE "2005-09-06"` are stale, and `usage()`
      still says ".SNA snapshots" only. `usage()` prints to stderr and exits,
      which a Glk terp shouldn't do, and its `-r` option does nothing (see
      `unquill.c:232`).
- [ ] `extern` declarations of `gli_*` and `gcellw`/`gcellh` are scattered
      through `unquill.c:120-127`, `1820-1823` and `illustrator.c:30`. Put
      them in one place, such as a small `spatterlight_glue.h`.

## 3. `glk_main` (unquill.c:900-1161)

- [ ] It does six things in one 260-line function: open the window, pick the
      loader by extension or magic, find the signature for each arch, decide
      the early or later layout, parse the header, and run the
      play/restart/undo loop with a `goto resume`. Split it into
      `load_game_file()`, `find_database()` → `zxptr`, `parse_header(zxptr)`
      (filling `QuillDB`), and `run_game()`. A small loop replaces the `goto
      resume`.
- [ ] **The setjmp/longjmp retry is broader than it looks.** `zmem()` longjmps
      on *any* Spectrum read below `mem_base`, and `myenv` stays armed for the
      whole session. An out-of-range read during play, from a bad pointer in
      a database or an Illustrator picture, therefore jumps back into
      `glk_main`. There the header is re-parsed as dbver 10, the loading
      screen shown again, and the game restarted from scratch with no
      message. Since `early_layout_fits()` (added in cd7dbac4a) now decides
      the layout up front, consider dropping the retry. Instead, make
      `zmem()` out-of-range a plain `die()` once the header is parsed, or
      return 0, as the C64/CPC path's message suggests.
- [ ] The Spectrum signature scan (`unquill.c:1005-1018`) copies 12 bytes
      through `zmem` into `sig[]` for each of about 41K addresses. That is
      the only reason it needs `zmem`'s bounds check. `zx_img_signature`
      already scans a flat image, so make one function do both.
- [ ] There are two nearly identical "Whether a Spectrum database … reads as
      an early game" comment blocks at `unquill.c:846-856`. Delete one.
- [ ] The four loaders repeat the same pattern: "fstat, malloc whole file,
      fread, die". Write one `read_whole_file(&len)` helper.

## 4. Game state copying: one shape, four copies

The state is copied in four places: undo (`playgame.c:49-65`), SAVE/LOAD
(`playgame.c:298-427`), RAMsave (`condact.c:210-222`) and initgame. Each one
names the sizes again: `37`, `255`, `0xDB`, `0x101`, `0x104`, `40`.

- [ ] Give the sizes names: `NFLAGS 37`, `NOBJPOS 255`, and `SAVE_OBJS 0xDB`
      for the slice that the original save format keeps.
- [ ] The save file format is described in a comment
      (`playgame.c:341-354`). Encode it as one `pack_state()`/`unpack_state()`
      pair, so that SAVE, LOAD and RAMsave share it.
- [ ] **Bug:** in `savegame()`, `fclose(savefp)` sits inside the `||` chain
      and the error branch calls it again (`playgame.c:335-337`). If that
      first `fclose` fails, the stream is closed twice, which is undefined
      behaviour. (If a write fails first, the chain stops before its
      `fclose`, and the error branch closes the stream once, as it should.)
      Close the stream once, after the writes.
- [ ] The `#if 0` stdin prompts left in `savegame`/`loadgame` can go.
      `filename[255]` + `strncpy` + `fopen` could be
      `glk_stream_open_file` on the fref, which also makes saves work with
      cli_glk's stub without a fixed filename.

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
- [ ] **The undo history is a linked list.** Trimming its oldest entry walks
      the whole list on every turn once it is full (`playgame.c:91-98`). A
      fixed ring of `MAX_UNDOS` structs needs no malloc and no walk.
- [ ] `matchword()` decrements and then re-increments `*wordbeg` to "not
      consume" a space, and its last `return 0xFF` cannot be reached. Rewrite
      it as "copy up to 4 chars, pad, skip to the next word". `cplscmp`
      could be a loop.
- [ ] `initgame(zxptr)` and `playgame(zxptr)` take `zxptr` only to find
      `resptab`/`proctab`, which are already globals. `initgame` ignores the
      parameter, and `playgame` re-reads `zword(zxptr+4/+6)`. Use
      `resptab`/`proctab` and drop the parameter.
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
