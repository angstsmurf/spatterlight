# AGiliTy: code structure and refactoring TODO

Audit of `terps/agility` as of e2977d736 (2026-12-08). Nothing here has been
changed; every item is a proposal. Line numbers are from that commit.

The safety net for all of it is `make -C test check` (123 walkthroughs,
byte-diffed transcripts) plus `make -C test asan`. Every item below is meant
to leave the goldens byte-identical unless it says otherwise.

Scope note: the engine files are Robert Masenten's 2001 code and Gargoyle
carries the same tree. Items marked **[upstream]** rewrite original code and
make future syncs with Gargoyle harder; items without the mark touch only
code written in this repository.

Order of the sections is the suggested order of work.

**Status (2026-12-09):** every item is done and committed, and so is the
menu mode fix that came out of 4.4. Line numbers below are from the audit
and are now out of date.
Fixes made along the way:
- Querido (the Dutch AGT 1.2 runtime) has 170-byte room records with no noun
  count and no points; `light` follows `locked_door`. We read the English
  layout, which took `end`, `win` and `killplayer` from past the record.
  Checked against Querido's own RUN.EXE in DOSBox-X: with the lamp's noun put
  at that offset in the start room, the original starts in darkness. The
  golden was re-recorded: the inn's cellar is now dark until the lamp is lit.
- `cm_actor`/`scan_for_actor` (`metacommand.c`) indexed `creat_fix[]` with
  non-creature actors (EVERYBODY, -1). This bug is in the 1999 source too.
  Found by `make asan`.
- A fileref leak in the file prompts was fixed. The note that the
  Cosmoserve title came from its own runtime was corrected.


## 1. Broken or stale build paths

- [x] **`Makefile.headless` no longer links.** `agil.c`, `savegame.c` and
  `interface.c` now call `klaus_setup`, `klaus_save`, `klaus_restore`,
  `klaus_restore_bytes`, `klaus_next_part`, `klaus_watch` and
  `game_folder_read`, and the makefile's object list has none of
  `classicsave.o klaus.o klausend.o`. Confirmed by building its object list
  in a scratch folder: seven undefined symbols. `Makefile.glk` has the same
  gap (upstream makefile, not used here).
