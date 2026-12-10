# UnQuill: refactoring TODO (third pass)

This list comes from a read-only review on 2026-12-11. No code was changed.
Two earlier passes are done, and their lists were deleted in 6e3e12cff. This
pass looks at what is left and at the code added since then: font finding,
CHARS from the loaders, inline pictures and Gargoyle.

**Safety net.** After every item, `make -C terps/unquill/test test` must give
the same results: check, walk, pictures, findcheck and layoutcheck.
test/Makefile takes `../*.c` by wildcard. A new file still has to be added to
the Xcode target by hand.

**Not reopened** (already decided):
- no QuillDB/QuillState structs
- `uchar`/`ushort` stay, with no stdint.h
- `SCREEN_COLS` stays a macro
- `koi7`, `vocab_lower`, `early_counts` and `c64_saves` stay outside `struct runner`
- `img_word`, `safe_word` and `probe_word` stay as bounded reads
- parts.c's `same_extension` stays
- John Elliott's original files keep their full GPL header

---

## 1. Possible bugs (look at these first)

- [x] **`objpos[255]` was one past the end.** With `NOBJPOS` at 255,
      `objpos[255]` was `flags[NFLAGS + 255]`, one past `flags[]`. A
      database byte of 255 reached it in DESTROY, CREATE, SWAP and PLACE,
      in the object conditions and in `present()`.
      *Done: `NOBJPOS` is 256, so every operand byte has a slot.
      `initgame`'s counter is an `int` now (as a `uchar` the loop to 256
      never ended; the warnings build catches that). The C64 save copies
      `NFLAGS + C64_SAVE_OBJS`, its own 256 slots. Slot 255 used to be left
      0; it now holds the position `initgame` copied there. The Spectrum
      save and RAMSAVE keep `SAVE_OBJS` and are unchanged. The suite is
      unchanged. A C64 save of Blizzard Pass (297 bytes) loads back with
      the room and the inventory.*
- [ ] **The transcript is closed in only one place.** `quit_game`
      (unquill.c:143) says it is where "closing a transcript, say" goes.
      But `scriptstr` is closed only by `script_toggle` (unquill.c:175), and
      `die()` → `quit_game` (unquill.c:138) leaves it open. `glk_exit`
      cleans up, so nothing is lost today. Still, either do it in
      `quit_game` or fix the comment.

## 2. `condact.c`: `runact` (271 lines) and `condtrue`

- [x] **Operands were fetched with `zmem(++ccond)` all through the
      cases.**
      *Done: `runact` reads each action's operands into `op[2]` with
      `act_operands_of()`, using the same CPC INK rule as `act_operands()`.
      `condtrue` does the same with `cond_operands()`, one line per
      condition. ccond is left on the last operand, as before, so an
      unknown action still reports its own byte. INK, PAPER, BORDER and
      MESSAGE no longer step past their operands by hand.*
- [ ] **The "move an object" step is written out three times.** DESTROY,
      CREATE and PLACE each have `if (objpos[o]==LOC_CARRIED) NUMCAR--;
      objpos[o]=...` (condact.c:491, 498, 511). `do_drop` (condact.c:156)
      has it too. One `move_object(o, where)` would cover all four.
- [ ] **INVEN, TURNS and SCORE are inline in the switch**
      (condact.c:~300-330), while GET/DROP/WEAR/REMOVE have `do_*` helpers.
      Move them out as `do_inven`, `do_turns` and `do_score`. PLUS/MINUS
      use inline blocks with locals; those can go the same way.
- [ ] **AUTOW and AUTOR repeat the WEARABLE check.** Fold it into
      `do_wear`/`do_remove` as AUTOG/AUTOD do.
- [x] **`condtrue` was in the old formatting.** *Done with the operand
      change.*

## 3. Hand-off between parts: move it out of `savefile.c`

- [ ] **savefile.c holds both the save formats and the hand-off state
      machine.**
      - The formats are `pack_state`, the C64 save and the checksum.
      - The state machine is `in_process_table` (set from playgame.c:191),
        `kept_at`, `end_at_prompt`, `player_loaded`, `load_part`
        (savefile.c:267), `save_parts_reset` and `save_part_over`.
      - parts.c has the part files, and partflow.c the flow.

      Move the state machine to partflow.c, or to a new `handoff.c`, so
      that savefile.c is only "bytes ↔ state" plus the prompts.
- [ ] **`loadgame` is 86 lines** (savefile.c:282) and works out the format
      inline. A `read_save(strid_t, uchar *buf)` that returns
      `SAVE_SPECTRUM / SAVE_C64 / SAVE_BAD` would leave `loadgame` with the
      prompt, the result and the "not suitable" path.
- [ ] **The "prompt for a fileref, open a stream, destroy the fileref"
      pattern appears three times:** `savegame`, `loadgame` and
      `script_toggle` (unquill.c:175). One `open_by_prompt(usage, mode)`
      would replace them.
- [ ] Comment indentation is off at savefile.c:290, 294-307 and 361.

