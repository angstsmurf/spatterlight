# UnQuill: code structure TODO

Findings from a read-through of the code on branch `quill` (2026-12-01, at
d46395032). Line numbers are from that commit. The items are ordered roughly
by how much they would help. Do the "Safety net first" items before any of the
moves, so that each later step can be checked for unchanged output.

## 0. Safety net first

- [x] **No tests or check target.** Done: `test/Makefile` builds
      `test/build/unquill_cli` (the interpreter on `cli_glk.c`, with SPATTERLIGHT,
      so pictures, glyph images and beeps show up as hashes) and
      `make -C test check` runs `test/run_tests.sh`. `test/manifest.tsv`
      pins 15 games by sha256 (`.sna`, `.z80`, `.tzx`, `.t64`; early and
      later databases; Illustrator games; a Swedish game; fonts; beeps) and
      each transcript is compared with its golden, `test/goldens/NAME.txt`
      (text since 2026-12-06; before, the manifest held only its sha256). The games are looked for in
      `$UNQUILL_GAMES` or in `test/games/`, which git ignores and
      `make -C test collect FROM=folder` fills; `make -C test update`
      rewrites the goldens.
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
- [x] **Faster suites** (2026-12-02), as Scarier does it: `sha256sum` ahead
      of `shasum` (a Perl script), one call for a folder of pictures; the
      picture games and the walkthroughs (the parts of one game together)
      run `JOBS` at a time, by default one per processor, and are listed in
      manifest order; `check` and `walk` compile in parallel; `make -C test
      test` runs both. Pictures 31 s → 2 s, walkthroughs 34 s → 10 s.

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
      file loaded at 0x0898 or 0x0E48 and runs from 0x1BD1. Of the 141 CPC
      `.dsk` and `.cdt` images in the corpus, 135 load (2026-12-05); the
      other six hold no Quill game (Frankenstein is GAC).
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
- [x] Sub Sunk's pictures need no user-defined characters: they are the
      CPC's own graphics. On MAME (`cpc6128`, the Firebird `.dsk`) every
      character cell of the intro and the first room matches the ROM's font,
      and neither the loader nor the game redefines a character. Only the
      colours are missing.
- [x] The Falcon Hacker crack of Dracula (`.dsk`) packs each part with a
      run-length packer whose unpacker the file's exec address moves to
      0x0040 (parts 1 and 3) or 0xB000 (part 2). `cpc_unrun` and
      `cpc_unrun_b000` recognise the two unpackers by their code, unpack as
      they do, and the image is then checked as any other. All three parts
      are won (dracula_8).
- [x] Mc Spe's French cracks (Marmelade, Rat Connection, Le Manoir du
      Comte Frozarda) are one file loaded at 0x0040 and packed by a third
      run-length packer, run from 0xBE80; `cpc_unrun_xn` unpacks them. All
      three load; there are no scripts for them yet.
- [x] The three compilation sides that do not load hold no Quill game:
      Action Pack side A is the Bleepload half of the compilation (its
      adventure, on side B, loads), CPC Computing 10 side A only lists
      Colossus in its contents program (the game is on side B), and
      Load'n'Run 4 side B is Orion X, El Foso and Surveyor 6. None has
      Quill text, plain or inverted.