- [x] **Retire the old headless harness** instead of repairing it.
  `test/README.md:48` already calls it unrelated to the suite. It consists of
  `Makefile.headless`, `os_headless.c` (371 lines, a hand copy of the app's
  CommandScriptHandler on top of `os_none.c`), the `AGT_HEADLESS` branches in
  `token.c:35-40` and `token.c:826-849`, and `agil_headless` plus twenty
  untracked `*.o` files in the source folder. Its one unique check is the
  Shades of Gray pair (991 canonical, 1091 over-1000 script from
  `UITests/Supporting Files`); move those two into `test/harness/games.sh`
  first if they are still wanted (the over-1000 route is the candle loop the
  suite's rules exclude, so probably only the 991 one).
- [x] **One tests folder.** `tests/` (`fonthint_test.c`, `mdthief.log`,
  `shades.log`) and `test/` (the suite) sit side by side. Move the three
  files under `test/` and drop `tests/`.
- [x] **`tests/fonthint_test.c` is a 613-line verbatim copy** of the
  paragraph and font-hint code in `os_glk.c`, with a `GAGT_NOFIX` switch for
  the state before the Phase 4.5 fix. It has already drifted: it knows
  nothing of `list_line` (`os_glk.c:1721`, `1979`, and the hunks in
  `gagt_assign_paragraph_font_hints`). Either delete it (the walkthrough
  goldens now cover the reflow) or make it link the real code; see 4.2.
- [x] **Stale build products in the source folder.** `*.o` and
  `agil_headless` show up in every `git status`. Delete them with the old
  harness; if it stays, make it build into a `build/` folder as `test/` does.
- [x] `Makefile.ifid` / `agt_ifid.c` still build and link (checked). The
  names `agt_ifid.c` (CLI) and `agtifid.c` (library) are one underscore
  apart; rename the CLI to `agtifid_main.c` or move it under `test/`.


## 2. Version predicates

`aver` is compared against a version constant about 160 times in the engine,
in some 40 distinct spellings. The codes are not in release order: 1.82 and 1.83 (6, 7) sit
between 1.35 (5) and 1.5 (8), so "classic, but not 1.8x" cannot be written as
one range, and the recent fixes spell it three ways:

| Spelling | Sites |
| --- | --- |
| `aver<AGTME10 && (aver<AGT18 \|\| aver>AGT18MAX)` | `token.c:52`, `object.c:325`, `runverb.c:1433` |
| `aver<=AGTCLASS && !(aver>=AGT18 && aver<=AGT18MAX)` | `agil.c:493`, `object.c:836` (`CLASSIC_LISTS`) |
| `aver>AGTCLASS \|\| (aver>=AGT18 && aver<=AGT18MAX)` (negated) | `runverb.c:1173` |

They are the same set only because `AGTCLASS+1==AGTME10`.

- [x] Add named predicates next to the `AGT*` defines (`agility.h:710-732`)
  and use them at the sites above:
  - `agt_is_18x()`: `aver>=AGT18 && aver<=AGT18MAX` (ten more sites spell
    this out: `agil.c:295`, `agil.c:796`, `agtread.c:1075`, `agtread.c:1577`,
    `auxfile.c:404`, ...);
  - `agt_is_classic()`: `aver<=AGTCLASS`;
  - `agt_is_classic_runtime()`: classic and not 1.8x, with the one comment
    that says why 1.8x is left out (no source and no runtime to try it on;
    today that reason is given only at `object.c:822-834`).
- [x] `aver<AGT15` appears as "classic file-order commands"
  (`gamedata.c:1250`), "classic redirect by words" (`metacommand.c:735`) and
  "READ prints the short description" (`runverb.c:246`), while the comments
  cite AGT 1.7 source. Name it (`agt_pre_15()`), or record in one place why
  the line is 1.5 here and 1.6 elsewhere.
- [x] `aver==AGTCOS && ver==4` (Shades of Gray's runtime) and
  `aver==AGTCOS && ver!=4` (Cosmoserve's) are spelled out at
  `auxfile.c:425`, `auxfile.c:438`, `runverb.c:1437` and, as plain
  `aver==AGTCOS`, `runverb.c:1160`. Two small predicates would say which
  game's runtime each one is about.


## 3. Code added in this repository

### 3.1 Dutch runtime support is spread over nine files

`dutch_agt` is tested 25 times in `agil.c`, `agtread.c`, `exec.c`,
`gamedata.c`, `parser.c`, `runverb.c`, `interface.c`, `token.c` and
`os_glk.c`. Tables live in `dutch.h` as `static` arrays switched on by
`#define DUTCH_VOC` / `DUTCH_VERBS` / `DUTCH_MSGS` before the include.

- [x] Turn `dutch.h` into `dutch.c` + `dutch.h`: tables defined once, `extern`
  declarations in the header, no selector macros.
- [x] Move the Dutch-only logic there too: `same_word`, `dutch_clause` and
  `dutch_split_verbs` (`agil.c:361-415`), the message lookup loop in
  `gen_sysmsg` (`exec.c:673-682`), the Dutch `print_score` body
  (`exec.c:911-924`), `dutch_directions` (`runverb.c:989`) and `drop_msg`
  (`runverb.c:406`).
- [x] Hard-coded prompts are translated inline with
  `dutch_agt ? "..." : "..."` (`parser.c:906-912`, `agil.c:515`,
  `agil.c:525-536`, `interface.c:663`). Give them ids and look them up in one
  small table (`runtime_str(STR_DO_YOU_MEAN)`), so that the English text has
  one home and a Dutch string that is missing shows.
- [x] `dutch_verbdef[]` must match `verbdef[]` entry for entry and
  `dutch_voc[]` must match `ext_voc[]`; only comments say so. Add a count
  check at start-up, or build both from one list.

### 3.2 `klaus.c`, `klausend.c`, `classicsave.c`

- [x] **`game_folder_read()` is a general helper that lives in `klaus.c`**
  (`klaus.c:236`), with `game_folder()` and `game_base()` beside it. `agil.c`
  uses it for `ORDERFRM.AGT`, which is why every build now needs `klaus.c`.
  Move the three to `filename.c` (which owns `file_context_rec`; `klaus.c`
  reaches into it through its own `FC()` cast, `klaus.c:43`).
- [x] **File slurping is written four times**: `part_read` twice over (Glk and
  stdio arms, `klaus.c:180-231`), `game_folder_read` (`klaus.c:236-270`) and
  `classic_restore` in `test/harness/os_glk_headless.c:160-166`. One
  `read_whole_file(FILE*)` and one Glk stream reader would do.
- [x] **Line splitting of an in-memory text is written four times**:
  `in_line` (`classicsave.c:194`), `classic_text_line` (`classicsave.c:241`),
  `qb_lines` (`klaus.c:281`) and the order form loop (`agil.c:608-615`). They
  differ on purpose in trimming and in the DOS EOF mark, so a shared
  iterator needs those as options.
- [x] `klaus.c` keeps its state in five file statics (`save_loc`,
  `restore_loc` with the special value -2, `kept_loc`, `kept_dsize`,
  `kept_adj`) plus the global `klaus_part`. One struct, and an enum for the
  restore state in place of -1 / -2 / a room number.
- [x] The engine calls Klaustrophobia by name in four places: `setup_game` and
  `run_game` (`agil.c:981`, `1072-1080`), `savegame`/`loadgame`
  (`savegame.c:333`, `366`, `385`) and `writestr` (`interface.c:339`, on
  every string printed, for every game). Consider a small table of hooks
  (`on_setup`, `on_text`, `on_save`, `on_restore`, `on_end`) that is NULL for
  every other game. That keeps the next multi-part game out of `agil.c` and
  takes the string scan out of `writestr`'s path.
- [x] `klaus_restore()` returns `int` 0/1, `klaus_restore_bytes()` returns -1/1,
  `klaus_save()` returns `rbool`. One convention.
- [x] `inter_convert` (`klaus.c:332`): the line offsets 14, 321, 4544, 8 and 5
  appear as bare numbers in the code and again in the comment. Name them
  (`FLAG_LINE0`, `VAR_LINE0`, `NOUN_LINE0`, `NOUN_LINES`, `NOUN_LOC`); the
  same layout is implied by the write order in `classic_save_text`, so the
  constants could be derived there and shared.
- [x] `classicsave.c` writes through file statics `out_buf/out_len/out_cap` and
  reads through `in_p/in_end/in_short`, and `in_line` returns a static
  buffer. A small writer struct and reader struct passed down would make the
  two halves re-entrant and easier to test.
- [x] The declarations for `classicsave.c`, `klaus.c` and `klausend.c` were
  appended to `interp.h` (`interp.h:503-529`). Give them `classicsave.h` and
  `klaus.h`; only `agil.c`, `savegame.c`, `interface.c` and the harness need
  them.
- [x] `klausend.c:exepack_unpack` uses `goto bad` four times for one cleanup;
  fine as it is, but the unpacker is self-contained and could go to
  `common_utils` if another interpreter ever needs EXEPACK.

### 3.3 Other additions in the engine files

- [x] **Hidden parameters passed through statics.** `classic_any_scan`
  (`metacommand.c:731`, set in `scan_metacommand`, read three calls down in
  `classic_redirect_obj`), `list_by_sdesc` (`object.c:895`, set around one
  call in `show_contents`) and the global `list_line` (`interp.h:467`, set
  in `print_obj`, cleared by the front end). Pass the first two as
  arguments; document who clears `list_line`, or make it an argument of the
  output call.
- [x] **`print_order_form` (`agil.c:580-628`)** mixes command matching, file
  reading, line splitting and scoring, and computes `aver>=AGT16 ? 2 : 1`
  twice. Split off the matcher; it also redeclares `look_room()` locally
  (`agil.c:578`) because `agil.c` does not include `exec.h`.
- [x] **Game title fix-ups in `auxfile.c:read_ttl`** (`auxfile.c:300-440`):
  the two Shades of Gray credit tables, the Cosmoserve 97 box detector and
  the 1.8x `$` rule all run inside the reader. Move them into one
  `fix_title(buff,height)` step with a function per game.
- [x] **Cosmoserve 97's title is described twice**: the finished lines in
  `auxfile.c:348-353` (`coscredit[]`, rows 5/6/7/10) and the typing script in
  `os_glk.c:4404-4577` (`GAGT_COSMOS97_TITLE`, 170 steps, rows 6/7/10 in a
  different origin). The two are tied by `title_anim==1`, a bare int
  (`agility.h:567`). Make `title_anim` an enum, and either derive the
  finished lines from the last state of the script or keep both tables in
  one file with one coordinate origin.
- [x] **Three RNG implementations in `token.c:795-869`** behind
  `#ifdef GLK / AGT_HEADLESS / else`. The first two are the same code but for
  one line. With the old harness gone (section 1) this is one Glk arm and
  the upstream arm.
- [x] `cond_turns()` (`token.c:50`), `load_weight()` (`object.c:323`),
  `open_loc()` (`token.c:279`) and `in_scope_noflag()` (`object.c:475`) are
  good small helpers; keep that pattern for the remaining inline version
  branches in `exec_verb` (`runverb.c:1432-1440`), `game_end`
  (`agil.c:486-494`) and `print_obj` (`object.c:946-975`), where three
  version rules are now folded into one if/else chain.
- [x] `check_comb` is the name of two different static functions
  (`parser.c`, one argument; `gamedata.c:1300`, three arguments) and
  `classic_get_comb` is called before each. Fold the `classic_get_comb` test
  into both, or rename one.


## 4. `os_glk.c` (7708 lines, one file; now split, 4.1)

Simon Baldwin's Glk port, since grown by about 2000 lines here (title screen
in the grid, Cosmoserve typing, list handling, Unicode).

### 4.1 Split it by its own section banners

The file already falls into parts that barely know each other. Suggested
files, with present line ranges:

| File | Lines | Contents |
| --- | --- | --- |
| `os_glk_util.c` | 185-360 | fatal, malloc, strcasecmp, debug |
| `os_glk_charset.c` | 500-860 | code page 437 to ISO/Unicode tables |
| `os_glk_status.c` | 870-1200 | status line |
| `os_glk_style.c` | 1290-1740 | attributes, style selection |
| `os_glk_buffer.c` | 1750-2060 | string and page buffer, `agt_puts`, `agt_newline` |
| `os_glk_reflow.c` | 2077-3410 | paragraphs, font hints, special paragraphs |
| `os_glk_display.c` | 3410-3990 | display, flush, `agt_clrscr` |
| `os_glk_title.c` | 3996-4900 | delays, title screen, boxes |
| `os_glk_commands.c` | 4917-6120 | `glk ...` commands, abbreviations |
| `os_glk_input.c` | 6121-6450 | `agt_input`, `agt_getkey`, events |
| `os_glk_files.c` | 6471-6980 | options, file prompts |
| `os_glk.c` | 6984-end | startup, `glk_main` |

Costs to plan for:
- `test/harness/os_glk_headless.c` `#include`s `os_glk.c` whole and renames
  `agt_input` with a macro (`os_glk_headless.c:66-68`). After a split it
  would link the parts and wrap `agt_input` at link level or through a hook
  pointer.
- about 180 `static` functions and variables need an internal header
  (`os_glk_internal.h`), as Scarier's port has.
- each new file is a pbxproj entry.
- Gargoyle's copy is one file; this ends line-level syncing with it.

*Done:* split as in the table into eleven files plus `os_glk.c`, sharing
`os_glk_internal.h` (types, shared state, prototypes by file). The harness
links the parts; `test/Makefile` builds `os_glk_input.c` with
`-Dagt_input=gagt_harness_agt_input`. The new files are in the pbxproj.

### 4.2 The reflow code

- [x] **`gagt_assign_paragraph_font_hints` is 423 lines** (`os_glk.c:2588`):
  nine numbered phases (1, 2, 3, 4, 4.5, 5, 6, 7, 8) in one body sharing a
  dozen locals. One function per phase, each returning whether it settled
  the paragraph.
  *Done:* one helper per phase; the phase comments head each helper.
- [x] The whole paragraph and font-hint section makes no Glk call. Once it
  is its own file (4.1), `fonthint_test.c` can link it in place of its copy
  (section 1).
  *Done:* moot: `tests/fonthint_test.c` is gone (section 1).
- [x] `gagt_find_paragraph_end` (108 lines, `os_glk.c:2190`) and
  `gagt_select_style` (112 lines, `os_glk.c:1530`) are the next longest;
  lower priority.
  *Done:* `gagt_select_style`'s two copies of the fixed-width fallback chain
  are one `gagt_fixed_width_style`. `gagt_find_paragraph_end` is left as it
  is: most of it is comments and ASCII pictures around a plain decision tree.

### 4.3 Title screen and delays

- [x] **Three copies of "wait on a timer, stop at a key"**: `agt_delay`
  (`os_glk.c:3996`), `gagt_title_delay` (`os_glk.c:4115`) and
  `gagt_title_wait` (`os_glk.c:4582`). The last is the simplest and takes
  milliseconds; the other two can call it.
  *Done:* `gagt_title_wait` is the one timer loop. The reveal pause is now 120 ms.
- [x] `gagt_title_reveal_wanted` (`os_glk.c:4099`) repeats the gating in
  `agt_delay`; share one `gagt_delays_enabled()`.
- [x] `GAGT_COSMOS97_TITLE` is 170 lines of data in the middle of the code;
  move it to the end of the file or to its own include. (Each step rewrites
  the whole line as C_RUN.EXE does, so do not compress it.)
  *Done:* in `os_glk_cosmos97.h`.

### 4.4 Dead configuration

- [x] `GLK_ANSI_ONLY` (`os_glk.c:53-81`, `6605-6647`, `6676-6752`), the IFP
  plugin code (`os_glk.c:7452` on) and the classic MacGlk section under
  `TARGET_OS_MAC` (`os_glk.c:7636-7708`) are never built. The last one is
  actively in the way: the macOS SDK defines `TARGET_OS_MAC`, and the test
  harness has to include `TargetConditionals.h` and `#undef` it
  (`os_glk_headless.c:16-25`) to keep that section out. Remove the three.
- [x] `gagt_workround_menus` / `gagt_workround_fileexist`
  (`os_glk.c:386-460`) are workarounds for old library bugs; check whether
  either is still needed.
  *Done:* both still needed; noted at each. `fileexist()` in `filename.c`
  still passes nofix=1. With menus enabled (a game with a `.VOC` file, e.g.
  Hotel), choosing a noun verb from the menu is a heap overflow under ASan:
  `menu_cmd()` in `parser.c` leaves the parse records' noun and adj fields
  unset and `num_name_func()` indexes `dict[]` with them. Filling them with
  `make_parserec()` moves the failure on: a global or flag noun from the
  menu reaches `genvisible()` as D_NOUN with a negative number and stops in
  `fatal()`.
  *Menus fixed (2026-12-09):* `menu_cmd()` builds its records as the parser
  does (D_GLOBAL, D_FLAG, D_END for empty slots), and `gagt_workround_menus`
  is gone. A line typed at a menu's "Choice:" that is not a number runs as a
  command, since Holmes starts in menu mode with no Menu entry to leave by.
  See `test/LOG.md`.
- [x] `gagt_command_help` is 198 lines of `if (strcmp...)` and print calls
  (`os_glk.c:5718`); a table of command name and help text would halve it.
  *Done:* a table of commands and their help text.
- [x] `gagt_styled_string` is declared at `os_glk.c:3426` and defined at
  `3906`; goes away with 4.1.
  *Done:* its prototype is in `os_glk_internal.h`.


## 5. Upstream engine code **[upstream]**

Lower priority: each of these is worthwhile only if the tree is going to
keep diverging from Gargoyle's anyway. The fixes of 2026-12-08 suggest it
will.

- [x] **Verb numbers are bare integers** in about 40 comparisons:
  `vnum==31` (TELL), `vb==36` (PUSH), `vb==15` (OPEN), the list at
  `runverb.c:1108-1117`, the `switch(vb)` in `exec_verb`, `vb==11 || vb==12`
  in `token.c:409`. An enum in `interp.h` in `verbdef[]` order would name
  them, and section 3.1's table check could use its last member.
  *Done:* `verb_id` in `agility.h` (`VERB_NORTH` ... `VERB_DIR_ADDR`, which is
  now `DIR_ADDR_CODE`); `reinit_dict` asserts that `verbdef[]` has exactly
  that many entries. `set_verbflag`, the change_locations/magic_word
  spacing in `agil.c` and `v_go(VERB_SPECIAL)` use it too.
- [x] **Locations 1 (player) and 1000 (worn)** are bare numbers in about 50
  places (`object.c`, `runverb.c`, `token.c`). `LOC_PLAYER` / `LOC_WORN`.
  *Done:* 81 sites in 12 files. Left alone: the 1000s that are action
  opcodes, message bases or redirect values, and the format readers.
- [x] **`exec_cond` and `exec_action` (`token.c:318`, `495`; 155 and 259
  lines)** switch on raw opcode numbers whose names exist only in
  `gamedata.c`'s `cond_def[]`/`act_def[]`. An X-macro list would give both
  the table and an enum.
  *Done:* `opcodes.h` holds the three lists (`AGT_COND_OPS`,
  `AGT_ACT_OPS`, `AGT_END_OPS`); `gamedata.c` expands them into the tables
  (preprocessed output unchanged) and checks at compile time that the enums
  end at `MAX_COND`, `PREWIN_ACT` and `MAX_ACT`. `token.c`,
  `metacommand.c`, `disassemble.c`, `agtout.c` and `agtread.c` use
  `COND_*`/`ACT_*`. The readers' old-to-new remap tables in `gamedata.c`
  keep their numbers, which belong to the old formats.
- [x] **`exec_verb` (`runverb.c:1238`, 236 lines)**: split into object swap,
  metacommand cycle, built-in dispatch and end of turn. The classic
  additions (`classic_check_if_here`, the default-verb messages) would then
  sit in the dispatch step alone.
  *Done:* `swap_iobj_to_dobj`, the existing `metacommand_cycle`,
  `run_builtin_verb` (checks and the verb switch; false means stop with no
  end of turn) and `finish_turn`; `exec_verb` is 40 lines. Missed bare verb
  numbers named on the way: `save_vb==30` (`VERB_QUIT`), `OLD_VERB+11`
  (`VERB_REPLAY_STEP`, as upstream) and `OLD_VERB+3` (`VERB_UNDO`).
  Two upstream oddities fixed afterwards: `checkgram` no longer exempts
  REPLAY STEP from "doesn't take an object" (REPLAY n already passes, a
  bare number leaving `dobj` 0), and RESTART with no restart state stops
  instead of falling through to NOTIFY.
- [x] **`run_metacommand` (`metacommand.c:442`)** returns 0-5 and -2 with the
  meanings in a comment; `scan_metacommand` returns another such set. Enums.
  *Done:* `meta_result` in `exec.h` serves both (scan returns four of its
  values); `exec_instr`'s 100-103 are `INSTR_END+META_*`, with `INSTR_OK`
  and `INSTR_FAIL`. The AFTER scan's bare 57 is `VERB_AFTER`.
- [x] **`parse_cmd` (`parser.c:1195`, 162 lines, one `goto TELLHack`)** is a
  sequence of rewrite rules (TELL x TO, TURN x ON, pre-Magx preposition
  reparse, SHOW, smart LOOK). One function per rule, applied in order, would
  make the version conditions on each visible and remove the goto.
  *Done:* `parse_actor_and_verb`, `parse_verb_args`, the rules
  `rule_tell_to` (true = rescan, replacing the goto with a loop),
  `rule_turn_noun_on`, `rule_premagx_noun_as_prep`,
  `rule_premagx_copy_object`, `rule_show_and_look`, then
  `check_parsed_cmd`. `parse_cmd` is 15 lines.
- [x] **`read_agx` (350 lines), `try_read_da1` (273), `deduce_sizes` (161)**
  in `agxfile.c` / `agtread.c`: long, but linear and stable; leave unless a
  format change forces a visit. The Dutch detection inside `try_read_da1`
  (return -1 to restart, `agtread.c:1361-1370`, reset at `1541`) overloads a
  return value that otherwise carries an `aver`; give it its own flag.
  *Dutch part done earlier:* `try_read_da1` returns `DA1_IS_DUTCH` /
  `DA1_READ_OK` (`agtread.c:1200`), and `dutch_agt` is the flag.
- [x] **Globals**: roughly 190 variables declared through the `global` macro in
  `agility.h` (110), `interp.h` (70) and `exec.h` (7), defined by whichever
  file defines `global` empty. Not worth unpicking wholesale; do stop adding
  to it (`dutch_agt`, `title_anim`, `list_line`, `klaus_part` are all recent)
  and put new state in the module that owns it.
  *Done for the recent four:* `dutch_agt` is defined in `agtread.c`,
  `title_anim` in `auxfile.c` and `list_line` in `object.c`, each `extern`
  in its header; `klaus_part` had already gone. The upstream globals stay.
- [x] **PURE_* flags**: 22 behaviour switches, several of which now overlap
  with version rules (`PURE_GRAMMAR` at `runverb.c:1062` together with
  `aver<=AGTCLASS`). Write down, in one table, which are user options and
  which are really "as the original did", since the second kind should be
  version predicates (section 2).
  *Done*, as a table; no code changed. "1 = original" means the flag set
  to 1 does what the AGT runtimes did. Options are `.cfg` keywords
  (`auxfile.c:177-204`, `agil.c:282-283`).

  | Flag | Default | Option | Set by version | Uses |
  |---|---|---|---|---|
  | `PURE_AFTER` | 1 | `pure_after` | 0 for 1.8x (`agtread.c:1593`, old AGX `agxfile.c:930`) | exec, runverb |
  | `PURE_ROOMTITLE` | 1 | `roomtitle` | 0 for ME 1.0+ (`agtread.c:1607`) | exec |
  | `PURE_DISAMBIG` | 1 | `smart_disambig` | 0 for 1.5+ (`auxfile.c:242`) | parser |
  | `PURE_DOT` | — | none (`FORCE_PURE_DOT`) | from the dictionary; 0 for 1.8x (`agil.c:762`) | agil |
  | `PURE_GRAMMAR` | 1 | `check_grammar` | no; `runverb.c:1059` adds `aver<=AGTCLASS` for the Push quirk | runverb |
  | `PURE_ANSWER` | 0 | `pure_answer` | no | exec |
  | `PURE_TIME` | 1 | `const_time` | no | exec |
  | `PURE_AND` | 1 | `fix_multinoun` | no | exec |
  | `PURE_METAVERB` | 1 | `fix_metaverb` | no | runverb |
  | `PURE_SYN` | 0 | `pure_synonym` | no | parser |
  | `PURE_NOUN` | 0 | none | no | parser |
  | `PURE_ADJ` | 1 | `adj_noun` | no | parser |
  | `PURE_DUMMY` | 0 | `pure_dummy` | no | agil, parser |
  | `PURE_SUBNAME` | 0 | `pure_subroutine` | no | agil |
  | `PURE_PROSUB` | 0 | `pronoun_subs` | no | exec |
  | `PURE_HOSTILE` | 1 | `block_hostile` | no | runverb |
  | `PURE_GETHOSTILE` | 1 | `get_hostile` | no | runverb |
  | `PURE_ALL` | 1 | `expand_all` | no | parser |
  | `PURE_OBJ_DESC` | 1 | `object_notes` | no | object |
  | `PURE_ERROR` | 1 | `error` | no | exec, metacommand, token, runverb |
  | `PURE_SIZE` | 1 | `ignore_size` | no | object |
  | `PURE_SYSMSG` | 1 | `default_errors` | no | exec |
  | `PURE_PROPER` | 1 | `proper_creature` | no | object |
  | `PURE_INPUT` | 1 | `input_bold` | no | interface (display only) |
  | `PURE_TONE` | 0 | `tone` | no | token, os_glk (sound only) |

  Only the first four are really "as the original did" and set per version;
  each is still also a user option, and most of the defaults are
  `PURE_*=1` = original behaviour. Several defaults of 0 are not original:
  `PURE_SYN`, `PURE_NOUN`, `PURE_DUMMY`, `PURE_SUBNAME`, `PURE_PROSUB` and
  `PURE_ANSWER` are AGiliTy's own choices. `PURE_DISAMBIG` and
  `PURE_ROOMTITLE` are not quite version rules either. `read_config` clears
  `PURE_DISAMBIG` for 1.5+ at the start of every last-pass read, even with
  no file, so the game's `.cfg` (`agil.c:934`) can keep 1.5+ disambiguation
  pure, but the global one read before it (`agil.c:912`) cannot. Leave them as flags: turning them
  into section 2 predicates would take the user option away. `PURE_BOLD` was
  commented out in `auxfile.c` and `PURE_WEAR` was a constant 1 whose 0
  branch was unfinished; both are gone, the 1 branches kept (so REMOVE
  NOUN still puts the object in the inventory where the other removals
  drop it).
- [x] Stray declarations in `.c` files: `extern parse_rec *save_lnoun`
  (`agil.c:1030`), `extern integer dobj, iobj, actor` (`disassemble.c:54`),
  `extern const char *extname[]` (`interface.c:705`), `extern rbool
  use_bios` (`interface.c:1087`, DOS only). Move to headers or delete.
  *Done:* `dobj/iobj/actor` and `extname[]` are in `agility.h`, `save_lnoun` is in `exec.h`, and the MSDOS `/b` switch is gone.
- [x] Platform conditionals for systems nobody builds: `MSDOS`, `MSDOS16`,
  `force16`, `LOWMEM`, `DOSFARDATA`, `OMEGA`, `NEXT`, `HPUX`, `SUN` in
  `config.h`, `filename.c` (30 `#if`s), `interface.c` (27) and `util.c` (18).
  Removing them is mechanical but touches most upstream files.
  *Done* with `unifdef -U` for those plus `MSDOS32`, `__MSDOS__`, `_DOS`,
  `AMIGA`, `_DCC` and `__DJGPP__`; `DOSFARDATA` and the orphaned comments
  went by hand. `LINUX`, `_WIN32`, `PLAIN` and `UNIX` stay.


## 6. Files nothing builds

Not in the Xcode project, not in `test/Makefile`:

- `os_dos.c`, `os_dos16.c`, `os_curses.c`, `os_termcap.c`, `os_linux.c`,
  `os_none.c` (10,690 lines together). `os_linux.c` and `os_termcap.c` differ
  in two lines (the header comment and line 1185).
- `Makefile.dos`, `Makefile.linux`, `Makefile.plain`, `Makefile.glk`,
  `readme.dos`, `readme.linux`, `linux_pict`, `agility.hdr`.

- [x] Decide: delete them, or move them to an `upstream/` folder so the
  folder listing shows what is built. `agtout.c` and `agt2agx.c` are still
  used (the test notes rely on agtout dumps; agt2agx is a target) and stay.
  *Done:* moved to `upstream/`; `Makefile.tools` builds agtout, agt2agx and
  agtifid.


## 7. Test harness

- [x] `test/harness/games.sh` rows carry their status in a trailing comment
  of up to several hundred characters. Move the long notes to `STATUS.md`
  and keep `WON n/m` in the row, or make the status a fifth field that
  `run_walkthroughs.sh` can print and check.
  *Done:* the status (`'WON 1001/1000'`) is a fifth field; the runner checks
  its form, prints it after PASS and totals WON/PARTIAL/NOWIN. The notes are
  comment lines above each row.
- [x] `test/STATUS.md` (350 lines) mixes open work with findings that have
  since been fixed (the dated sections from 2026-12-07 and 2026-12-08).
  Split into open items and a log.
  *Done:* `STATUS.md` keeps where the games stand and ends with the open
  questions; the dated findings are in `test/LOG.md`, oldest first.
- [x] `test/Makefile` repeats each compile rule for the plain and the ASan
  build; one pattern rule with a per-target flags variable.
- [x] The harness-only `#classicsave` / `#classicrestore` commands
  (`os_glk_headless.c:70-198`) are fine where they are (the decision was to
  keep them out of the app); they would shrink by half with the shared file
  helper from 3.2.
  *Done:* they already use `read_whole_file()`; what is left is messages.