## 4. Output layering: name the four layers

- [ ] **There are four ways to put out a character, and a caller can't
      tell which one to use:**
      - `opch32`/`opgfx` (output.c) are the game's text: padding, wrap and
        edge handling.
      - `put_ch`/`put_str`/`put_line_break` (screen.c:78-106) go through
        capture.
      - `out_char`/`out_string` (screen.c:45-56) go straight to the window.
      - `text_char` (text.c:42) decodes.

      playgame.c mixes them: `opch32('\n')`, `put_ch('\n')`,
      `put_line_break()` and `put_str`. Either write a short layering note
      at the top of output.h and screen.h (who calls what, and why), or
      rename to show it: `game_ch` / `cap_ch` / `win_ch`. The note costs
      nothing. A rename touches about 150 call sites, so do it only with
      the note.
- [ ] **`status_begin`/`status_end` capture the location's description,
      not a status line** (screen.c:156, 517). The status line is
      `status_bar` (screen.c:553). Rename them `describe_begin`/`_end`
      or `capture_description_*`.
- [ ] **`status_end` and `status_bar` each open `statuswin`** (screen.c:522,
      565), with heights 0 and 1. One `status_grid(rows)` would open it or
      set its size.
- [ ] **"Trim, NUL-terminate, print" of `cap.text` appears three times**
      (screen.c:540-545, 573-577, 628-632). A `cap_text_cstr()` that adds
      the NUL would do; `sb_putc(&cap.text, '\0')` grows the length each
      time.
- [ ] **output.c's `op_*` statics are loose.** `op_space`, `op_linefeed`,
      `op_keep_space`, `op_space_held`, `op_prev`/`prev2`/`prev3`,
      `op_back_over_space` and `op_word*` sit beside the `pad` and `edge`
      structs from the last pass. They could be one `static struct op`.
      `opgfx` writes `op_space` and `op_linefeed` by hand, where
      `op_at_line_start()`-style helpers exist.
- [ ] **`pad_resolve` uses `sb_putc` to grow the buffer and then
      `memmove`s inside it.** This is subtle; add an `sb_insert(sb, at,
      c)` beside `sb_putc` (screen.c:60).

## 5. `playgame.c`

- [ ] **`doproc` (playgame.c:350):**
      - It walks an entry with `zmem(table++); zmem(table++);
        zword(table++); table++`. Read the entry at `table` and then do
        `table += 4`.
      - Rename `td1` → `ran_any` and `all` → `run_all`.
- [ ] Comment indentation in `playgame` is off at playgame.c:177-180,
      207-208 and 240.
- [ ] `autobj` (playgame.c:378) has its comment at the end of its
      signature line. Move it to a block comment above, like the others.

## 6. `unquill.c`

- [ ] **`usage()` (unquill.c:224) repeats the option text of
      `glkunix_arguments`.** Build it from that table, or keep one copy.
- [ ] **`report_parts` (unquill.c:420) uses literals.** It prints `6912`
      where `ZX_SCREEN_SIZE` exists, and indexes a local `archs[]` behind
      `arch < 3`. A `arch_name(arch)` beside the `ARCH_` enum would also
      serve dump.c and the log lines.
- [ ] **`tape_part`, `tape_parts`, `part_wanted` and `parts_medium` are
      loose globals.** `tape_part` is both the `-p` option and the part
      being played. Separate the two and put them in one `struct parts_now`
      owned by partflow.c.
- [ ] **partflow.h declares `reset_database`, `reload_database` and
      `load_tape_part`, which live in unquill.c (376-396).** Move them to
      partflow.c, or move the declarations to a header for unquill.c.
- [ ] unquill.h's comment lists the module headers by hand. Drop the list
      or make sure it is complete.

## 7. Spectrum system variables are bare numbers

- [ ] **The same addresses appear as literals in several files:**
      - `23606`/`23607` (CHARS): font.c:79, load_disk.c:87, and zxfind.c
        lines 584-588, 618-627, 695-700 and 1300-1322.
      - `23675` (UDG): unquill.c:306.
      - `23693` (ATTR_P): screen.c:118.

      vises.c defines its own `CHARS 0x5C36` and `ATTR_P 0x5C8D`.
      - Put `ZX_CHARS`, `ZX_UDG` and `ZX_ATTR_P` in one header (zxfind.h
        or a small `zxsys.h`).
      - Add a `zx_set_chars(img, addr)` for the five places that write lo
        and hi by hand.

## 8. `zxfind.c` (1826 lines)

- [ ] **It is now four layers in one file:**
      - signature and database checks
      - TZX/TAP walking and `zx_tape_image`
      - BASIC and CHARS/font finding (the 2026-11 work)
      - disks: MF3, +3, Z128, MGT and TRD

      babel builds it too, so a split has to change babel's makefile as
      well. Suggested split: `zxtape.c` (tzx_next, the walk, `struct
      tape`, `zx_tape_image`), `zxdisk.c` (§ "Disks" on) and `zxchars.c`
      (`zx_basic_chars`, `zx_snapshot_chars`, `zx_code_chars`,
      `zx_image_chars`, `zx_font_fits`). Do the cheaper alternative first:
      section headers and a list of contents at the top of the file.