- [x] Pen and paper colours, as MAME's cpc6128 shows Sub Sunk. Each text
      starts in pen 1 on paper 0 (the runner's 0x1A6D). Codes 0-4 set the
      pen (code n is pen n-1, 0 being pen 3), 5-8 set the paper, and 9 swaps
      them (TXT INVERSE). The four inks are the runner's own, which it
      sets from 0x1BCC-0x1BCF where it has the `LD BC,(1BCC)` signature.
      Otherwise they are the firmware's (1, 24, 20, 6). INK pen,colour sets
      one (SCR SET INK), and on Wolfman's runner INK sets pen 1 and PAPER
      sets pen 0. Coloured cells are drawn in the CPC's own letters, now in
      cpc_font.h from 0x20. Colours 27-31 are the hardware's spare codes.
- [x] An INK recolours the whole screen at once, and Sub Sunk's process
      table sets each room's pens 2 and 3 every turn, after the room is
      described: every room was drawn in the last room's colours. A CPC
      description laid out as the screen now waits (screen_flush in
      screen.c) until something else is printed, a beep, a clear, or the
      game waits for the player, and is drawn with the inks of that moment.
      Text printed before a later INK keeps its colours.
- [x] The app opens CPC `.cdt` and `.dsk` images. The tape and disk
      search is in `cpcfind.c`, shared with Babel's `quill.c`, which claims
      a `.cdt` or `.dsk` image only if a CPC game is found in it (135 of the
      141). Level 9 lists `.dsk` before Quill and its loose search for
      a-code guessed at Welladay, so Babel now lets a module's guess yield
      to a later module that claims the file outright. The app's `.dsk`
      allow-list in GameImporter.m includes `quill`.
- [x] Babel's `quill.c` claims a Spectrum `.tap` when its blocks cover
      the file and one holds the colour table (and is no PAW snapshot):
      155 of the test corpus's tapes, none of Level 9's, Scott's or
      Taylor's. 23 of them did not load: ten are PAW games (below) and
      13 have loaders UnQuill did not follow (below).
- [x] PAW games are not claimed. PAW's runner has the colour table too,
      followed by the start and end of its fonts (0x944E, then one or
      more 0x300-byte fonts on), the test find_database makes. Babel
      makes it on every signature of a tape, a `.z80` and a raw snapshot:
      one PAW signature makes the file PAW's, though a PAW block may also
      hold a coincidental colour run (Na Balkanu Nista Novo). 27 files of
      the corpus are no longer claimed, all PAW games, none of which
      loaded: Survival, Na Balkanu Nista Novo, Nythyhel, Theseus and the
      Minotaur, Behind Closed Doors 5 and 6 (their runners name the
      overlay "A:PAWOVR.2"), the Zenobi tapes of River Software's games,
      El Gato con Botas and The Prince of Tyndal's side B.
- [x] Of the 13 other tapes, five are not Quill games: Bukapao (two
      tapes; Ultrasoft's own engine), Pripad II, Ayforia Kingdom and Mrazik
      '88 (BASIC games behind loaders). Their colour table had values out
      of range (ink 0x6E and the like), which Babel now rejects as
      UnQuill's zx_signature does (`sig_at` in babel/quill.c): eight files
      of the corpus are no longer claimed, none of which loaded.
- [x] Gilsoft's tapes of The Crystal Frog, The Globe, Murder Hunt and
      Time of the End hide LD-BYTES calls (LD IX,addr; LD DE,len; LD A,FF;
      SCF; CALL/JP 0556) in the loader's REM, and read the game as
      headerless blocks; zx_loader_stubs() in load.c reads them and puts
      each block where its call does. This also loads Robyn Hode's A06
      tapes, Operation Stallion and Dome Trooper, which did not load
      before. The A06 tapes are a DISCiPLE snapshot of the Quill editor
      whose database has the editor's starter adventure (the prison cell,
      Quill's default vocabulary) over $E24B-$E677: the game's vocabulary,
      end of connections and object positions. They load but cannot be
      played past the first move.
- [x] Robyn Hode's alternate #2 tapes (Runesoft) store the CODE block
      inverted; the REM's code (LD HL,addr; LD BC,len; a CPL loop)
      un-inverts it. zx_loader_inverts() in zxfind.c finds the loop and
      tape_unflip() inverts the block before it is placed. Both parts win.
- [x] Bugsy (both parts) and Star Reporter: the CODE block unpacks itself,
      backwards LZ with a marker byte, then backwards run-length.
      zx_unpack() in load.c does both statically from the stub's operands.
- [x] Die Strumpfovi has a modified runner: header bytes sig+14/15/16
      hold the last location drawn and a pointer to its picture table
      (0x6C94), not the counts. The counts now come from the tables, as each
      table of texts is followed by the first text of the next
      (early_derived_counts() in load.c, and zx_quill_consistent() for tapes).
      Its system messages are found after the dark check's CP 0xFD; JR NC,
      and strumpf_sys_site (text.c) maps those it has; it lacks the
      inventory, QUIT, turns and PAUSE messages.
      Its location pictures (table at 0x6C94, drawn by 0x6230 into rows
      1-10, columns 1-18) are shown in their frame (strumpf_render() in
      illustrator.c); the frame's colours, which an interrupt routine
      (0x6931) keeps turning, are shown still. The picture test checks them
      against MAME (pictures.lua turns the frame with the game's routine).
      Open: the inventory panel it draws (0x6519) is not shown, and SMRKCI.Z80 is
      a 128K snapshot saved at the BASIC's PAUSE 0, before RANDOMIZE USR 24200
      unpacks the game with a packer of its own (0xCDAD); Smrkci_Sl.tzx plays.
- [x] Sub Sunk's rooms are walled with plain "/", "|", ":" and "( )"
      between rows of coloured graphics. Each plain punctuation mark made
      its row text, printed in the proportional font, and the coloured rows
      next to it could then not be one picture either, so the rows came out
      different widths. Plain punctuation now counts as part of a picture
      row (row_coloured in screen.c), unless VoiceOver is on.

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
- [x] The Zenobi +3 disks load. Their loaders build the game for a 128K
      runner from files NAME0 to NAME7 and CODE1/CODE2. The database only
      uses the 48K from 0x4000 (the banks hold the runner's own code), so
      the loader (`z128_image` in cpcfind.c) builds it statically:
      - NAME0 is unpacked to end at 0x5B00.
      - NAME2's 0x22 to 0x6C9 go to 0x5B00.
      - NAME1 is unpacked to end at 0x10000.

      The packing is the Multiface 3's, read backwards. The builds are
      tried first, by name: Curse of Calutha's directory puts TWO1 before
      ONE1.
      - Bulbo, Deek's Deeds and Curse part 1, which have nothing else on
        disk, play and win: rows bulbo_and_the_lizard_king_5,
        deek_s_deeds_4, curse_of_calutha_4.1.
      - April 7th, Behold Atlantis, A Serpentine Tale and Curse part 2 have
        a 48K file beside the build (APRILC, ATLANTC, WORMC, TWOC). It holds
        the same database and is left out as a copy.

      Babel still claims no +3 disk. (Behind Closed Doors 5 and 6, once
      listed here, are PAW games.) Bugsy's `.tap`, a repacked turbo tape,
      loads now too. Side-2 and data tapes (Bored of the Rings, Bulbo,
      Cuddles, Astrologer's Crown, Harvesting Moon) hold no runner.
- [x] `.mgt` (+D) disk images load: Zenobi's are 48K snapshots, one for
      each part, so the +3 titles above play from these (all but Behind
      Closed Doors 5 and 6, PAW games). The
      eleven with a walkthrough win it. Babel and the app know `.mgt`
      (not yet tried in the app).
- [x] Beatle Quest's `.tzx` loads (pure data, tone and pulse blocks).
      BROOK.Z80 already did. AMIGAAD is a BASIC game, not a Quill one.
- [x] `.trd` (TR-DOS) disk images load: each CODE file is put at its
      address, and CHARS is set the way the runner's entry sets it. Diamond
      (Russian) plays (transcript `diamond`); Babel and the app know `.trd`
      (not yet tried in the app).
- [x] CDINEUSU.TRD (Crystal Dream) holds only a BASIC boot, whose REM
      code reads the rest of the disk with the TR-DOS ROM (LD HL,addr;
      LD DE,(5CF4); LD BC,nn05; CALL 3D13) and jumps to an LZ unpacker.
      trd_boot_image() in cpcfind.c follows the reads and unpacks it
      statically, in place as the Z80 does (the last run covers the end
      code after reading it). It is an early database, KOI-7, and plays
      (check row `cdineusu`, walkthrough `cdineusu.txt` derived from the tables, 61 moves); Babel claims it. Ayforia Kingdom, the other
      disk named here, is a BASIC kingdom-management game (Vasilevskij's
      1992 loader RLE-unpacks a BASIC program), no adventure: removed from
      the corpus (`games-nonquill`) 2026-12-06.
- [x] Output is Unicode: every text goes to Glk through out_char() in
      screen.c as glk_put_char_uni(char_uni(byte)), and command lines are
      read with glk_request_line_event_uni and turned back into bytes
      (uni_char). The CLI writes and reads UTF-8.
- [x] Russian games write KOI-7: lower-case Latin letters (and `` ` ``
      `{|}~`, and Diamond's `\`) stand for Cyrillic. charset_detect()
      (font.c) takes a game's font as KOI-7 when b d h k l lack an
      ascender. Cyrillic can be typed, and Latin letters stand for it too.
      Diamond's vocabulary is in lower case, and matchword uppercased the
      input, so before this no command was ever understood; input now takes
      the vocabulary's case.
- [x] Frames line up: on the screen's rows, a graphic whose glyph is a
      shape Unicode has is printed as that character in the Preformatted
      text (glyph_uni in glyphs.c): quarter blocks, a checkerboard (▒), and
      lines along or through a cell as box drawing. Pictures one cell wide
      are whole points wide, so a row of them didn't match a row of text
      (Diamond's boxes, Galaxias's, Sub Sunk's rules). Lines and shading in
      a coloured ink no longer make a row a picture (Diamond's yellow menu
      box). Under VoiceOver they are spaces.

## Walkthrough scripts from the remaining solutions (with agents) — done

`test/walkthroughs.tsv` has 1542 rows (1522 win, 20 partial; `make -C test
walk`; since 2026-12-06 each transcript is also pinned by its sha256 in
`test/walkthroughs.sums`, rewritten by `make -C test walk-update`), counting batches b01–b59, and the games with no
published solution, worked out from their databases or RZX recordings. No
game with a solution on disk is left without a script (checked 2026-12-05):
all 78 games of `remaining.json`, the list the last batches were cut from,
have a winning row. That list, the batch files and the agents' briefs were
in `test/walkjobs/`, removed on 2026-12-06 once the work was done; they are
in git up to commit a93457c58 (`git show a93457c58:terps/unquill/test/walkjobs/BRIEF.md`).
The paths below are as they were. The partial rows were worked through on 2026-12-05/06 (61 to 24; The
Colour of Magic became one row per part). The 20 left cannot be won:
- part-only files, covered by their first-part rows: `boggit_2`, `_3`, `_6`,
  `_7`, `_9`, `_12`, `_13`, `big_sleaze_4.2`/`.3`;
- unwinnable or unfinished releases: `forest_of_shadows`, `globe`, `globe_2`,
  `wight_smugglers.2`, `twilight_zone`, `king_kong_quest`;
- damaged or wrong files: `robyn_hode_5.1`/`.2`, `spy_plane_2`, `kreen_2`
  (the Robot-PD disk 2 that was `doomlords_3` holds no Doomlords, only
  Tizpan, Jason of the Argonauts and a pub game: moved to
  `games-nonquill` 2026-12-06);
- `sweet_sixteen`, not scripted.

The cpc_tapes Side B .cdt of The Colour of Magic has part 3's last header
and data block dumped as one turbo block (TZX block 50, file offset 55402):
the header's 256 bytes and CRC, 2052 pilot one bits, the zero bit and the
sync byte 0x16 at a bit that is not a byte's first. `cpcfind.c` now goes on
from a header block that long with the data block inside it, so both parts
are found (no other `.cdt` of the corpus loads differently). The dump has
no side A, so rows `colour_of_magic_4.1`/`.2` play the cdt_collection side
A, and part 3's script (`colour_of_magic_cpc_tapes.3.txt`) has the
`run_walkthroughs.sh` line `#@ load kept position`, which gives the load
prompt part 2's kept position, as a player would pick it: parts in two
folders are not chained.

Checked: Escaping Habit (C64) prints message 9 ("caught carrying
contraband") when a guard search ends the game (process entry 7, after
entry 5's PAUSE). The tables are printed by `unquill_cli -t GAME` (dump.c),
which reads every database the interpreter plays, early Spectrum ones
(KONTRAB1.TAP, FAERIE.SNA) included.
The list has one object per game:
- `slug`, `title`, `plat`;
- `sols`: solution files, under `test/`;
- `files`: corpus files, under `test/games/`;
- `other_refs` and `sol_notes`: notes only.

The last 43 entries came from web/magazine sources, not CASA, and their
`sol_notes` say which page of an OCR'd issue to read. The brief each agent
works from is `test/walkjobs/BRIEF.md`. Both files were copied there from
the session scratchpad on 2026-12-02. `test/games/` and
`test/games/solutions/` are gitignored, so only this machine has them.

### Interpreter problems the batches found

- [x] **INVEN ends the table**, as DONE does: UnQuill went on with the rest
      of the entry and with later entries. All four original runners leave
      INVEN through DONE's exit (Spectrum 0x6600 later and 0x6571 early,
      CPC 0x1260, C64 0x93E3), and on MAME Rescue From Doom's TURN DIAL
      keeps the ESP ring, which makes it winnable. Bugsy's fake game-over
      screen now stays up after `inventory`, as its runner has it.
- [x] Early Spectrum runners: the object positions follow the flags (a flag
      number past 36 moves an object: Firelance); their system messages are
      where the runner's own code loads them from; Fortress of Keler and
      Firelance have their own text compressors. All four are fixed.
- [x] **The C64 runner's PAUSE only waits**: it has no flag-28
      subfunctions (its PAUSE at $B65D is a delay loop; the flags are at
      $CAB0), so a C64 game keeps its own value in flag 28. I'm Innocent's
      self-playing ending counts its steps there; it looped forever.
- [x] Dracula and Hampstead (Spectrum): "the first command is lost" is the
      loading screen's key wait, which prints nothing in the CLI. BRIEF.md
      says so now.
- [x] Giro Quest (C64): the blank line among the objects is object 3,
      whose text is empty. The C64 runner in VICE shows it the same way.
- [x] Great Aussie Adventure part 1 (C64): the endless CONGRATULATIONS is
      the game's own. Process entry "EQ 30 20: PAUSE 2, GOTO 53, DESC" runs
      on every pass once the score is 20. In VICE (score poked to 20 at
      $894E) the runner redraws the screen slowly forever too, with no key.
- [x] Herpes or Bust (C64) couldn't be won in this release, and the faults
      are the game's. The Loony meeting room (37) has an empty connection
      list, so the script goes round it. In the glass tube at the end,
      PULL SUCKER needs flag 16. Only two things set that flag: RUB PENIS,
      undone by the flag reset at the city gate, and paying the bouncer,
      undone as you leave the club. The second is repaired at load
      (`gamefix.c`, 2026-12-06): CLEAR 16 at 0x888 becomes a second GOTO 80,
      as the CASA route plays it, and the row wins.
- [x] A text that runs to the end of memory ends there instead of stopping
      the game (text.c). Land of the Purple Sea's windy path has a WEST to
      location 170, but the game has only 107. That pointer lands in C64 RAM
      the game never loads. The runner in VICE shows an empty room, and so
      does UnQuill now.
- [x] Quann Tulla (QUANNTU1, C64) and Island of Spies (ISLANDOS, C64)
      can't be won, by their own databases. QUANNTU1's header sets the carry
      limit to 1: in VICE the runner refuses a second object too.
      ISLANDOS's response table lacks the SOUTH entries for the mining
      ground that ESPIONI1 has, and its strong room's SOUTH leads back into
      itself. Both are now repaired at load from their other releases (see
      the `gamefix.c` item). Night of the Walking Dead (C64) needs flag
      21 to be 3, which nothing set: the locket's theft set 2. Repaired at
      load (`gamefix.c`, 2026-12-06, byte 0x20EC), and the row wins.
- [x] The CPC's symbols 0xA0-0xAF print as their Latin-1 characters
      (text.c, `cpc_symbols`), no longer as glyph pictures; the opening
      quote 0xA7, which Latin-1 lacks, as an apostrophe. Five CPC games
      quote with it (Dances with Bunny Rabbits, Danger 1 and 2, Jason of the
      Argonauts, Pre-History).
- [x] Dreamworld (C64): Mugsy's sword straight after his arrival is the
      game's own. His arrival ends in DESC, and the process table that
      follows rolls CHANCE 50 for the sword before any prompt (the solution
      says to restore if he comes too soon). The script now moves the RNG
      on with LOOKs and follows the solution's ATTACK MUGSY.
- [x] Danger! Adventurer at Work! CPC .dsk (TOSEC): GET GAME and GET
      PILLS fail because the disk's file is damaged, not the loader. Its
      AMSDOS header gives 32206 bytes from 0x0E48 (to 0x8C15), 8 bytes short
      of the end of the object-word table: this build's object texts are 15
      bytes longer than the .cdt's. Objects 50-57 (the pills are 51, the
      game 57) are left with no noun, and the bytes after the declared
      length in the last record are junk, not the missing words. A real
      CPC loads only the declared length too. `gamefix.c` now puts the 8
      bytes back from the .cdt, and the .dsk wins.
- [x] CREATE of a carried object now lowers the carried count, as DESTROY
      and PLACE do (Ivan Turkjeff; the Spectrum and C64 runners do it).
- [x] GET with the carry limit reached prints the "you can't carry any more"
      system message (Dusk over Elfinton).
- [x] A +3 disk whose game is a Multiface 3 memory save loads (Corporal
      Stone): a headerless file for 0x5FE0 with its runs packed as length,
      byte, `37 ED CB` (`mf3_take` in load.c).
- [x] **Keyword tokens in uncompressed games** (Murder Hunt, Castle of the
      Skull Lord, Robin Hood, Custerd's Quest): with no 0x80 dictionary the
      runner sends every byte to the ROM, so codes from 0xA5 on print as
      BASIC keywords, spaced as the ROM spaces them. The runners of the
      other games whose output changes have the same print loop.
      SPYPLANE.Z80 is the exception: that snapshot holds no runner, and the
      zeroed bytes in it now print as COPY. Checked on MAME: the games'
      print routines show the same keywords (Soap Land's CONTINUE, Malice's
      RESTORE, Manor of Doom's INK, The Spore's STOP). Manor of Doom's INK
      is a damaged byte, repaired since from the other releases (gamefix.c). Don't Panic and The
      Gates of Garralon pad rows with keywords in an ink the colour of the
      paper (in Gates, each CHR$ with the 6 after it); from such a keyword
      on, what stays unseen in that message prints as blanks. Other text in
      the paper's ink is still shown.
- [x] **Positions can be tried in the original runner:**
      `test/mame/loadsave.sh GAME SAVE FOLDER [COMMAND...]` cuts an UnQuill
      save to its first 260 bytes (the original SAVE's tape block), LOADs it
      in the game on MAME and shows the screen after each command. Checked
      with Diamond Trail (`.z80`) and Malice (`.tzx`). Spectrum only; a tape
      with several parts needs cutting to one.
- [x] **Crystal Quest (Pocket Money Software).tzx** stopped with "Invalid
      address 2fe4": its tape headers are 20 bytes, with a stray byte after
      the checksum that the ROM never reads, so they were not taken for
      headers. A Tangled Tale (Pocket Money), Countdown (Central Solutions)
      and Bored of the Rings r3/r4 side 2 load now too.
- [x] **Extra CODE block on a tape** (`school2.tzx`): the second block is
      the Quill editor's "save database" (at 26931), which the BASIC loader
      never loads. A CODE block there, past the loader's own `LOAD ""CODE`
      count and overlapping the database, is skipped (The Envelope too).
- [x] **Spy Plane, C64** (`SPYPLANE.T64`): unp64 takes the packer of the
      cracker intro before the intro has run, and so ends up with only its
      trainer. `c64_intro_program` has unp64 run the part of the intro that
      puts the packed game back together first. The game then wins with 100%
      (`spy_plane.txt`, repointed from the damaged Spectrum snapshot).
- [x] **Several parts on one tape** (`Future Zoo.tzx` and some 35 others):
      only the first part is loaded. A part that keeps its position moves on
      by itself; when another part ends, "[The tape holds part 2 of 2 next.
      Load it?]" asks (Quill cannot tell winning from dying). `#part N` and
      `-p N` start any part; a walkthrough row names a part as `game#N`.
      Before, the last part was the one that loaded.
- [x] **A part that never ends** (Operation Berlin part 1): its process
      table saves on every turn without reading input. The second such SAVE
      now ends the part.
- [x] **Several parts on a .T64**: only the first entry was loaded. Each
      entry with a database is now a part, as on a .d64 (Adventure in Time
      and Space; The Colour of Magic's four; Snow Queen, Shifting Sands,
      Yukon, Merlin, Escape).
- [x] **Several parts on a CPC or +3 .dsk**: only the first file with a
      database was loaded. Each such file is now a part, in directory order
      (the +3 Bugsy; on CPC, Colour of Magic, Boggit, Big Sleaze, Bored of
      the Rings, Murder Off Miami, Very Big Cave, Doomlords, and the
      Robot-PD compilations). The CPC Bugsy disk of CRL holds part 1 only;
      its `bugsy_4.2` row was dropped (`bugsy_3.2` covers the CPC part 2,
      from tape side B).
- [x] **Several parts on a `.cdt`**: each file with a database is a part,
      in tape order, a second copy of one not counted. Eleven tapes in the
      corpus hold more than one: Orb Quest (4), The Big Sleaze side A,
      Murder Off Miami side A, Videoworld, Bored of the Rings side A, The
      Colour of Magic sides A and B, Fourmost Adventures side B (Project-X
      and a second game), Flook (One and Two) and The Boggit side A. Part 1
      of every `.cdt` plays as before; the `sleazecpc` golden gained the
      "part 1 of the 2" line.
- [x] **A program after the game's lands on its database**: Bored of the
      Rings side B (Delta 4 and Release 2) goes on with Delta 4's tape
      magazine Sceptical, whose code loads at 40000 and 49000; CRL's and
      Silversoft's side B with a QL ROM joke at 55000; Hero Parte 1's tape
      with the next program of the EPIC 3000 magazine (40000, 49000). Every
      word went unrecognised. A CODE block of a later program that would
      overlap the database another program loaded, and holds no database
      itself, is now held back, and put in place only if its program then
      loads a database (load.c, `held`). Six rows win.
- [x] **The CPC's PAUSE**: UnQuill ran the Spectrum's flag-28 PAUSE
      extras on the CPC too, but no CPC runner has them. The earlier one's
      PAUSE is a delay and nothing else (The Lost Phirious, 0x138D); the
      later one's (St. Brides, Delta 4, Piranha, CRL 1986-87: The Very Big
      Cave Adventure, Boggit, Bugsy, Big Sleaze, Colour of Magic, Robin of
      Sherlock, Murder Off Miami) makes PAUSE 255 a RAMsave and PAUSE 254 a
      RAMload, each then describing the room (load.c `has_ram_pause`,
      `cpc_ram_pause`). Lost Phirious 2's FIX ROBOT needs the flag 28 that
      GET ROBOT sets before a PAUSE: both rows win. The Very Big Cave
      Adventure keeps its door in flag 28, so DOWN through the grate now
      shows "Yippee!" and waits for a key, as on the CPC; its script has it.
- [x] **Parts in folders of their own**: cdt_collection gives each tape
      side a folder, "Boggit _E_, The - Part 1", "... - Part 2", "Robin of
      Sherlock _E_ - Side A", "... - Side B", so a part found no position
      kept by the one before it, and no next part. Folders beside the
      game's whose names only differ at the part's number or letter now
      count as the game's folder: the position is kept in one file for all
      of them, and the next part, and the first, are looked for there too
      (`parts.c` `part_folders`). Boggit 5 and 8, Very Big Cave 5.2 and
      Robin of Sherlock 3.3 win; Robin 3.2 wins with the CPC disk's script.
- [x] **The part a part names**: Robin of Sherlock's part 3 ends "This
      will mean going to part 2 ... LOAD GAME 2" (rooms 98/121 are part
      2's, which starts by loading the position), and its part 2 can say
      "LOAD GAME 1", but UnQuill took the last part back to part 1 and
      part 2 on to part 3. A part that keeps its position now loads the
      part named last in the text of its final turn ("game"/"part" and a
      digit or number word, `parts.c` `part_named`), counted across the
      game's files in order (`part_files`, each file's parts counted by a
      silent load): the ZX files, the CPC disk, and the CPC tape (side A
      parts 1 and 2, side B part 3) all go 3 → 2.
- [x] **Rows that win below the top score**, from each database's
      awards: Dragon Slayer 3 (90 → 100, fetching the stick its GET TORCH
      bug takes), Orc Slayer 1–3 (95 → 100, the flooded room), Kaa's Kingdom
      (98 → 100, shooting the brigand), Molesworth (95 → 100, the lamp),
      For Your Thighs Only (248 → 255, THUNDERBALL alone; the flag stops
      at 255), Border Harrier (88 → 100, tying the guard), Birthday
      Surprise's development release (85 → 100, "examine under": it has
      no LOOK). At their most already, the notes now say why: Million
      Dollar 192 (either/or awards; the .tzx's unguarded TURN RING could
      be repeated to 200, not done), Ocean Dancer 95, Magical Mystery Tour
      3 43 (LET awards, no way back), Necronomycon 99, St Jives 95 (more
      only by repeats), Randy Warner 50% a side, Magic Journey none.
- [x] Not supported, and not needed: `games/crl/Loads Of Midnight - Side
      1.tzx` and `Side 2.tzx`. Merlin's "Excelerator" turbo loader scrambles
      the one large block with an R-register decryptor, so there is no Quill
      signature to find without running it. Loaded in MAME (2026-12-06), the
      three games (Side 1 holds parts 1 and 2, Side 2 part 3) are the
      `Alternate.tzx` releases: the same tables and texts (`-t`), and the
      same bytes at 0x6057-0xFED5 apart from the runner's input buffer and
      work bytes (Side 2 the same throughout). Not worth a Z80 core.
      Part 2 had no walkthrough row; `loads_of_midnight.2` now wins it at
      60 of 60.
- [x] **Time Thief's text wedge** (C64, `TIMETHIE.D64`, b38): its
      databases hold only room names and a placeholder message 0. The prose
      is in TEXT.n, DATA.n and POINTERS.n on the disk, which a machine code
      wedge (ADVWEDGE.n) prints in place of DESC, MESSAGE, movement and
      the object lists. `wedge.c` loads those files and does the same; both
      parts now play. The b38 scripts `time_thief.1`/`.2` were written
      against the broken output and need doing again.
- [x] **Flags 25 and 26 hold the 2nd and 3rd words** in the runners of The
      Big Sleaze and Wolfman (Spectrum 0x6382, C64, CPC): GET IN CAR tests
      flag 25 = CAR. UnQuill finds the parser by its code (LD A,FF and
      three stores to flags 34, 25, 26, or the 6502 LDA/STA form), in
      memory or in the raw game file, as the CPC keeps its runner in a file
      of its own. The CPC Big Sleaze's LOOK now describes the room
      (`sleazecpc` golden). The b37 Big Sleaze and b38 Wolfman scripts are
      finished.
- [x] `cpcquill/cpc_tapes/Wolfman _UK_/Wolfman__ENGLISH__Part_1..3.cdt`:
      "No Quill database found". No CPC Wolfman loaded, not the TODO's "other
      tapes". CRL's loader reads 15 headerless records (sync byte 0x00) into
      0x0E10 on, and these runs are now taken as a part. Part 1 then printed
      the inventory every turn: its runner's INK (0x13FB, `LD E,1 ... CALL
      &BC32`) sets pen 1 from one operand, where other CPC runners take a pen
      and a colour, so `ZERO 29 : INK 26` ran on into the next entry. The
      runner is searched for that code (`cpc_ink_pen`). The `_UK_` tapes and
      the Rod Pike compilation's side D win (`wolfman_5`, `wolfman_6`); the
      Spanish tape's side A has no part 1 and side B no part 3.
- [x] CPC disks whose game is outside the file system: the TOSEC Wolfman
      `.dsk` has only loaders as files (PART1.BIN ...), the parts being on
      tracks 14 to 39 (sector ids 0x41-0x49). When no file holds a database,
      a CPC disk's sectors are now searched for one at every place, each hit
      checked again by its tables (`tables_sound`: conditions 0-15, known
      actions), which drops Robin of Sherlock's eight false hits and the +3
      BCD6's. Wolfman (`wolfman_7`, all three parts win), Robin of
      Sherlock (3 parts), Mansion Kali and Torreoscura now load; the last
      three have no walkthrough yet, and the Torreoscura disk holds only its
      second part.
- [x] CPC Dracula: its tapes load each part the same way, but from 0x0708
      (part 1) or 0x055E (part 2), so a headerless run is now tried at each
      address that puts the database at 0x1BD1. Eight tapes load (the
      compilation's sides A and B, the Spanish compilation's side 2A, both
      Dracula (E) releases) and win all their parts with the Spectrum scripts
      (`dracula_4` to `dracula_7`). The compilation's Frankenstein (side C)
      is a Graphic Adventure Creator game, not a Quill one.
- [x] A CPC tape whose game none of the loaders above finds is searched
      as a disk is: its data blocks, one after the other, for a database
      that sounds (`tables_sound`) and whose first locations read as text
      (`text_score`, 46 to 100 for the games, 0 for the false hits on CPC
      464 Computing 04 and Load'n'Run 0 side B). Three more tapes load:
      Uranium (Load'n'Run 0 side A) and Neandertal (Load'n'Run 4 side A),
      saved by the magazines' own loaders, have no solution to make a
      walkthrough from. Prison Blues (E) is short: its one file ends at
      0x8214, in the middle of the vocabulary (the database runs to 0x8DFC),
      so GET, PULL and I are missing and it cannot be won.
- [x] The same search also goes through the blocks as they are stored,
      for loaders that read a block whole, without the 256-byte records and
      their CRCs (sync byte 0x01 at 0x0E48). `act_operands` gives the CPC's
      INK its two operands (pen and colour) unless the runner's INK has no
      pen, as `ACT_INK` takes them, so `tables_sound` no longer stops on an
      INK. The Prisoner and El Prisionero (Commodore Plus, 2014) load and
      win (`prisoner_cplus`, `prisionero_cplus`, from CASA 26815, with STAND
      for the solution's U after SIT), both Sub Sunk tapes win with the
      disk's script (`subsunk_4`, `subsunk_5`), and Mansion Kali's two
      tapes load (no solution; the disk holds only part 1).
- [x] `oneitem()` sets `xpos` to 0, so a text that starts with a space lost
      it when it went on from text already on the row: "a Hank Wangford
      sweatshirt(worn)", "A black maskwhich I'm wearin'", "inputsduring".
      `op_keep_space` now keeps that one space; the columns still count
      from 0, as letting them run on made the wrap split words ("whi ch").
      223 transcripts changed, by added spaces only (checked with spaces
      and line ends removed); indented object lists move one column right,
      as on the Spectrum's screen. Goldens `colour1`, `shaleth2` updated.

Merged b35–b38 on 2026-12-05, without eleven rows whose file is another
game than the solution's: Castle (C64, W. Pooley's), Treasure Island
(C64, a Stevenson adaptation), Twilight Zone (C64, an amateur game with no
winning END), and Prisoner 4–11 (the C64 and Bradbury Prisoners, and six
Father of Darkness files, whose solution is CASA 854). Still to finish:
- [x] The Big Sleaze: 13 of its 15 rows win. Its parts go SLEAZE1,
      SLEAZE3, SLEAZE2 (on the tapes and disks part 1, 3, 2), so a part
      now takes a position kept by any other part of the game, and a part
      that ends as soon as it has loaded one is skipped and played after
      the next (`parts.c`). The `.z80` snapshots wait for one more key at
      the start (`big_sleaze_z80.*`). The CPC Side B tape is in another
      folder than Side A, so `big_sleaze_4.2`/`.3` stay partial: each
      collection has one side only (cdt_collection no Side A, cpc_tapes no
      Side B).
- [x] Wolfman (12 rows) all win. With flags 25 and 26 the blue bloom,
      the questions to David and the chain work; the scripts needed the
      rest of the solution, blank lines for the many key presses, and nine
      WAITs in the gallery so the monster follows to the cliff, where HOWL
      needs it. KILL GUARD itself moves south.
- [x] Snow Queen: both parts won, ZX and C64. The endings loop (PAUSE 0,
      DESC) without reading input, so the test CLI now exits after a
      megabyte printed past the end of stdin. Part 2's solution needed GET
      RING for the keys, skates before the forked icicle and one W fewer to
      the stairwell, plus blank lines for its pages.
- [x] Time Thief's wedge (ADVWEDGE.n, in Ghidra as `timethief1_wedge.bin`
      in the `magnetic` project): its texts end in 0, where the wedge's
      colon lookahead stops, and `has_colon` read on into the next objects,
      so commas went missing. Objects below the wedge's CPY # at 0x6408
      are sentences, 21 in part 1 but 27 in part 2: ADVWEDGE is now read
      for it. SCORE leaves out its space before a message that goes on
      with the number ("Score: 2370/2370").
- [x] Suspects, done: Yukon's ghost message had glyphs in place of "k
      ple" in the only copy, in VICE too: repaired in gamefix.c. The Key
      to Time Sentient tzx is Lumpsoft's: its loader XORs the text from
      0x7D00 with a key the tape's closing tones give (0x2B); load.c tries
      every key and keeps the one whose texts read (`zx_lumpsoft`), and the
      game is won. The Boggit's ending needs part 1 again after part 3:
      a last part that keeps its position now goes back to the first
      (parts.c `first_part`), a SAVE from the response table after a
      movement word keeps the position and ends the part before the next
      command, and the player's first LOAD in a part takes another part's
      position. The Boggit is won on ZX, C64 and the CPC disk.
- [x] Suspects: Witch Hunt's HELP number prompt is the game's own: HELP
      waits for a key, the number is then typed as a command, and the
      answer comes out backwards. The 15 hints are in the head of
      `walkthroughs/witch_hunt.txt`, for finishing it (a spade is missing).

Stopped on 2026-12-03 at the weekly limit, finished since:
- [x] The unfinished games of b27, b28 and b29 (`b27r.json`, `b28r.json`,
      `b29.json`) are merged; Desert Island and The Domes of Sha win.

### Running a batch

Kept as the recipe, should more solutions turn up; the boxes are steps, not
work left. `test/walkjobs/` has to be brought back from git first
(see above).

- [ ] Split `remaining.json` into batches of 10 games, for example as
      `test/walkjobs/b10.json`. Keep a game's files together. Ten games take
      one agent about 35 minutes and about 280 tool calls.
- [ ] Start one agent per batch, at most 3–4 at a time. Its prompt names:
      - the brief and its batch file;
      - its own manifest, `test/walkjobs/out/bNN.tsv`. Agents must never
        write to `walkthroughs.tsv`, or each other's rows get clobbered.

      ⛔ The prompt must say: "Do NOT call the Agent tool or the Workflow
      tool." The brief says so too, but without it in the prompt, batch
      agents have spawned agents of their own.
- [ ] Agents write `test/walkthroughs/SLUG*.txt`. Slugs are unique across
      `remaining.json`, but before a batch starts, check that no
      `walkthroughs/SLUG.txt` already exists.
- [ ] When the usage limit nears, stop the agents. A batch they stopped in
      part keeps its finished games: merge those. Put any later games back
      into a new batch (`bNNr.json`); `b03r`, `b07r`, … were made that way.

### Merging a batch

- [ ] Run `WALK_MANIFEST=walkjobs/out/bNN.tsv ./run_walkthroughs.sh` and
      check that every row reports WIN or PART, none FAIL.
- [ ] Open each new script and transcript (`build/out/walk/NAME.txt`):
  - [ ] **Win.** The transcript has the real ending, not text the game also
        prints elsewhere.
  - [ ] **Same game.** The file in each row is the game named. In an earlier
        batch, `dusk_over_elfinton_4`–`9` turned out to be Father of
        Darkness; those rows were dropped.
  - [ ] **Comments.** The script has a header naming the CASA id and author,
        and comments wherever it departs from the solution.
- [ ] Append the rows to `walkthroughs.tsv`, run `make -C test walk`, and
      record the new totals in memory and below.
- [ ] Move a script that never got past the start to a scratch folder. Don't
      leave it in `walkthroughs/` without a row.

### Following up after a merge

- [ ] **`INTERPRETER?` notes.** Grep the merged notes for `INTERPRETER?` and
      investigate each one yourself: dump the response and process tables
      from a 64K image of zxmemory, and check the runner in Ghidra.
      Fixes so far found this way:
      - word 254 is a real word;
      - PAUSE extras only when the runner has the Patch (`3A 1C 5B FE`);
      - worn-object DROP;
      - PLUS/MINUS clamp at 255/0;
      - the `cond_end` operand walk.

      Two notes turned out to be game faults, not interpreter bugs: Brook's
      `å` and Birthday Surprise dev's object words (now repaired). Write such conclusions
      into the note.
- [ ] **Partial rows that only need more effort.** Typical causes and fixes:
      - **A random character (CHANCE) kills the player or blocks the way.**
        Insert or remove a LOOK or a WAIT earlier; the RNG is fixed, so
        that changes later events. A small search script that tries
        insertions helps (Earthshock, Elfindor).
      - **A `MORE..` prompt swallows the next command.** Add an empty line
        for the key press.
      - **A runner without PAUSE extras.** Different carrying limits.
      - **A game that is really unwinnable.** Record this as a game bug with
        the evidence from the table dump, as for Ship of Doom C64.
- [x] **Releases that a few bytes put right** are repaired at load
      (`gamefix.c`, a table of database hashes): Appleton, Beatle Quest,
      Dunshalt Donut, Fantasy part 1, Gates of Garralon, Ocean Dancer and
      Orc Island, 12 rows; from a working release of the same game,
      Birthday Surprise (development version), Magical Mystery Tour (first
      release) and Noah (revised); Adventure, whose silver bars are put
      where the original Colossal Cave has them; and Colossal Cave (Anubis),
      where seven faults in the pyramid, the counting of treasures and the
      gazette are put right, 15 × (5 + 10) + 10 coming to the 235 it asks
      for (that walking into the plover room is what sets flag 17, and that
      the gazette belongs in the anteroom, are inferences). Also from a
      working release: London Adventure .tzx (the QUEUE vocabulary record,
      from the .z80; now 100/100), Jason and the Golden Fleece (6 bytes of
      a description, from the Alternate tape), Danger! Adventurer at Work!
      .dsk (8 bytes of object words, from the .cdt), Quann Tulla QUANNTU1
      (carry limit 4, as QUANNTU2) and Island of Spies ISLANDOS (its
      missing SOUTH entry for the mining ground and the strong room's
      SOUTH, from ESPIONI1). Entries a C64 response table lacks are added
      by `add_entries`, which builds a new table after the object words
      (the free space the runner never reads) and points the header at it;
      Ship of Doom's CUT/TIE repair now goes through it too. Fixes can be
      for any machine (`FIXON`). Plain from the game itself: Helm C64 (the
      necropolis's connection pointer, 0x8200 for 0x82C1, where its list
      sits between those of locations 36 and 38) and The Temple Curse C64
      (its `NOTAT 19: CLEAR 0 DONE` comes first among the status entries,
      so the win and the death at 25 after it never run; it is moved to
      the end, an inference, but nothing else prints the win). Left alone, with
      no working release to follow, because the repair would be a guess:
      The Globe (WIN needs the noun-less Three Ultra Globes carried, but the
      status entries `DESTROY 2; CREATE 11` and `DESTROY 11; CREATE 12` only
      drop them where the player is; only `IN ARCH`, repeated, counts flag 21
      up to 3, and `IN` at the computer room door lacks its `GOTO`; a plain
      `SWAP` would swap back on the next turn),
      and Forest of Shadows (flare gun).
- [ ] **Keep the suites green.** After any interpreter change,
      `make -C test check` and `make -C test walk` must both stay green. A
      walkthrough that moves from win to partial is a regression unless its
      note explains why.