- [ ] **`zx_tape_image` (zxfind.c:1230, 104 lines)** keeps short blocks in
      locals `stub[8]`/`stublen[8]` (a bare 8) next to `struct tape`. Its
      last 35 lines choose CHARS. Move the stubs into `struct tape` and the
      tail into `tape_set_chars(t, charsby)`.
- [ ] **zxfind.c and cpcfind.c (cpcfind.c:180) each define their own
      `struct tape`.** This is legal across TUs but confusing in a
      debugger and in grep. Rename them `zx_tape_state` and
      `cpc_tape_state`.

## 9. Debug logs from the environment

- [ ] **Three logs open themselves the same way:** a `static FILE *log;
      static int tried;` and `getenv` once.
      - `raw_log` reads UNQUILL_RAWLOG (output.c:201).
      - `layout_log` reads UNQUILL_LAYOUTLOG (screen.c:373).
      - `accent_log` reads UNQUILL_ACCENTLOG (font.c:302).

      One `FILE *env_log(const char *var, const char *mode)` in a shared
      file would replace the three, with the mode ("w" or "a") kept as it
      is. Also list the variables in one place, the head of unquill.h or
      test/README: today they are documented only beside their readers.
      `UNQUILL_C64_SAVES` and the `UNQUILL_CLI_*` variables belong in the
      same list.

## 10. Pictures

- [ ] **`vises_draw` and `strumpf_draw` (picwin.c:377-387) exist only to
      set `*paper = 0`.** Give `vises_render` and `strumpf_render` the
      `(loc, scr, int *paper)` signature that `ill_render_location` has,
      and the wrappers go.
- [ ] **Long functions that are ports of Z80 code:** `fill` (vises.c:484,
      160 lines), `command` (vises.c:651, 132), `draw_line` (vises.c:140,
      111), `ill_render` (illustrator.c:330, 128). They follow the
      original routines branch for branch, which is what the picture
      goldens check. **Leave them as they are.** At most, add comments
      that give the Z80 address of each block, where they are missing.
- [ ] **`colour_cells_image` (glyphs.c:492, 123 lines)** does three things:
      it builds the cells' pixels, looks them up in the memo, and writes
      and draws the image. Split them into `colour_cells_pixels` and
      `colour_cells_draw`.
- [ ] **`tiff_write` (glyphs.c:68, 153 lines)** writes its IFD entries one
      by one by hand. A table of `{ tag, type, count, value }` with one
      loop would take it to about 60 lines. The pictures test hashes the
      output, so any slip would show.

## 11. Smaller items

- [ ] **The game-state extras are listed in three places:** `initgame`
      (playgame.c:43), `save_undo`/`apply_undo` (undo.c:69-108), and
      `pack_state`/`font_pack_state`. The extras are `maxcar1`, `alsosee`,
      `fileid`, the CHARS and `cpc_inks`.
      - `save_undo` copies its fields inline. Add a
        `capture_undo(UndoState *)` to mirror `apply_undo`, so that a new
        field is added in two adjacent functions.
      - Add a comment at each of the three places naming the other two.
- [ ] input.c:58-63: `do_pause`'s comment is above `beep()` (input.c:72),
      not `do_pause` (input.c:85). Move it down.
- [ ] meta.c:
      - The META_RESTART comment says "glk_main restarts the game". The
        restart is done by `run_game`/`after_play`.
      - `end_game_prompt` (meta.c:200) has a stray `{ }` block and a comment
        indented one level too deep.
- [ ] screen.c:250: `int dash;` is declared alone after a blank line in the
      middle of the `held` block's declarations. Merge it with `ll, rl`.
- [ ] font.c:214-222: `font_joined` has two comment blocks one above the
      other, and the first one describes the function below the table.
      Move it down to `font_joined` (font.c:233).
- [ ] **font.c:97-102 spells out the PAUSE 7-only byte pattern inline**,
      while the full pattern is `pause_font_code_at`. Add a matching
      `pause7_code_at(a)` so that `font_init` reads as two searches.

## 12. Still open from the last pass

- [ ] **A shared headless Glk in `common_utils/test`** to replace
      cli_glk.c (681 lines) and the same stubs in Scott, Plus, Taylor and
      Bocfel. This is a cross-terp job, so do it on its own and not as
      part of this list.

---

## Suggested order

1. ~~§1 (`NOBJPOS`), with §2's operand fetch~~: done.
2. §7 and §9: mechanical, with little risk.
3. §3: the hand-off move. The walkthroughs that cross parts cover it.
4. §4: the layering note first. Rename only if the note isn't enough.
5. §5, §6, §11: small fixes, a batch at a time.
6. §8 and §10, when someone is working in those files anyway.
