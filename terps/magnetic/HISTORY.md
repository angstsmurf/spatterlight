# Magnetic — history of the work on the loaders

Two related projects:

1. Running games straight from the original releases (disk images or a DOS
   install folder) instead of from a pre-built `.mag` + `.gfx`.
2. Supporting more of the Magnetic Windows (MW) front end: the item windows
   ("visual inventory"), automap, compass, clickable pictures and music.

Facts marked *(verified 2026-10-20)* were checked against the Wonderland
releases (DOS 1.21, Amiga 1.27f, Atari ST) while converting them by hand. Facts
marked *(unverified)* are guesses to be checked first.

---

## Part 1 — Running games from original media

### Done (2026-11-27)

- `emu.c` `ms_init_mem()` beside `ms_init()`; both share `ms_init_streams()`.
  The `.gfx`/`.snd` readers go through `struct ms_stream` (file or memory).
  Old and new `emu.c` give identical transcripts and picture checks for
  Wonderland, Pawn and a MaPi game, with and without `SAVEMEM`.
- `Generic/loader_mw.c` + `loaders.h`: MW DOS loader for Wonderland 1.21 and
  the Collection (Corruption, Fish!, Guild). It takes any `.RSC` member or a
  folder with one set, and builds `.mag`, MaP2 `.gfx` (VGA pictures and
  animations) and `.hnt`. The Collection hints come from the shell set `S`.
  - `.mag` byte-identical to `xtractmw` output for all four games.
  - Every picture/animation identical to `mw2gfx.py`'s.
- `BOOT.RSC` and `USER.RSC`, the program's own resources outside the
  numbered sets, are taken too (2026-11-29): they stand for the game in their
  folder, and in the Collection's folder for the first on its menu (Guild,
  then Corruption, then Fish!). The library entry is the game's `TWO` file.
- `glk.c` runs a game from an `.RSC` path via `ms_load_original()`.
- App: `rsc` is in `gGameFileTypes`; `GameImporter` identifies a set
  in-process with `ms_identify_original()` (no babel) and stores it as its
  `TWO` file. `loader_mw.c` is linked into the app target.
- `test/magtest.c`: headless harness. `--orig PATH`, `--dump DIR`,
  `--identify PATH`, `--gfxcheck`, `--hints`, `--mem`; plays `.rec`
  walkthroughs. Build: `cc -O2 -I../Generic -o mt magtest.c ../Generic/emu.c
  ../Generic/loaders.c ../Generic/loader_mw.c ../Generic/loader_msdos.c`.
  - The `.rec` walkthroughs play to the end from the original files; see
    the transcript tests under Tests.

- Loader layout: `loaders.c` holds the `loaders.h` entry points and tries
  each loader in turn (`struct ms_loader` in `loader_internal.h`: name
  match, load, identify; a loader returns -1 for "not mine"). The shared
  buffer and path helpers are there too. A new loader is one more file and
  one line in the table.
- `Generic/loader_msdos.c`: the original MS-DOS releases (Pawn 2.3, Guild
  1.1, Jinxter 1.05/1.10, Corruption 1.11, Fish! 1.02, Myth 1.0). It takes
  any file of the game (`PAWN1` ..., `DISK1.PIX`) or its folder.
  - Story as `xtractpc.c` builds it, password patches and Jinxter fix
    applied. `.mag` byte-identical to `xtractpc` output for Corruption and
    Fish!.
  - The Pawn, Guild and Jinxter fixtures have **unpacked** code files
    (they start `49 FA`, a LEA), which `xtractpc` can't read; the loader
    takes both. The patch offsets land on the same instructions, so they
    are the same versions.
  - `xtractpc`'s eight header bytes are only the start of the unpacking
    table and several games share them (Corruption's code file starts like
    The Pawn's, Fish!'s dictionary like Jinxter's), so the loader matches
    the file prefix as well. A cracked Fish! with repacked code is known by
    its dictionary file.
  - Pictures: the EGA "stipple" format of `DISK1.PIX`/`DISK2.PIX`, decoded
    after dMagnetic's `gfxloader_gfx3` (BSD-2 notice kept) and packed again
    as MaPi, so `emu.c` needs no new picture path. Only `MAX_PICTURE_SIZE`
    grew (0xC800 → 0x40000): the DOS pictures are twice the Amiga size
    each way, up to 640x350 (Fish! title). Picture numbers without a
    picture get a 1x1 black one.
  - Every picture compared, pixels and palette, with an independent Python
    decoder; all five games play from the original files in `magtest`;
    clean under ASan/UBSan.
  - **Myth is untested**: no fixture. dMagnetic notes it has no
    `DISK2.PIX`, which the loader allows for.
  - The pictures are shown with square pixels. EGA 640x350 pixels were
    taller than wide (about 1.37:1), so they look a little squat. Decide
    whether the Glk port should stretch them.
- App: `pix` is in `gGameFileTypes`; a DOS release is stored as its
  `DISK1.PIX`. The numbered game files have no extension, so they can't be
  added themselves; adding the folder or a `.PIX` file works. `loaders.c`
  and `loader_msdos.c` are in both targets.
- `test/run_tests.sh` + `test/manifest.tsv`: finds releases by the sha256 of
  one pinned file (under `$MAGNETIC_FIXTURES` or `~/Downloads`), loads each
  and compares the sha256 of the `.mag` and of the `--gfxcheck` report.
  `--update` re-pins. 10 releases pinned, all pass.

- [x] Import and launch in the app, both kinds, checked 2026-11-27 in a copy
  of the Debug build signed ad hoc with the sandbox entitlements (own bundle
  id, test library): The Pawn from `DISK1.PIX`, Wonderland from `TWO.RSC`
  and Corruption from the Collection's `CTWO.RSC` were added through File >
  Add to Library, got the right IFID, and played with their pictures.
  - The sibling files are reached through the folder bookmark the app
    already asks for ("Spatterlight would like to access files in this
    folder"), at the add and at a launch without a stored bookmark. It also
    came up after a quit and relaunch, but only because the test copy has no
    app group and so cannot save `Bookmarks.dict`; the real app stores it.
  - Magnetic windows are not restorable (`GameLauncher.m`), so there is no
    autorestore to check.
  - The library title used to fall back to the file name, `DISK1.PIX` or
    `TWO.RSC` for every game. `ms_identify_original()` now also returns the
    game's name, and the importer uses it as the title until metadata
    arrives.
  - [x] Wonderland started with its picture hidden until `graphics` was
    typed. Not a loader fault: a converted `wonder.mag` does the same, and so
    do the three Collection games. The Magnetic Windows games keep a
    "graphics on" byte in game memory that is clear in the story file and
    that nothing in the game code sets at start (startup sends two unknown
    A0DF messages, types 2 and 3, each followed by the stubbed A0E0; the
    original interpreter presumably set the flag in reply). `emu.c`
    `ms_graphics_on_at_start()` now sets the byte at load when a graphics
    file is present, from a table keyed on undo size and undo pc: Corruption
    0x876, Fish 0x92c, Guild 0x9e6, Wonderland 0xb86. The addresses were
    found by diffing game memory around `graphics`. `GRAPHICS` still
    toggles, and a restart keeps the flag. `run_tests.sh` now also fails a
    release that opens without a picture. The global `ms_graphics_at_start`
    (default 1) turns this off.
    - Wonderland v1.27 (Archimedes, undo pc 0x75f8) is not in the table: no
      fixture to find its address with.

### Where we were

- Spatterlight only accepts `.mag` (`application/Constants.m` `gGameFileTypes`).
  `babel/magscrolls.c` claims a file only if it starts with `MaSc`, and maps it
  to the `magnetic` terp (`gFormatMap`).
- `Glk/glk.c` `gms_establish_filenames()` (~5840) looks next to the `.mag` for
  `X.gfx`/`X.GFX` and `X.hnt`/`X.HNT`. It always passes `NULL` for the sound
  file (~6172).
- `Generic/emu.c` `ms_init()` (662) `fopen()`s each of the four files by name.
  There is no in-memory entry point.
- `Generic/` contains the original stand-alone converters. None of them is
  built into the terp:
  - `xtractpc.c` — original MS-DOS releases (Pawn, Guild, Jinxter, Corruption,
    Fish, Myth).
  - `xtract64.c` + `myth.c` — C64 `.d64`.
  - `xtractmw.c` — MW DOS `.RSC`. It identifies the game by directory entry
    count (Wonderland = 1031) and hard-coded section sizes, and opens the paths
    written in the `.RDF`. Those are absolute DOS paths
    (`c:\wonder\TWO.RSC`), so it fails on a real install unless the `.RDF` is
    rewritten.
  - `gfxlink.c` — Amiga picture files → `.gfx` (not for MW games).
  - `gfxlink2.c` — MW "type 11" pictures → MaP2 `.gfx`. It only recognises two
    resource-file IDs (`0xA34F0026` Wonderland, `0x7D140021` Collection).
- **dMagnetic 0.36** (BSD-2, `~/Downloads/dMagnetic_0.36/src/loader/`) already
  loads most original formats into memory. It produces its own `.mag`/`.gfx`
  variants (MaP3/MaP4, gfx4/gfx5 decoders), not Magnetic's MaP2:

  | dMagnetic loader | Input |
  |---|---|
  | `loader_mw.c` | MW DOS `TWO.RSC` + siblings (Wonderland, Collection) |
  | `loader_msdos.c` | original DOS releases |
  | `loader_d64.c` | C64 `.d64` |
  | `loader_dsk.c` | Amstrad CPC and Spectrum +3 `.dsk` |
  | `loader_archimedes.c` | Archimedes `.adf` |
  | `loader_amiga.c` | pre-MW Amiga `.adf`, Atari ST `.st`/`.msa` and Macintosh `.dsk` (Jinxter; Corruption, also from an ST `.ipf` or `.stx`; Fish!, Amiga and an ST `.stx`; Guild, Amiga, ST `.stx` and Mac (an MFS `.img`); Pawn, Amiga, ST (also `.stx`) and Mac; Myth, Amiga) |
  | `loader_atarixl.c` | Atari XL `.atr` |
  | `loader_appleii.c` | Apple II |

  It has **no Amiga or Atari ST loader**.

### Design

- [x] **In-memory init.** Add `ms_init_mem(mag, mag_len, gfx, gfx_len, hnt,
      hnt_len, snd, snd_len)` next to `ms_init()`. Factor the parsing out of
      `ms_init()` so the two share it.
  - `ms_init(0,…)` (restart) must still work.
  - `init_gfx1/2` and `init_snd` currently read from `FILE *`. Give them
    buffer readers.
  - Keep `ms_init()` for the existing `.mag` path.
- [x] **Loader layer**: `Generic/loader_*.c` behind `loaders.h` (MW DOS
      done; further loaders join it). Each loader takes a path and
      returns `{mag, gfx, hnt, snd}` buffers in the formats `emu.c` already
      understands: `MaSc` story, MaP1/MaP2 graphics.
  - Emitting MaP2 means the emulator, animation code and Glk port stay as they
    are.
  - Port dMagnetic's loaders but convert their output to MaP2 rather than
    importing MaP3/MaP4. `emu.c` would otherwise need a second picture path.
  - Keep dMagnetic's copyright notice (BSD-2).
- [ ] **Game identification** in `babel/magscrolls.c`. MW DOS is identified
      in-process instead (`ms_identify_original()`), as AGT is. Disk images
      may need the same.
  - Today it is header-only. It needs to claim:
    - disk images by content: `.d64`, `.dsk`, `.adf`, `.st`, `.msa`, `.atr`;
    - a DOS folder by its `.RSC`/`.RDF` files.
  - It must return the existing IFIDs (`MAGNETIC-1` … `MAGNETIC-7`) so library
    entries and autosaves match `.mag` imports of the same game.
  - Shares extensions with `scott`, `taylor`, `sagaplus`, `level9` and
    `comprehend`. Add `magscrolls` to the candidate sets in
    `GameImporter.m` (~364). Claim only on a positive content match, never on
    the extension alone.
- [ ] **Which file is "the game"** for a multi-file release.
  - [x] MW DOS: import `TWO.RSC`, as dMagnetic does (`loader_mw_substituteTwoRsc`
    finds the siblings).
  - Multi-disk images: import disk 1 and find the others by name pattern. See
    `terps/plus/companionfile.c` for how Plus finds companion files.
  - Sandbox: siblings must be readable. `FolderAccess` already grants the
    folder on import. Check that autorestore re-opens the siblings.
- [x] **Cache, don't re-extract on every launch?** No cache. Measured
      2026-11-27 with `mt` (process start to first prompt, -O2): Wonderland
      45 ms, Collection Corruption 21 ms, The Pawn 63 ms (the EGA pictures
      are converted at load). Identifying a release takes 3 to 4 ms.

### Per platform

- [x] **MW DOS** (Wonderland 1.21; Collection: Corruption 1.12, Fish 1.10,
      Guild 1.3).
  - Story: port `xtractmw.c`'s section table. Resolve `.RDF` entries by
    basename, case-insensitively, next to the `.RDF`, and ignore the
    `c:\wonder\` prefix.
  - Pictures, verified 2026-10-20:
    - The DOS `.RSC` set has 226 type-6 (Huffman bitstream) and 226 type-7
      (609-byte tree) entries. The Amiga has 121 of each, so DOS probably holds
      EGA + VGA variants. dMagnetic's `gfxloader_gfx4` picks between them with
      an `egamode` flag.
    - Decode with the same Huffman/RLE/XOR scheme as the scratch converter,
      then write MaP2 planar records with the animation tail.
  - `USER.RSC` (the installed copy) holds 121 **type-11** pictures, verified
    2026-10-20.
    - The record header matches MaP2: palette, then `read_l2` size at 38, w/h
      at 42/44.
    - A `gfxlink2` with the `USER.RSC` ID added (`0x79380025` by its
      `ReadLong`) builds a `.gfx` that loads.
    - The **pixels are garbage**, and the animation check fails with
      "animation position array too short".
    - So the type-11 pixel layout is not MaP2 planar. Either work it out or
      ignore `USER.RSC` and use types 6/7, which is simpler.
  - Done without `USER.RSC`: types 6/7, lowercase names (uppercase =
    full-screen stills, capitalised = EGA, skipped).
  - Hints: `helpee`/`helpxt` are the hint tree (verified 2026-11-27).
- [ ] **MW Amiga / Atari ST** (Wonderland 1.27f; Collection Amiga). Verified
      2026-10-20:
  - Pictures: resources concatenated in disk order (`all.1` … `all.5`; the
    `more1.*` set is separate and holds text, icons and map data). Type 6/7 decode works. The scratch converter produced 121
    pictures, 32 of them animated, and they render in Spatterlight. Amiga and
    ST produced byte-identical `.gfx`.
  - Story: **not solved, but closer than it looked.**
    - The `code` resource (0x1BF04 bytes, in the `all` set) starts `60 1A`, a
      GEMDOS/68k program header. `index` is in the `all` set too.
    - `text` (80936 bytes) is in the `more` set, see Part 2.
    - Still to find: the dictionary (`wtab`; possibly inside `code`), where the
      game code starts after the GEMDOS header, and the undo size/PC for
      1.27f.
    - Until then, an Amiga/ST import needs the DOS story. Not acceptable for
      users who own only the Amiga version.
    - **Probe of the Atari ST Collection v1.02, 2026-11-27** (four `.st`
      disks, FAT12, read with a scratch Python lister):
      - The layout is the DOS one: `CORR.1/.2/.3`, `FISH.*`, `GUILD.*`,
        `MORE1.*` and `.RDF` files naming the disks (`One:\fish.1`), plus
        `ALL.RSC`, `BOOT.RSC`, `WIN` and `GAME.PRG`. `.3` is the directory
        (`fcode`, `findex`, `ftext`, …), `.2` the data, on disks Two (Fish),
        Three (Guild) and Four (Corruption).
      - Fish and Guild: `ftext`/`gtext` and the dictionary are byte-identical
        to the DOS Collection's. Corruption's text matches in 89 of 93
        sampled blocks; its dictionary was not found (`CORR.2` has another
        resource order and does not start with the code).
      - The code is a different program, not a different packing. `fcode`
        is a GEMDOS executable (`60 1A`, text 0x186A4 against 0x124C4 on
        DOS). It begins like the DOS code (`bra.b $12`, a table of longs)
        but then saves a parameter block from the stack and calls the host
        through a table of function pointers in it
        (`move.l (a0,d0.l),-(a7)` / `rts` at 0x77D0), with `a4` at
        code + 0x7000. It does not use the A0xx line-A calls `emu.c`
        implements, nor the DOS code's compact A4xx/A6xx opcodes; `emu.c`
        stops with "Outside memory experience" within a few instructions.
      - So running the ST or Amiga story means implementing that host call
        table (and the parameter block) in `emu.c`, a second interpreter
        interface, not an extraction.
      - The table, mapped 2026-11-28 from the Amiga `game` program (Ghidra
        project `magnetic`, program `mw_amiga_game`, a flat image loaded at
        0x10000; `mw_start_adventure` at 0x3FD80 fills the block at
        0x49118 and calls the code with a pointer to it on the stack).
        The code calls an entry with its offset in d0; each host entry
        switches back to the host's own stack (setjmp/longjmp) with a
        request number, and `mw_host_dispatch` (0x3FF94) acts on it. All
        arguments and results go through the block:
          0x00 print character: 0x53 char, 0x54 and 0x55 flags (one of them
               picks the output routine: 2 collects into a buffer, 0xFF
               and the rest go to two others, not yet told apart)
          0x04 print message: 0x4C number (below 0x800 the host decodes
               it from `text`/`index` itself; else a character), 0x50
               "continue the last one" in, "stopped at ` @`" out
          0x08 load game, 0x0C save game: 0x3C address, 0x40 length; 0x51
               result, 0 done, 0xFF failed (the host asks for the name,
               and checks a 3-byte tag and a byte sum)
          0x10 reload: 0x3C address, 0x40 length, 0x44 offset into the
               `code` resource; reads the initial data again for restart
          0x14 quit
          0x18 poll: only called when 0x52 is set, gives the host a turn
          0x1C read line: 0x34 buffer in, 0x34 and 0x38 (length) out
          0x20 0x38 = 2 or 3: asks for a side window to be redrawn before
               the next input
          0x24 command packet at 0x34: little-endian length word, command
               byte, data (in commands 9, 11 and 12 the command byte is
               doubled and the data is big-endian words, which the host
               swaps):
                 1  a room for the map: room, n, n pairs of direction
                    (0 to 11) and where it leads, then a byte, non-zero
                    if the room has a picture
                 2  count: that many command 1 packets follow (the rooms
                    seen so far, to rebuild the map)
                 3  as 1, for the room the player is now in; the host
                    passes it to the Map and Compass windows
                 7  name of the picture for the current room, shown in
                    the graphics window (opened if it isn't)
                 9  count: start of a list of objects that have icons
                 8  one entry of that list: 8, object word, icon name
                 10 a byte: 0 to 5 open the Inventory, Room items, Map,
                    Compass, Help or Preferences window before the next
                    input; 0xFF tidies the windows, 0xFE redraws the
                    screen, 0xFD is a debugging crash ("Bang!")
                 11 count and object words: the answer to a list the
                    host asked for
                 13 name of a tune for the Music window; empty stops it
                    (Fish! has one, "t-crt", for room 0x24)
                 4, 5, 6 and 12 are ignored
               In 0x20, 2 means the inventory changed and 3 the items in
               the room; the game then sends the lists with 9 and 8.
          0x28 toggle, flag in and out at 0x56; 0x2C and 0x30 return a
               byte at 0x57
          0x48 a word the host supplies at start
        Thirteen entries and nine packet commands.
      - Done 2026-11-28 for the Amiga Collection. `Generic/m68k.c` is a
        whole 68000 (checked with `test/m68ktest.c` against the
        SingleStepTests vectors: 818234 pass, the rest are address errors
        and 3739 vectors known to be wrong). `emu.c` loads the code at
        0x10000 as a version 5 game and answers the table (`native_call`).
        The three games play to the end from the .adf images and match the
        DOS transcripts line for line, apart from what is listed below.
        - Random numbers: the game's own generator is found by signature at
          load and replaced, so it draws from `rand_emu()` as the DOS code
          does and `#seed` works. A restart draws differently from DOS, so
          a script that restarts needs its own seed:
          `Scripts/GuildCollAmiga.rec`, `Scripts/FishCollAmiga.rec`.
        - Fish!: `wait` gives up after 15 turns, not DOS's 30
          (`move.w #15,d6` against `move.w #30,d6`), and the Amiga script
          waits one turn at a time. A difference between the releases.
        - Corruption reads the exits of room 0 from far outside its memory
          when the player leaves the ambulance. Data reads outside memory
          give 0 for these games (`empty_reads`).
        - Graphics are switched on at start by finding the GRAPHICS verb's
          flag, as `gfx_flags[]` does for DOS.
        - Open: Amiga Corruption doesn't list the telephone in "examine
          desk" in Hughes' office (DOS: "There is a telephone on it").
          Not known whether the release or the emulation differs.
        - Open: yes/no prompts echo "Y".
      - Done 2026-11-28 for the Atari ST Collection v1.02 too (`.st` and
        `.msa`, read by `Generic/st_disk.c`; same loader as the Amiga).
        - The three programs are the Amiga ones byte for byte, except for
          18 bytes: the ST asks for a word from the manual a few moves in,
          and the Amiga code has nops there. `native_patch_password()` in
          `emu.c` finds the routine by signature and writes the same nops.
          After that the transcripts of the Amiga scripts are identical,
          so the Amiga notes above (wait limit, telephone) hold for the ST.
        - Fish is on Two, Guild on Three, Corruption on Four. Corruption's
          `ccode` and `cindex` are not in `corr.2` but in `ALL.RSC` on
          disk One; the loader looks in both.
        - Disk One (the program, shared by the three games) opens the first
          game whose disk is in its folder, in the order of the program's
          menu: Guild, Corruption, Fish! (`collection_game_disk()`, both
          machines, since 2026-11-29). The library gets that game with its
          own disk as its file, so it is one entry however it was opened.
          A menu of the three was considered and left out: a library entry
          is one game, with one IFID, cover and autosave.
        - `.msa` unpacking is tested only with images packed here from the
          `.st` files, not with one found in the wild.
        - The app's importer passes `.st` and `.msa` to the loader.
      - Done 2026-11-28 for Wonderland 1.27, Amiga and Atari ST.
        - Its block is an older one: eleven host functions, not thirteen
          (no 0x2C and 0x30), so every argument is 8 bytes lower (line
          buffer at 0x2C, seed at 0x40, message number at 0x44, character
          at 0x4B). `native_find_shift()` in `emu.c` tells the two apart
          by the offset the game fetches its seed from at entry.
        - Set `all` = `all.1` + `all.2` + `all.3` + `all.4` + `all.5`
          (parts 1 and 5 on disk One, 2 to 4 on disks Two to Four); `text`
          is in the set `more1` (`more1.2` is on each of disks Two to
          Four). Open disk Two; all four must be in the folder.
        - The code is the same on both machines (199502 bytes). It asks
          for a word from the manual once the score passes 100
          (`cmpi.w #100,score` / `bhi`). The BBC crack of the ST disks
          removes the `bhi`, but restoring a game calls the routine after
          it, at `tst.b asked` / `bne`, and so asked on the uncracked
          Amiga disk (found 2026-11-29). `native_patch_password()` turns
          that `bne` into a `bra`, so neither way asks; checked with save
          and restore on the Amiga and ST disks, DOS and the Collection.
          The other cracks (Hotline on the ST; CSL, Defjam on the Amiga)
          change a few other bytes of the same routine and need nothing.
        - `Scripts/Wonder.rec`, the DOS 1.21 walkthrough, wins 501/501
          on both. Apart from the version number and one
          stray space ("in the cup .") the transcript is the DOS one.
          Hints (`helpee`/`helpxt`) and all 121 pictures load.
        - Tested with the uncracked Amiga disk Two (disks One and Four
          uncracked, Three from the `[a]` set) and the `[cr BBC]` ST set.
          No uncracked ST set was at hand.
  - Containers:
    - `.adf`: `Generic/amiga_disk.c` reads OFS and FFS images (2026-11-28).
      Checked against every file of the Guild, Pawn, Fish!, Jinxter,
      Collection and Wonderland disks, all OFS; the FFS path has had no
      disk to test on.
    - `.st` needs FAT12; `.msa` needs unpacking first. `terps/plus/stdetect.c`
      already has `DecodeMsaImageToRawImage()` and a FAT boot-sector parser;
      share them rather than copy.
- [x] **Original DOS releases** (Pawn 2.3, Guild 1.1, Jinxter, Corruption 1.11,
      Fish 1.02, Myth): `loader_msdos.c`, see Done. Myth needs a fixture.
- [ ] **Original Amiga releases** (Pawn 2.2, Guild 1.0, Jinxter 1.0, Fish!
      1.03, Myth). Looked at 2026-11-28: **there is no story to extract.**
  - Guild's disk has `guild1` (boot program, an Atari-style `601a` image),
    `guild2` (title picture), `guild3` (the game) and `guild4`..`guild32`
    (the pictures, in the format `.gfx` wraps), next to the player's saved
    games. Fish! (`f1`..) and Jinxter (`j31`) are built the same way.
  - `guild3` is encrypted: five passes of `b[i] ^= b[i+1]` over the first
    0x29040 bytes (the loop at 0xbc of `guild1`, entered five times through
    four `pea`). The result is another `601a` program, text 0x28d2c, bss
    0x1ef6c, no relocations, entry 0x6c74.
  - That program is the game **as native 68000 code**, linked with its own
    screen, keyboard, disk and menu code. It has no line-A or line-F traps:
    where the DOS story has `A2xx`/`A4xx`, it has `bsr $f772` followed by
    the message number (478 calls). Its data tables match the DOS story's
    in long runs; its code does not. The strings are in it too; no run of
    the DOS string sections turns up in it.
  - So `.mag` conversion is out. Playing it means running the program
    itself: a complete 68000 core (emu.c is neither complete nor exact: it
    copies quirks of the 8-bit interpreters by version), with the routines
    that touch AmigaDOS, Intuition and the custom chips (calls at
    0x6c9a-0x8018, 0xad22-0xaef6 and 0x15b92-0x15cc2, plus the text
    renderer below 0x6c74) found and replaced by host calls, per game and
    per release. A project of its own; not started.
  - The Atari ST original is the same (Jinxter checked, see below); the Mac
    ones presumably too (not checked). The 8-bit, Archimedes and DOS
    releases are the ones known to carry an interpreted story.
  - **Done 2026-11-28 for Jinxter 1.0, Amiga** (`loader_amiga.c`): the
    program `j31` is unscrambled and run on `m68k.c` as a version 5 game.
    The loader patches unimplemented opcodes `A100`-`A107` over the places
    where the game reaches the machine (print a character, read a line,
    wait for a key, load, save, show a picture, quit; `A107` marks the
    command read so that undo only returns to commands) and
    `native_amiga_call()` in emu.c does the work. The documentation-word
    check is made to return. Status line, pictures (28 + title), save,
    restore, undo, restart and quit work in `magtest`;
    `Scripts/JinxterAmiga.rec` (Jinxter.rec with seed 4: the weather is
    random) wins. Three cracked disks load too (the patch check accepts
    bytes a crack already changed). Manifest: `jinxter-amiga`,
    `jinxter-amiga-jazzcat`.
    - Text quirks that are the 1.0 program's own (its formatter at 0x10dbe
      puts no space before a quote after a full stop or comma; hard spaces
      in lists: "a keyring,    and a bus ticket"). Read from the code, not
      compared with a real Amiga.
    - "graphics off" only stops new pictures; the one on screen stays.
    - Not seen in the app yet, only in `magtest`.
  - **Done 2026-11-28 for Jinxter, Atari ST** (same loader, `.st`/`.msa`):
    `JINXTER.REL` is the same game at other addresses with ST screen and
    disk code; same calls, found by matching code against the Amiga
    program. Its column counter is a byte and its status line ends with
    spaces, not a new line (`amiga_end_status()`). The whole file is kept:
    `JINXTER.TOS` loads it raw and the program has data past its header's
    text size. Tested with one cracked disk only ("TUC", one disk): four
    pictures (5, 9, 20, 27) are missing from it and its game doesn't ask
    for them. `JinxterAmiga.rec` wins with text equal to the Amiga's but
    for trailing spaces and those pictures. Manifest: `jinxter-st-tuc`.
    - **The original ST disk, done 2026-12-11** (`Jinxter Rainbird Magnetic
      scrolls.STX`, Pasti): the "own disk" layout of Corruption and Fish!,
      tracks 79 down to 1 of five 1024-byte sectors. File 1 is the Huffman
      coded program (stage 1, at the end of track 0's `GAME.TOS`, decodes
      it the same way), file 7 the back part (`.back`), files 2..30
      pictures 00..1C and 31 the title. Unpacked and joined, it is
      `JINXTER.REL` but for 343 bytes: the crack's GEMDOS file loading in
      place of the FDC code at 0x3552..0x3708, a BNE made BRA at 0xB452,
      a word at 0x96EE and four values the running game had set at
      0xAB5..0xBAD. Every patch's bytes match, and `JinxterAmiga.rec`
      plays the same transcript as on the crack. The last byte's code
      runs one bit past the end of file 1, so `unpack_68k_program()`
      reads up to a byte of zeros there (a zero gives the crack's byte).
      Pictures: the STX has 0x19, which the crack lost (its FAT names the
      file `1@`), and correct 0E, 12 and 13, which the crack has damaged
      (3 KB of 0E, one bit each in the others); track 25, under 0E, is
      the long protection track and its dithered data had looked like a
      test pattern. Manifest: `jinxter-st`.
    - **ST title pictures, done 2026-11-29**: every ST game shows a title
      the game itself never asks for (Jinxter `1D`, Pawn `EQ.DAT` or `32`,
      Guild `31`, Corruption `28`, Fish! `29`). Its header palette is a
      dummy; the same Timer B code in each game loads a new 16-colour
      palette on every line from a 200x32-byte table at the end of the
      program as it is in memory (`title_palettes` in `amiga_games`). The
      loader puts the title in the slot after the game's pictures with
      its line palettes behind it (`ldr_add_mapi_line_palettes()`, read
      by `ms_line_palettes()`), and the Glk interface shows it before
      the game, merged into one palette of up to 255 colours, until a
      key is pressed. Checked against renders of each table and in the
      app's Glk code through `mapdrive.py`; not compared with an ST.
    - **Amiga title pictures, done 2026-11-29**: the program the Amiga
      starts first (`j1`, `c1`, `f1`, `guild1`, `Pawn16`) shows a HAM
      title, six planes, interlaced (`j2`, `c14`, `f2`, `guild2`,
      `Pawn26`; Myth has none), with 16 colours per display line from
      two copper lists, one per field. `amiga_ham_title()` finds the
      lists, row count and row width from the code that loads the
      picture (the cracked fronts have it elsewhere) and gives the title
      as RGB in `ms_loaded_game.title_rgb`; Glk sizes it like a picture
      half its rows high and sends it with `rgbsurf_send_rects()`
      (around 36,000 rects at 800 pixels wide, 60,000 at 1400; not
      timed in the app). The Guild's and the Pawn's rows have 10 unshown
      bytes per plane. `--gfxcheck` prints a `title WxH rgb HASH` line.
      Checked against the earlier Python renders, pixel for pixel, and
      through `mapdrive.py`; not compared with an Amiga.
    - **MS-DOS title pictures, done 2026-11-30**: the five older DOS
      releases (The Pawn, Guild, Jinxter, Corruption, Fish!) keep their
      cover as picture 30 of `DISK1.PIX`, which the program shows before
      the game until a key is pressed (seen in DOSBox-X for Corruption)
      and the game never asks for; `loader_msdos.c` now hands it on as
      the title picture. DOS Wonderland's `GAME.EXE` shows `TITLE.VGA`
      first: 320x200 chunky pixels after big-endian width and height, a
      byte 0xff and a palette of 256 RGB triples of 8 bits.
      `loader_mw.c` reads it, rows doubled, as an RGB title like the
      Amiga's. The DOS Collection has no title file. Not tried in the app.
  - **Done 2026-11-28 for Jinxter 1.2, Macintosh** (same loader; HFS
    images through `mac_disk.c`, or a loose `jinxter.ovr` with
    `jinxter.pic` beside it): the program is in `jinxter.ovr` behind a
    0x8C byte prefix, scrambled like the Amiga's and with two ranges
    inverted, which the loader undoes. The application (resource fork) is
    not needed. Save and load pass no file name (the Mac application
    asked), so the interface asks; the X flag is cleared after them, since
    the game's save scrambler depends on it. `JinxterAmiga.rec` wins;
    status line, save, restore, undo, restart and quit checked in
    `magtest`. 29 pictures; the walkthrough shows 25, and never the three
    (9, 20, 27) the Amiga shows on top, so the ST disk's "missing"
    pictures may be the later version rather than the crack. Manifest:
    `jinxter-mac-disk`, `jinxter-mac-files`.
    - `.sit` archives are not read: unpack them first.
    - `mac_disk.c` reads only a file's first three extents.
    - Only `.dsk` reaches the loader from the app's library; `.img`,
      `.image` and `.ovr` are not registered file types there.
    - Not seen in the app yet, only in `magtest`.
  - **Done 2026-11-28 for Corruption 1.11, Amiga** (same loader): the
    program is in three files. `c1` (title, music) unscrambles `c2` over
    itself from offset 0x60C and puts `c15` after it; the loader joins
    them the same way (`join_parts()`). Same engine as Jinxter: the call
    sites were found by matching code against `j31`. No protection check
    was met. Pictures `c16`-`c41` (26). `Corrupt.rec` wins with 200 of
    200; status line, save, restore, undo, restart and quit checked in
    `magtest`. Manifest: `corruption-amiga`,
    `corruption-amiga-supervisors` (a cracked disk with identical game
    files).
    - Against the MS-DOS 1.11 transcript: a capital after a closing quote
      (`"..." He enquires`), `I'll need,the`, one missing line ("There is
      a telephone on it.") and one different random remark. Not compared
      with a real Amiga, so whether these are the release's own is open.
    - Not seen in the app yet, only in `magtest`.
  - **Done 2026-11-28 for Corruption 1.11, Macintosh**: as Jinxter for
    the Mac (`Corruption.ovr` and `Corruption.pic`, on the HFS image or
    loose), one inverted part, base 0x701C. Call sites matched against
    Jinxter Mac and Corruption Amiga. `Corrupt.rec` wins with 200 of 200
    and the output is that of the Amiga game but for the title picture
    (shown here before the introduction). Save, restore, undo and quit
    checked in `magtest`. Manifest: `corruption-mac-disk`,
    `corruption-mac-files`. Not seen in the app yet.
  - **Done 2026-11-28 for Corruption, Atari ST** (disk labelled 1.9, the
    game prints "Version 1.0"), from an `.ipf` image. The disk is not a
    GEMDOS one: track 0 is a 9-sector FAT volume with `GAME.TOS`, a
    1 KB loader; tracks 79 down to 1 have five 1024-byte sectors with IDs
    track+172.., one byte stream with a table of 64 offsets at its start.
    File 0 is a second loader, file 1 the program (Huffman coded), file
    29 goes right after it, files 2-27 are the pictures (bit-identical
    to the Amiga's, same order), 28 the title picture.
    `st_disk_ipf_sectors()` in `st_disk.c` decodes the IPF sectors;
    `ms_disk_files()` in `loader_amiga.c` rebuilds the files. The
    program is not scrambled. `Corrupt.rec` wins with 200 of 200, output
    as the Amiga's but for the version line. Status line, save, restore,
    undo, restart and quit checked in `magtest`. Manifest:
    `corruption-st-ipf`.
    - `.ipf` is registered in the app as `.adf` is (`gGameFileTypes`,
      `GameImporter.m`, `Info.plist`); not yet tried in the app itself.
    - Only this layout is read from an `.ipf`. An ordinary GEMDOS disk
      as `.ipf` (Jinxter, the Magnetic Windows games) is not: no such
      image to test with.
  - **Fish! 1.03 Amiga** (`Fish! v1.03 (1988)(Rainbird).adf` and its five
    cracked or alternate dumps), done 2026-11-28. Built like Corruption:
    `f1` front program, `f3` the game (a whole `601a` program once
    unscrambled; plain on the cracked disks), `f4` behind it, overlapping
    its last 10 bytes. Pictures `f14`..`f40`, the same 27 as the
    Archimedes release, hash for hash. The "tell Panchax this word"
    documentation check is patched out.
    - `Scripts/FishAmiga.rec` wins with 501 of 501 on all six images. It
      is its own script because the random events differ: combination
      692, train waits, Simon Tench as the host (password "eggs"), the
      Shutdown values. The dimensions maze is a lights-out puzzle on the
      eight compass exits (taking a diagonal exit toggles it and its two
      neighbours, a straight one it and two each side); route `Ne N E N W N Sw`.
      Shutdown: move i of five adds the value to the cell and 4, 3, 2,
      1, 0 to both neighbours.
    - Status line, save, restore, undo, restart and quit checked in
      `magtest`. Manifest: `fish-amiga`, `fish-amiga-qtx`.
    - Not tried in the app.
  - **Fish! 1.00 Atari ST** (`Fish! v1.00 (1988)(Rainbird)[!].stx`), done
    2026-11-28, from a Pasti image. The disk is laid out like Corruption
    ST's (track 0 a small FAT volume, tracks 79 down to 1 five 1024-byte
    sectors with IDs track+172..): file 1 the program (Huffman coded, not
    scrambled), file 30 right after it, files 2-28 the 27 pictures (hash
    for hash the Amiga's), 29 the title picture (shown before the game).
    `st_disk_stx_sectors()` in `st_disk.c` reads the Pasti sectors, with
    or without sector descriptors; fuzzy masks and track images are
    ignored. The game code is the Amiga's, so the patches are the same
    ones at other addresses, the documentation check included.
    - `Scripts/FishAmiga.rec` wins with 501 of 501: the random events are
      the Amiga's, and the output differs from it only in the version
      line. Status line, save, restore, undo, restart and quit checked in
      `magtest`. Manifest: `fish-st-stx`.
    - `.stx` is registered in the app as `.ipf` is; not tried in the app.
      Only this layout is read from an `.stx`, not a GEMDOS disk.
  - **Corruption 1.11 Atari ST** (`Corruption - Rainbird (UK).stx`) and
    **The Pawn 2.1 Atari ST** (`pawn_(the)_firebird_(usa).stx`), done
    2026-11-28. Both are disks of the same layout that the Pasti reader
    already handled; only the games were unknown.
    - Corruption: the packed program is two bytes longer than the `.ipf`
      release's (96634), the interpreter is byte for byte the same at all
      patch sites and only the game data differs, so it is a second table
      entry with the same patches. `Scripts/Corrupt.rec` wins with 200 of
      200; the output differs from the `.ipf` release's only in the
      version line ("Version 1.11" for "1.0"). 26 pictures, the same
      hashes. Manifest: `corruption-st-stx`.
    - The Pawn: file 1 is the Huffman-coded program, 124256 bytes
      unpacked like `THE_PAWN.TOS` of 2.0 but a later build with four
      more bytes of code after 0x7E8C, so the five patches behind that
      sit four bytes on (`pawn_st_disk_patches`); files 2-31 are the 30
      pictures (the same hashes as 2.0's `MOUSI` folder), 32 looks like
      the title picture and 33 is text, both unused.
      `Scripts/PawnAmiga.rec` reaches 350 of 350, output as 2.0's but for
      "Version 2.1". Manifest: `pawn-st-stx`.
    - Status line, save, restore, undo, restart and quit checked in
      `magtest` for both. Not tried in the app.
  - **The Guild of Thieves 1.0 Atari ST**
    (`Guild of Thieves, The (1987)(Magnetic Scrolls)[!].stx`), done
    2026-11-28. The same disk layout again: file 1 the program (Huffman
    coded, a whole `601a` program, nothing joined after it), files 2-30
    the 29 pictures, 31 presumably the title picture (not used). The code
    is an older build of the same engine: base register = address 0x1C,
    and the patch sites were found by matching against Fish! ST. It has
    the "type in a word from this magazine" check; patched out.
    - `Scripts/GuildST.rec` wins with 501 of 501. Own script because the
      random events differ from DOS: the rat race starts later (16 waits
      in the courtyard), and the cards in the box leave diamonds as the
      missing suit, so the exit after the signpost is `NE`.
    - Pictures compared by eye with the DOS release's for numbers 0-5,
      27, 28: the same scenes except number 0. Picture 27 is stored 200
      rows high with 65 blank rows on top and 28 with 23 blank columns on
      the left; they are shown as stored.
    - The text has this release's own quirks: no space before an opening
      quote after a comma or full stop (`says,"I'm hungry`), "apparant".
      Not checked against the game on an ST.
    - Status line, save, restore, undo, restart and quit checked in
      `magtest`. Manifest: `guild-st-stx`. Not tried in the app.
  - **The Guild of Thieves Amiga** (`The-Guild-of-Thieves_Amiga_EN`, six
    `.adf`), done 2026-11-28. Two releases among the six disks: one whose
    startup script says "Version 1.01" (the plain dump and `[a2]`) and
    an earlier one without a version (`[a]`, `[a3]`, both Byte Bandit
    dumps). The game is `The Guild Of Thieves/guild3`, scrambled like
    Jinxter's, a whole `601a` program; `guild1` is the loader, `guild2`
    is not needed (not looked into; likely the title screen), `guild4`
    to `guild32` are the 29 pictures, the same as the ST's hash for
    hash. Patch sites found by matching against the ST program, plus
    three Amiga ones as in Fish! (screen switching, pointer colour:
    without them save and restore crash).
    - `Scripts/GuildST.rec` wins on all six. The earlier release's
      output is identical to the ST's; 1.01 titles itself "The Guild of
      Thieves", indents the introduction by a space and spells
      "apparent".
    - Status line, save, restore, undo, restart and quit checked in
      `magtest` for both. Manifest: `guild-amiga-101`, `guild-amiga`
      (run the suite with the folder as one of its arguments). Not tried
      in the app.
  - **The Pawn 2.2 Amiga** (`The-Pawn_Amiga_EN`, six `.adf`), done
    2026-11-28. The game is `ThePawn/Pawn22`, scrambled, a whole `601a`
    program whose first part is the startup code (the game proper starts
    at 0x7350); `Pawn16` is the loader, `Pawn26` and `Pawn31` are not
    needed (not looked into), the other 30 `PawnN` files are the
    pictures, in the order of the name table at 0x1D20 of the program.
    The same patch sites as Guild. One table serves all six disks: the
    cracked ones differ in bytes the patches don't touch.
    - The Taiffun crack keeps the drawer's files in the root, so
      `disk_file` now falls back to the bare file name. Its picture 21 is
      a line taller (the "AGA fix"). The plain dump has an empty `Pawn1`:
      it plays, without the first picture.
    - `Scripts/PawnAmiga.rec` (350/350 on all six) is `Pawn.rec` with one
      line split in three: 2.2 answers "I don't understand AND in that
      context" to `Nw, U, Climb Rocks, U, U, S, W`. Otherwise the output
      differs from DOS 2.3 only in wording and punctuation that 2.3
      corrected.
    - Status line, save, restore (also from the quit prompt), undo,
      restart and quit checked in `magtest`. Manifest: `pawn-amiga` (the
      `[a]` dump; run the suite with the folder as one of its
      arguments). Not tried in the app.
  - **The Pawn 2.0 Atari ST** (`The-Pawn_Atari-ST_EN`, four `.st`),
    done 2026-11-28. Both readable disks are cracks with the same
    program: `THE_PAWN.TOS` plain on `[a]`, and on the plain dump packed
    with Pack-Ice as `AUTO/PAWN.PRG` (`unpack_ice`, written from the
    unpacking code in front of the data; byte-identical result; fuzzed
    under ASan). Older code than the Amiga's: other addresses, a byte
    for the column, no question for a word from the documentation.
    - Pictures are `MOUSI/AP.DAT`..`ZP.DAT`, then `AQ`..`DQ`: the
      Amiga's 30, hash for hash. The routine that shows them deciphers
      its own second half first (the name table is in there), so the
      order was taken from matching the files against the Amiga's.
      `EQ.DAT` is the title picture, not in the game's list.
    - `Scripts/PawnAmiga.rec` wins 350/350 on both. Status line, save,
      restore, undo, restart and quit checked in `magtest`. Manifest:
      `pawn-st`, `pawn-st-ice`. Not tried in the app.
    - `[b]` and `[b][a]` are bad dumps (no cluster size in the boot
      sector; with one filled in, the picture folder is garbage and the
      program differs): not identified.
  - **Myth 1.0 Amiga** (`Myth_Amiga_EN`, five `.adf`), done
    2026-11-28. One plain file, `m1`, with Fish!'s code at other
    addresses; pictures `m16`..`m19`, the game's 0..3. No question for a
    word from the documentation. As it starts it deciphers part of
    itself with its own random numbers from a fixed seed; that runs
    untouched, only "one below d1" is replaced.
    - `Scripts/Myth.rec` does not win here: the blackjack hands are
      dealt differently, and after them the ferry's timing is off.
      `Scripts/MythAmiga.rec` is that script with the hands replayed for
      this version (found by search, hand by hand) and the six keys
      ferried over anew: one key a crossing, the large bronze one left
      on the deck. Wins, 200 points. First game on this branch to play
      Myth at all.
    - Status line, save, restore, undo, restart and quit checked in
      `magtest`. Manifest: `myth-amiga`. Not tried in the app.
    - `[a2]` and `[cr Defjam][t +4 DC]` are not AmigaDOS disks (their
      own loader in the boot block, nothing readable on them): not
      identified.
  - **The Pawn 2.3 Macintosh** (`The-Pawn_Mac_EN.sit`, unpacked by
    hand to `Pawn.dsk`, an HFS volume), done 2026-11-28. `Pawn.Ovr` is
    not scrambled like Jinxter's and Corruption's but packed by code at
    its start (`unpack_mac`: two tables walked bit by bit give six bits
    at a time, four of them make three bytes; that is the first 64K, the
    rest is plain). Unpacked it is the Amiga's code at other addresses,
    with the application's calls for files and quitting as in Jinxter
    Mac. No inverted parts. The last packed byte (0xFFFF) comes from an
    unfinished group and is taken as its low six bits.
    - `pawn.pic` holds the Amiga's pictures, hash for hash, and one
      more as number 0.
    - `Scripts/PawnAmiga.rec` and `Scripts/Pawn.rec` both win 350/350,
      from the image and from the two files loose. Status line, save,
      restore, restart and quit checked in `magtest` (this version has
      no undo). Manifest: `pawn-mac-disk`, `pawn-mac-files`. Not tried
      in the app.
  - **The Guild of Thieves, Macintosh** (`The_Guild_of_Thieves.img`, a
    400K disk), done 2026-11-30. The disk is MFS, not HFS: `mac_disk.c`
    now reads that too (the directory is a run of sectors with one entry
    after another; files are chains in the 12-bit allocation map after
    the master directory block). `guild.ovr` is made as Jinxter's:
    the 0x8C bytes in front, the five scrambling passes and a list of
    inverted parts (at 0x342). The patches were found by matching the
    Amiga 1.01 release and Jinxter Mac by windows of bytes, as branch
    offsets differ, and each checked in the disassembly.
    - `guild.pic` holds the Amiga's pictures, hash for hash.
    - `Scripts/GuildST.rec` wins. Status line, save, restore, restart
      and quit checked in `magtest`. Manifest: `guild-mac-disk`. Not
      tried in the app.
  - Open: Myth for the ST and Fish! for the Mac each need their own
    table of addresses.
  - Myth for the ST: the one image at hand ("Myth & Zork I", a cracked
    compilation, tried 2026-11-28) is a damaged dump and cannot be used.
    It is 333 bytes short of its 1640 sectors, with bytes missing here
    and there: two inside `M4`, four inside `MYTH.TOS` (so the program
    no longer starts on its cluster), most in the Zork half. No pattern
    to what is missing was found. `MYTH.TOS` is packed (ByteKiller
    style, read from the end, behind an "M.C.A." loader); its top
    quarter unpacks, below the first gap it is garbage, and the packed
    stream gives too little to say where the gaps are or what was in
    them. Needs another dump, the original disk for preference.
- [x] **C64 `.d64`** (`loader_c64.c`, from dMagnetic `loader_d64.c` and gfx5,
      with its own sector code). Done 2026-11-28.
  - The Pawn, Guild, Jinxter, Corruption and Fish! load from their two disk
    sides, play their walkthroughs to the end and are pinned in the manifest.
  - Myth (one side; `Myth_1989_Magnetic_Scrolls.d64` and the `cr_MDT`
    crack, tested 2026-11-28): both load with three pictures,
    `Scripts/Myth.rec` wins on both with the same output (the DOS
    blackjack hands, unlike the Amiga), and undo, save, restore, restart
    and quit work. Manifest: `myth-c64`, `myth-c64-mdt`.
  - A second Corruption pair (`..._Side_A/B_cr_HTL.d64`) loads with 32
    pictures and wins 200/200; not in the manifest.
  - The protection patch is always applied.
  - Pictures: MaPi palettes are 3 bits a channel, so the C64 colours are
    rounded to that.
  - The library stores a game as the image whose name comes first; the other
    side must be in the same folder. A `.d64`, `.dsk` or `.atr` that isn't
    one of the games falls through to the other importers.
- [x] **Amstrad CPC `.dsk`** (`loader_cpc.c`, from dMagnetic `loader_dsk.c`
      and gfx6). Done 2026-11-28.
  - The Pawn, Guild and Jinxter are tested (walkthroughs, manifest).
    Standard and extended images, data-format disks.
  - Not tested: Corruption, Fish! (no disk images). Their undo and
    protection points are looked up by patterns taken from the C64 code and
    may not match; then the game plays, but without undo and with the
    question about the documentation.
  - A file's length comes from the record counts of its directory entries;
    dMagnetic reads whole blocks, which picks up stale ones on the Pawn disk.
  - Title pictures, done 2026-12-23: file `P` of Guild and Jinxter is a
    whole mode 2 screen (640x200, black and white), packed as The Pawn's
    code is; `LOADER` shows it while the game loads. `read_title()` cuts
    the black around it off and hands it on as an RGB title. Guild's looks
    the same in MAME (cpc6128). The Pawn's disk was not at hand.
- [x] **Atari 8-bit `.atr`** (`loader_atari8.c`, from dMagnetic
      `loader_atarixl.c` and gfx7). Done 2026-11-28.
  - The Pawn is tested (walkthrough, manifest; the fixture is only found if
    the zipped images in `~/Downloads/The-Pawn_Atari-8-bit_EN` are unpacked).
  - Jinxter 1.22 is tested (walkthrough, manifest) since 2026-11-29. Its
    pictures are greyscale on the disk, and the original shows them so
    (checked in MAME, a800xl). Side A holds 24 pictures one after another;
    5, 6, 9, 19, 27 and 29 are not on the disks at all. Its undo pattern
    has a wildcard for the byte where 1.22 differs from the C64's 1.0
    (2f70 for 2f1e); without it there was no undo.
  - The Guild of Thieves 1.0 is tested (walkthrough, manifest) since
    2026-11-29; its transcript matches the Apple II one but for one typo
    the Atari text fixes. The "[a]" dump of disk 1 has three sectors of
    zeros in the middle of picture 20 (from 0xB390); the plain one is
    whole.
  - dMagnetic's offset of Pawn picture 26 (0x18600) is a typo for 0x18690,
    and those of Jinxter pictures 7 (0x0D840) and 25 (0x1B910) for 0x0D890
    and 0x1B190.
  - The string_size of the .mag is the length of the first run of strings
    on the disk, which the emulator adds to the offsets of messages in the
    second. It used to be the place of the decoding table, capped at 64K:
    right for The Pawn and the Guild, whose tables start their second
    runs, but in Jinxter it garbled the later messages ("Uhb", endless
    "Eeee").
  - Everything is found by fixed offsets, so only 133136 byte images of
    these exact releases load.
- [x] **Apple II `.woz` / `.nib`** (`loader_apple2.c`, done 2026-11-28, from
      dMagnetic's `loader_appleii.c`). The Pawn 2.3 and The Guild of Thieves
      load from their first disk side and play to the end (`Pawn.rec`,
      `Guild.rec`; in `test/manifest.tsv`). Corruption 1.11 loads from two
      sides and plays to the end (`Corrupt.rec`, 200/200; `corruption-apple2`).
      Jinxter 1.0 loads from two sides and plays through `Jinxter.rec`
      with the same text as the C64 release (`jinxter-apple2`); no pictures.
  - Apple II Jinxter has no pictures to decode (checked 2026-11-28): the
    release is one disk of two sides for a 64K machine. Side A holds only
    the program, dictionary and first code part (tracks 0-3 and 6-10, the
    rest formatted and empty); side B is filled by the rest of the code
    and the strings. The program has no picture loader and only ever asks
    for disk 1.
  - Jinxter's text was garbled at first: the header's first string size
    must be the length of the first string section (0xE000), since the
    table counts the later strings from there, not 64K. Corruption has
    the same layout and now gets the same split. Jinxter's undo pattern
    had a byte that differs in this build; made a wildcard.
  - Pictures: Corruption only (2026-11-28, from dMagnetic's
    `loader_appleii_mkgfx` and `gfxloader_gfx8`). 26 double high resolution
    pictures, 140 x 160 shown twice as wide, some on the third disk side:
    without that side those slots are blank. The bits of a picture start
    right after its tree, which has (size byte / 2) + 1 nodes; every
    picture then unpacks to exactly 16384 bytes, so dMagnetic's per-picture
    "hotfix" offsets are not needed. The Pawn and Guild are text-only
    like Jinxter: 64K releases whose single side is filled by the story
    (their woz-a-day sets hold one image each, going by the archive sizes).
  - The game and disk side are told by the volume number in the sector
    headers (0x68 Pawn, 0x69 Guild, 0x70/71 Jinxter, 0x72-74 Corruption),
    so only nibble images work, not `.dsk`/`.do`/`.2mg` sector images.
  - Has its own small WOZ 1/2 and 6-and-2 decoder rather than linking
    `terps/readwoz`: `woz2nib()` drops nothing we need, but `ciderpress.c`
    does not give out the volume number, and the magnetic target and the
    importer would both have to link the library for some 150 lines.
- [x] **Archimedes `.adf`** (`loader_archimedes.c`, done 2026-11-28, from
      dMagnetic's `loader_archimedes.c`). Corruption and Fish! 1.10 load with
      all their pictures and play to the end (`Corrupt.rec`, `FishArc.rec`;
      in `test/manifest.tsv`). The Pawn, Guild and Jinxter are ported but
      untested. `.adf` is a file type of the app.
  - Old map (Hugo) and new map (Nick, single zone) ADFS images.
  - The picture file is file 10 or 11, whichever starts with a picture; a
    picture runs from its header to the next one.
  - Fish! 1.10 differs from the other releases (book and wheel instead of
    a page number, another password, other Shutdown values, random maze
    and trains), hence its own script with `#seed` lines.
  - The Corruption image here, marked [b], is cut short: the last 195 bytes
    of the string file read as zeros.
  - The Corruption undo pattern of the CPC, Apple II and Archimedes tables
    found an address 4 bytes early; corrected.
- [x] **Spectrum +3 `.dsk`** (in `loader_cpc.c`, from dMagnetic
      `loader_dsk.c`). Done 2026-11-28.
  - The Pawn 2.4, Jinxter, Corruption and Fish! are tested: all four
    walkthroughs play to the end, undo, save, restore, restart and quit
    work, and each is in the manifest. Text only: the +3 releases have no
    pictures.
  - One disk per game, +3DOS format (sector IDs 1 to 9, one reserved
    track; the layout is checked against the disk's first sector).
    Extended images with sectors of odd stored sizes are read.
  - Files: 1 code, 2 second strings, 4 dictionary (all packed), 3 first
    strings. The Pawn's file 4 and file 5 of the others unpack to a block
    of the interpreter's own data (not a picture, not the dictionary: The
    Pawn stops after one command if it is used as one, as dMagnetic's
    loader would have it). File 0 is the interpreter.
  - Guild and Myth, added 2026-12-11 from World of Spectrum and Spectrum
    Computing images: both walkthroughs play to the end, and undo, save,
    restore and restart work (manifest `guild-spectrum`, `myth-spectrum`).
    - The +3 Guild is version 1.3, built as Jinxter is: version 2, with
      its dictionary in file 4 and Jinxter's kind of undo point. As
      version 1 it reads no dictionary and understands no word.
    - Myth names its files as Fish! does, so it is told apart by its
      code: the branch around its question about the membership number
      of the Official Secrets club, which becomes a BRA, as on the C64
      and MS-DOS.
    - Spectrum Computing's second image (`Myth_2.dsk.zip`) is a bad dump:
      a sector of FILE1 at 0x5800 is zeros. It is reported as damaged.
  - Found on the way: the C64-derived undo patterns for Jinxter and Fish!
    were wrong (no match in Jinxter, the wrong address in Fish!), so undo
    did nothing in CPC Jinxter. Both now have
    patterns of their own (`undo_at`); CPC Jinxter is in the manifest
    with its walkthrough.
- Sweep of every disk image in the downloads folder with
  `magtest --identify`, 2026-11-28: 79 images, 72 identified. The seven
  that are not are all accounted for: the two Myth Amiga images that are
  not AmigaDOS disks, disk 1 of the Amiga and of the ST Collection (no
  game on it), the two bad dumps of The Pawn for the ST, and `PAWN2.D64`
  (a cracker's documentation and hints disk).
- [x] **Copy protection.** `xtractmw.c` patches the password check
      (`Protection` offset). `emu.c` A0DE also "removes the manual check". Make
      sure every loader path ends with the same patched code as the `.mag` path
      the game list already expects (`games.txt`).
  - Checked 2026-11-27 for both loaders, all ten fixtures: the header's undo
    size and undo pc name the right `games.txt` row, and every patch listed
    there (protection, and Jinxter's crash fix) is in the `.mag` the loader
    builds. Corruption 1.11 and the three Collection games have none listed.
    The manifest pins those `.mag` hashes, so a regression shows up there.
  - Each new loader has to repeat this for its rows (C64 Guild, Jinxter,
    Myth and Pawn have extra ones).

### Tests

- [x] A headless test in the style of the scratch `gfxcheck.c`
      (`test/magtest.c --gfxcheck`, run by `test/run_tests.sh`).
  - Link `emu.c` with stub callbacks.
  - For every loader and fixture: init, extract every picture, run every
    animation to the end.
  - Expect 0 failures. For Wonderland expect 121 pictures, 32 animated
    (`rablan` has 0 frames in the original data).
- [x] Byte-compare each loader's `.mag` with the converter-produced `.mag` for
      the same release (done by hand where the converter can read the
      release; the manifest pins the result).
- [x] Fixtures can't be committed (commercial). `test/manifest.tsv` pins
      them by sha256 and `run_tests.sh` locates them.
- [x] Transcript tests: play the `.rec` walkthroughs from each release and
      pin a hash of the transcript (2026-11-27). `manifest.tsv` has two more
      columns, the script and the transcript's sha256; `run_tests.sh` plays
      the script with `mt --gfx-off` and compares.
  - The RNG drift was one step. The interpreter that recorded the scripts
    seeded before the input call stirred the generator; `emu.c` calls
    `rand_emu()` and then asks for input, so a `#seed` line read inside
    `ms_getchar()` lands one step late. `magtest.c` now steps once after
    seeding. Proof: Fish's cabinet combination comes out as the 361 that
    `Fish.rec` types and the 921 of `FishColl.rec`.
  - `Fish.rec` and `Guild.rec` have a second `#seed` after `restart`.
  - Results from the original files: Pawn 350/350, Guild 1.1 won,
    Corruption 1.11 and 1.12 200/200, Fish 1.02 (both dumps) and 1.10
    501/501, Collection Guild won, Wonderland completed with 480/501.
  - Jinxter 1.05 DOS does not complete with any of the three Jinxter
    scripts: `Unlock Box With Plastic Key` picks the match box rather than
    the mailbox, so the scripts were written for another release. The
    transcript is pinned all the same.
  - `--gfx-off` clears `ms_graphics_at_start` (see the graphics flag item
    above): `Wonder.rec` and `GuildColl.rec` type `graphics` to switch
    pictures on, which would switch them off otherwise.
  - Not covered: `Myth.rec` (no DOS Myth fixture; the Amiga disk has
    `MythAmiga.rec`), `Fish103.rec`,
    `Jinxter13.rec` (no matching releases) and `JinxterBug.rec`. No row of
    the manifest names the last three.
- [x] A restart asks the game for the opening room's picture again, as the
      first start does (2026-12-24). The picture room was one of the things
      a restart did not reset. Three DOS Magnetic Windows transcripts
      (Wonderland, Collection Guild and Fish) and the two undo ones of
      Wonderland and Guild have one more `[pic ...]` line each, and new
      hashes; nothing else in them changed. The 68000 games restart by
      another path (`native_reread()`), which still keeps the room.
- [x] Damaged files (2026-12-24): `make -C test damage` cuts the `.mag`,
      `.gfx` and `.hnt` of four DOS games short, and sets each byte of their
      headers to 0 and to 255. 1452 files, no finding.

---

## Part 2 — Magnetic Windows front-end features

### What the game asks for

`emu.c` `do_line_a()` case 2 (A0DF) receives MW requests from game code.
Today:

| Type | Sub | Meaning | Status |
|---|---|---|---|
| 7 | — | show picture | works (`ms_showpic`) |
| 1 | — | exits of the room being left, d1 = direction moved (same record as type 3; for the automap) | ignored |
| 2 | — | sent once at startup *(unknown)* | ignored |
| 3 | — | **exits of the current room**, sent on entering a room and when exits change | `ms_exits()` (2026-11-28) |
| 10 | 0 | open **carried items** window (game command `CARRIED`) | `ms_openwindow()` toggles the Glk items window (2026-11-28) |
| 10 | 1 | open **room items** window (`ROOM_ITEMS`) | same |
| 10 | 2 | open **map** window (`MAP`) | `ms_openwindow()` toggles the Glk map window (2026-11-28; Wonderland only, else "[This function is not supported.]") |
| 10 | 3 | open **compass** window | `ms_openwindow()` toggles the Glk compass (2026-11-28) |
| 10 | 4 | help/hints | works (`ms_showhints`) |
| 13 | 0 / name | stop / play music | `ms_playmusic()` in `glk.c` plays the MIDI file on a Glk sound channel |

The record is at a1: u16 length, type byte, data. Verified 2026-11-28 with a
tracing build of `emu.c`:

- **Type 3 / type 1 data**: `room, count, (direction, destination room) ×
  count`. Directions: 0 N, 1 NE, 2 E, 3 SE, 4 S, 5 SW, 6 W, 7 NW, 8 up,
  9 down, 10 in, 11 out (`MS_DIR_*` in `defs.h`; in and out confirmed by
  typing them at the River Bank).
  - A destination equal to the room itself is a direction the game answers
    with a message, not an exit: all ten while falling down the well, and
    the Fish goldfish bowl. The Glk compass leaves those out.
  - The Collection games send the same records, so the compass works in all
    four Magnetic Windows games.
- **A0E0** is only a notice: d1 = 2 says the carried items window is out of
  date, d1 = 3 the room items window (d0 = the object that moved, a0 = its
  record). It carries no list. `emu.c` passes it on as `ms_itemschanged()`
  and then asks the game for the list, as the original did (next point).
- **Requests**, worked out 2026-11-29 from the Amiga interpreter in Ghidra
  (`req2_read_line`, the queue function at 0x1e7a2, delivery at 0x1e34e) and
  by sending them to DOS Wonderland in the emulator. A request reaches the
  game in place of a line: its data lands in the line buffer with the last
  byte cleared, the kind in D1 (0 = a line). Kinds:

  | Kind | Data | What the game does |
  |---|---|---|
  | 3, 4 | none | choose the room list (3) or the carried list (4) for 0x26. With 2 or more data bytes the list comes back empty |
  | 0x22 | `%`, letter, object word, 0 | prints a format on the window-title channel (D3 set; block 0x55 = 2): `%n` "grey dress", `%t` "the grey dress" (title of the detail window), `%i` the examine text (body of the detail window) |
  | 0x23 | | sends the map again (packets 2 and 1) |
  | 0x25 | text | a line for the main window |
  | 0x26 | none | sends the chosen list: packet 9 (pad byte, count word), then one packet 8 per thing (pad byte, object word, icon name string, e.g. Emily 0x78 `ic322`, grey dress 0x97 `ic168`, book 0x9b `ic307`) |
  | 0x27 | room word, 0 | shows the room's picture (used by the map) |
  | 0x29 | object word, 0 | writes a 2-byte little-endian mask of the verbs that apply at the start of the line buffer, in menu order (examine, open, close, get, wear, drop, remove, drink, eat, search): book 0x0009, Emily 0x0001 |
  | 0x2a | | marks the hints as used |
  | 0x2b | strings | answers with packet 11 (a list of objects) |
  | 0x20, 0x21 | | print "Whoops - hit do ev dummy!!!" |
  | 0x24 | | *(unknown)* |

  The original queued 4 or 3 and then 0x26 at the next line read after an
  A0E0 notice. The game decides what is listed: the worn clothes are in the
  carried list, and the room list has scenery that can be acted on (doors,
  the paw prints) but nothing that is hidden.
- **Object table**, decoded 2026-11-28. Records are 14 bytes at
  `properties + 14 × object`, objects 1 to `fp_size` (484 in Wonderland).
  Byte 6 is how the object is placed, bytes 8–9 where:

  | Byte 6 | Meaning |
  |---|---|
  | 0x00 | simply there: in room N, or carried when N is 0 |
  | 0x01 | related to (on, a fixture of) object N. Rooms are the first objects, so for them object N is room N: Emily "on" the bank |
  | 0x02 | hidden |
  | 0x04 | worn by the player (N = 0) |
  | 0x08, 0x10 | part of the player (0x18: hands, head) or of object N (0x11: a label) |
  | 0x20 | inside object N |
  | 0x40 | is a room (N = itself) |
  | 0x80 | not in the game (yet) |

  Checked against the INVENTORY text at four points of the Wonderland
  walkthrough and at the start of the three Collection games.
- **Object names**: the dictionary is a run of sections ending in 0x82;
  words end with a bit-7 character; 0x81 is a missing word. Section 6 holds
  the nouns in object order (623 in Wonderland, the ones past `fp_size` are
  words only), section 5 the adjectives, 7 the directions, 8 the system
  commands (`MAP`, `COMPASS`, `CARRIED`, `ROOM_ITEMS`, `TIDY`, `REFRESH`,
  `EXPLODE`, `SOUND`...). Sections 29–30 look like per-noun adjective lists
  *(not decoded)*.
- **Icon numbers are not object numbers.** The game names the icon of each
  listed thing in packet 8: Emily is object 120 with `ic322`, the grey dress
  151 with `ic168`, the apron 153 with `ic99`. (An earlier note here said
  the opposite.)

### What the data contains (DOS Wonderland, verified 2026-10-20)

| Type | Count | Contents |
|---|---|---|
| 3 | 2 | `mapltr`, `mapcdt` |
| 4 | 232 | data: `code`, `text`, `index`, `wtab`; `map*` automap tables (`maplev`, `mapdat`, `maplca`, `mapsir`, `maptok`); `helpee`/`helpxt`; music `t-*`; one **hotspot table per picture** |
| 5 | 285 | small 1-bit images: **207 item icons** `ic99`…`ic354`; 63 `mapN` tiles (78 bytes); 14 UI icons `I*` (`Ipen`, `Igauge`, `Igraph`, `Iblock`, `Idcard`, `Ihcard`, `Iscard`, `Iccard`, `Irun`, `Ichart`, `Iccub`, `Iocub`, `Ifold`, `Ifile`); `cpass` |
| 6 / 7 | 226 each | pictures (Huffman bitstream / tree) |
| 8 | 52 | fonts |
| 9 | 4 | `mapcdr`, `maporg`, `mapexi`, `mapcdo` |
| 10 | 4 | mouse cursors |

- **Item icons `icNNN`** (207 of them, `ic99`…`ic354` with gaps). These are
  the monochrome pictures shown in the ST/Amiga inventory window.
  - Record: 6-byte header `18 00 18 00 48 00` (LE u16 width 24, height 24,
    byte size 72), then 72 bytes of bitmap.
  - Bitmap: row-major, 3 bytes per row, **least significant bit = leftmost
    pixel**, set bit = black. Rendering MSB-first gives scrambled shapes.
  - A contact sheet decoded this way is in
    `~/Downloads/Wonderland_converted/item_icons.png`. It shows recognisable
    objects: the LARD and FLOUR jars, a teapot, keys, a bottle, the White
    Rabbit.
  - The DOS `.RSC` set and the Amiga `more*` set have the same 207 names with
    byte-identical data.
  - NNN is not the object number; packet 8 pairs objects with icon names
    (see the requests above).
- The `I*` UI icons:
  - 32×32 pixels, 1 bit per pixel. Each record is a 6-byte header
    (`xx xx 20 00 80 00`), then 128 bytes of bitmap (`Ifold`/`Ifile` are
    smaller). Presumably the same LSB-first bit order *(unverified)*.
  - The names suggest the window-bar or tool icons of the MW interface. The
    four `I?card` look like card suits, and `Iccub`/`Iocub` look like a closed
    and open cupboard.
- The Amiga type-5 set has 320 entries. On top of the DOS set it has compass
  art: roses `bcomp`/`mcomp`/`scomp` (big/medium/small) and direction
  pointers `[b|m|s][n|s|e|w|ne|nw|se|sw|d]ptr`.
- **Amiga/ST resources come in two sets**, verified 2026-10-20:
  - `all.rdf` → `all.1` … `all.5`: `code`, `index`, pictures (types 6/7).
  - `more1/2/3.rdf` → `more1.1` (4 bytes), `more1.2` (131179 bytes; the
    copies on each disk are the same size), `more1.3` (6086 bytes). They hold
    `text` (80936 bytes), `helpee`/`helpxt`, the map tables (types 3/4/9),
    the 320 type-5 images and the cursors.
  - Loaders must read both sets. The earlier note that the Amiga lacked types
    3/5/9 was wrong: they are in the `more` set.
- **The original windows in DOSBox-X** (DOS Wonderland, `game -disp e`,
  looked at 2026-11-29):
  - Item windows show each thing as its icon with the `%n` name under it
    (adjective and noun). The inventory mixes carried and worn. River Bank
    lists Emily, book, grey dress; Pear Grove luscious pears, pear tree.
  - A double click on an icon opens a window with the examine text. The
    right button gives a verb menu (examine, open, close, get, wear, drop,
    remove, drink, eat, search) with the verbs that don't apply greyed.
  - On a picture the left button does nothing; the right button gives a
    menu headed `NAME =>` with the same verbs.
  - A compass arrow types `Go East.` and so on. The map agrees with ours.

### Tasks

- [x] **Item windows (carried / room items)**, done 2026-11-28 as one text
      window; with the icons since 2026-11-29.
  - `emu.c`: before a line is read the game is asked for the lists that are
    out of date and for the name of each thing (requests 4/3, 0x26, 0x22
    `%n`; `item_request()`), without flushing, reseeding or saving an undo
    state. `ms_items()` and `ms_item_name()` give the answers. Since
    2026-11-29; before that the lists were guessed from the object table
    and the names were bare dictionary nouns.
  - Also on for the Amiga and Atari ST programs (they had no lists before).
    There the object records aren't located, so worn things count as
    carried and the Glk window leaves the Wearing heading out.
  - `glk.c`: a text buffer window, 24 characters wide, at the right of the
    main window with the headings Carrying, Wearing and Here. It is checked
    before every input line and redrawn when a list has changed
    (`gms_items_signature()`). Each name is a hyperlink that types
    `examine NAME` (`gms_items_update()`, `gms_click_item()`).
  - **Icons** (Spatterlight only): each thing's icon is a margin image at
    the left of its name, inside the same hyperlink, so a click on the
    picture examines the thing too. A flow break after each name puts the
    next icon below.
    - `emu.c` keeps the icon name of packet 8 (`ms_item_icon()`).
    - The loaders put the icon resources into the map buffer beside the
      map tables (`build_map()`). The names are a letter, `c` and a number:
      `ic` in Wonderland (207), and in the Collection `fc` for Fish! (143),
      `gc` for Guild (217) and `ac` for Corruption (176). All are 24×24.
      Every icon a walkthrough names has a resource. The length word of
      an icon counts the rows in Wonderland and the whole icon in the
      Collection; `gms_item_icon()` took it for the rows until 2026-11-29,
      so the Collection's icons were all turned down.
    - `gms_item_icon()` writes each icon, the first time it is wanted, as
      a one-bit BMP (black on white, 96×96) to the end of one temp file,
      and registers that chunk with `gli_add_resource_from_path()`. It is
      drawn at 48×48 points. With pictures off (`glk graphics off`) the
      window lists names only.
    - Not looked at in the app window yet: the size, and what a list
      longer than the window does.
  - Off at the start. `glk items on|off`, or the game's own `CARRIED` and
    `ROOM_ITEMS` commands, toggle it. Works in all four Magnetic Windows
    games.
  - `magtest --items` prints the lists when they change, each thing with
    the name of its icon, and `--hotspots` lists the icon resources; pinned in the
    walkthrough transcripts of the manifest.
  - Open:
    - A verb menu like the original's: request 0x29 gives the verbs that
      apply. Glk has no menus; a second row of links would do.
    - `glk undo` does not make the game report the exits again, so the
      compass can be one room behind until the next move (the item lists
      are asked for again). Restoring a saved game does report them.
- [x] **Clickable pictures** (hotspots), done 2026-11-28.
  - Wonderland only: 113 of its pictures have a type-4 resource of the same
    name. The Collection games have none.
  - Entry: u16 name length (0 ends the list), name, u16 **priority**, u16
    **alias**, u16 rectangle count, then rectangles of four s16 (left, top,
    right, bottom) in picture pixels. Right and bottom are exclusive; left is
    -1 where the area starts at the picture edge.
    - Priority: where rectangles overlap the highest wins, e.g. bottle 9 over
      glass table 8 over doors 5.
    - Alias: 0, or the 1-based index of the entry whose rectangles this name
      shares (then priority and count are 0), e.g. `lantern` for the pears
      once they have become lanterns.
  - `loader_mw.c` `build_hotspots()` collects the tables into
    `ms_loaded_game.hot`; `ms_hotspot_at()` in `loaders.c` does the lookup;
    `ms_picture_name()` in `emu.c` gives the name of a picture.
  - `glk.c`: a mouse click on the graphics window is mapped back through the
    centring offset and pixel scale, and types `examine NAME` at the prompt
    (`gms_click_picture()`, `gms_read_line()`). Plain Glk: mouse input in the
    graphics window, `glk_cancel_line_event`, and manual echo where
    `gestalt_LineInputEcho` allows.
  - Tested headless with glkdrive plus a scratch `mouse:X,Y` entry
    (`examine river`, `examine trees`, `examine pear`); `magtest --hotspots`
    is pinned in the test manifest.
  - Open:
    - A click always types the primary name, never the alias. Picking the
      alias needs the game state (which name is current).
    - In the original the left button did nothing on a picture and the
      right button gave a verb menu (see the DOSBox notes above); `examine`
      on a click is our own choice.
- [x] **Compass**, done 2026-11-28 as text in the status window.
  - The game reports the exits itself (A0DF type 3, see above) through
    `ms_exits()`.
  - `glk.c` grows the status window to three rows and draws at its right edge

        NW N NE  U In
        W  +  E
        SW S SE  D Out

    with a dot for a compass point that has no exit, and up, down, in and out
    shown only when they exist. Each direction is a hyperlink that types the
    direction (`gms_compass_draw()`, `gms_click_compass()`). Without
    hyperlink support in grid windows the compass still shows, unclickable.
  - `glk compass on|off`; the game's own `compass` command toggles it too.
  - `magtest --exits` prints the reports; pinned in the walkthrough
    transcripts of the manifest.
  - Open: the original art (`bcomp`/`mcomp`/`scomp` and the `*ptr` pointers)
    is only in the Amiga/ST `more` set, which has no loader yet. The DOS set
    has one `cpass` image *(not looked at)*.
- [x] **Map**, done 2026-11-28 for DOS Wonderland, and 2026-11-29 for the
  games of the Collection (see "The Collection" below), as a graphics window at
  the right of the main window (40 %), drawn from the game's own tables with
  `glk_window_fill_rect` only: the map is painted into a surface of the
  shared rasteriser `common_utils/rgbsurface.h` (as the Scarier and Quest 5
  maps are) and the rows that changed are sent as rectangles.
  - Formats (documented in `loaders.h`; the meanings were confirmed on
    2026-11-28 from the Atari ST host program, see below). Rooms are
    numbered from 1; room n has entry n - 1. Words little-endian.
    - `maporg` (type 9): per room u16 x, y of its tile on one sheet shared
      by all levels; rooms 36 apart, tiles 24 square; 0xffff = not on the
      map.
    - `maplev`: per room, its level (0-8). Each level is a pane, a window
      on the sheet around its rooms and area names plus a tile's width,
      made when the player first comes to the level and put in front each
      time they do. `mapltr` has names "Level 0" to "Level 5", which the
      original never loads (see below).
    - `maplca`: "level change actions", per level a list of (action, level)
      pairs ending 0xff, run on the level panes when the player changes
      level: 1 show, 2 show all but, 3 hide, 4 hide all but, 5 thin
      border, 6 fancy border, 7 no border, 8 to front, 9 to back.
      Wonderland: `04 01 ..` on most levels, so level 1 stays up under the
      pane of the current one; `04 02 05 00` on levels 2 and 3, so pane 2
      stays up under pane 3 and level 1 is put away.
    - `maptok`: per room, the number of its `mapN` tile; 0xff none.
    - `mapdat`: per room 8 bytes, N NE E SE S SW W NW: the number of the
      `mapexi` record that draws that exit (record 0 = none). The original
      draws an exit only after the game has listed it in an exits message
      for that room.
    - `mapexi`: records to -1: record 0 is the word 3; a line `0, flags, n,
      n+1 points`; or a mark `kind, flags, x, y`, a picture built into the
      host program: kind 1 15x23 (arrow away to the north-east, at room
      78), kind 2 12x19 (a stem with shortening bars, a way that goes on
      for ever, below the river bank), kind 4 12x5 (arrow right, between
      rooms 13 and 30). The bitmaps were lifted from the ST program (data
      at 0x36926, 0x36900, 0x36954 of the loaded image, in that order of
      kind). Kinds 1 and 2 were the wrong way round until 2026-11-29; the
      positions settle it: the stem of kind 2 at (246,228) is under the
      middle of room 3's tile, and the tail of kind 1 at (478,146) ends at
      the top right corner of room 78's.
    - `mapsir`: "stairs in room". A room the game reports an exit up or
      down for is drawn with tile 2 (up), 6 (down) or 5 (both) instead of
      its own, unless it is in this list (its own tile shows the stairs).
    - `mapcdt`/`mapcdr`/`mapcdo`: area names ("By the River", "Palace"...),
      the rooms that make each appear, and where it is written.
    - Visited: byte 4 bit 4 of a room's object record (only for records
      whose byte 6 has 0x40; the bit means something else for things).
      It is in game memory, so saves and undo keep it. `ms_room_visited()`.
      The game only sets it when it describes the room, so a room entered
      without a light ("It's too dark to see") never gets it: Guild's
      Junction Chamber, entered dark, vanished from the map once the player
      left (fixed 2026-11-30). The original doesn't use this bit to draw:
      the Collection's Amiga `game` program keeps a 0x34-byte record per
      room (cleared at map load, 0x29ff0), and the exits message handler
      (0x28ce4, reached from subtype 0x11 in 0x28f60) sets bit 0x80 of
      byte 0x2e of the reported room's record, lit or not; the redraw
      (0x28f60 case 0) draws the rooms of the level with that bit set. The
      record is front-end state, not saved. `gms_map_room_seen()` draws a
      room that has either the game's bit or an exits report
      (`ms_room_exits()`, `MS_EXITS_KNOWN`), so after a restore the game's
      bit still brings back the lit rooms visited before it. The exit
      reports are kept by the emulator (`room_exits[]` in emu_items.c,
      moved out of the Glk front end 2026-11-30): cleared on a new game, a
      restart (`ms_restart()`, and native call 4, the reread of the
      starting data that Wonderland and the Amiga Collection ask for only
      on RESTART) and a successful restore (the three `ms_load_file()`
      calls), and copied with each undo level, so an undo puts back the
      reports of the turn it returns to.
      In the Amiga/ST programs (version 5) the same table is in the
      program's data; `native_find_properties()` in `emu.c` finds it from
      the lookup routine (`cmp.w #count,d0` ... `mulu.w #14,d0` /
      `lea table(a4),a0`; Wonderland 1.27: 0x3ef0 into the code, 0x1e4
      records). Before 2026-11-29 it wasn't found, so the map showed only
      the current room and worn clothes were listed as carried.
      Guild in the Collection (Amiga/ST) has the routine without the
      comparison (`andi.l #$3fff,d0` / `mulu.w #14,d0` ...); found that
      way since 2026-11-29, before which its map would have shown one room.
  - `loader_mw.c` `build_map()` passes every `map*` resource on behind its
    name and length; `ms_map_table()` finds one.
  - The Collection, 2026-11-29 (DOS sets G, C, F and the Amiga disks; read
    from the Amiga program). Same code as Wonderland's with these
    differences, all in `loaders.h`:
    - The tables are named after the game: `gui`, `ass` (Corruption) and
      `fis` + `org`, `lev`, `lca`, `tok`, `dat`, `exi`, `sir`, `cdt`, `cdr`,
      `cdo`. `build_map()` finds the prefix from the `???org` resource and
      passes them on under Wonderland's names. No `ltr`.
    - `maptok` is a word per room. Tiles: Guild 500-597, Corruption
      300-407, Fish! 100-207; stairs 900 up, 901 down, 902 both. Rooms:
      Guild 125, Corruption 45, Fish! 100. `maplev` 0xff = on no level
      (three rooms of Fish!).
    - `mapexi` has kind 5, `5, flags, n, x, y`: draw picture `map<n>`
      there. Pictures need not be 24 x 24. Guild's one names `map600`,
      which is not in the set.
    - An area name that begins with byte 1 names a picture to draw at the
      area's place: the streets and the duck of Corruption, the railway of
      Fish!.
    - `maplca` matters here. Guild: every level `04 00` and a border for
      itself, so level 0 lies under one pane. Corruption: levels 1 and 2
      (and 4) stack as thin panes with level 0 put away; level 3 (the car
      park) is a fancy pane over level 0. Fish!: levels 0, 1, 2, 3, 5, 13 and 14 are
      whole sheets without a border, shown one at a time; the others are
      panes over one of them.
    - Borders (window kinds of the original): fancy = an 11 pixel band of
      paper with frames 11, 7, 4, 2 and 1 pixels out; thin = a line with a
      2 pixel shadow right and below. A pane has the thin one until an
      action says otherwise, so Wonderland's panes have it too (they had
      no border here before).
    - Corrected 2026-11-30: 5 is the thin border and 6 the fancy one, not
      the other way round. Both the Amiga program (the jump table at
      0x2c032: case 6 at 0x2c162 passes the five-frame procedure 0x28870
      with frame type 4) and the DOS Collection's (`GAME.EXE`, the
      overlay's table at cs 0x3b64:0x47e0) say so, and the DOS Collection
      draws Corruption's first and second floors thin and the car park
      fancy.
  - `glk.c`: `gms_map_*`, following the original: every level the player has been
    on has a pane (a blank sheet around its rooms and area names, with its
    border); `maplca` says which are up and how they are stacked, and the
    pane of the current level is in front. The pane state is interpreter
    state, not saved: after a restore every visited level's pane is up
    until the actions of the current level have run, with the borders
    their own actions give them. Exit
    lines are drawn once the game has reported the exit (`ms_exits()`
    keeps a mask per room; that is interpreter state, not saved, so after
    a restore rooms without a report show all their exits). Stairs tiles
    and the three marks as above. The outline of the current room (the
    outermost pixels of its tile) blinks every half second while a line is
    read, as in the original; `gms_timer_arrange()` shares the Glk timer
    with the picture updates. Area names are `mapcdt` at the
    `mapcdo` positions in the rasteriser's 5x7 font, shown once one of the
    area's `mapcdr` rooms is drawn (the original attaches them to those
    rooms too). The sheet is centred if it fits, else the current room is,
    clamped to the sheet's edges. Toggled by the game's `MAP` command or
    `glk map on|off`. Redrawn at every prompt and on arrange/redraw events.
  - Ghidra pass, 2026-11-28: the map code is in `WIN` on disk 1 of the
    Atari ST Wonderland (a.out-like header of 0x20 bytes, text 0x35f3c,
    linked at 0; strings `%slev`, `%slca`, `%ssir`, "execLevelChangeActions",
    "getExitImage"). Loader 0x2213c, exits message 0x1e858 (subtype 0x11),
    update 0x1e5d8, per-room exits and stairs 0x1edf4, level change 0x21582
    and its actions 0x218dc, marks 0x20110, level rectangle 0x20b16. Per
    game constants at 0x360aa: 113 rooms, sheet 600 x 456, 9 levels.
  - Checked headlessly by capturing the fill calls of a driven session and
    rendering them (start, 150 moves in, end of `Wonder.rec`): tiles, lines
    and frame come out right. `magtest --hotspots` lists the tables with
    checksums and `--items` prints `[visited: N]`; both are in the pinned
    transcripts.
  - Clicks, traced 2026-11-28 (ST `WIN`, map window handler 0x1e858). A
    click on a drawn room (hit test 0x20faa: its 24x24 tile, on the level
    of the pane clicked) flashes the room and sends "Go to"; the other
    mouse button pops up a menu "Go to" / "View graphic" (strings at
    0x1e840). "Go to" is greyed for the player's own room, "View graphic"
    unless the room has flag 0x20, which is the last byte of the game's
    exits message for it (so: "this room has a picture").
    - "Go to" (0x1537c) queues a command for the game in parsed form: bytes
      06 06, verb word 0x107c (per game, at 0x360b4), -1, the room number,
      0, -1, and the text "go to %s.\n"; the text window (0x13798) has the
      game expand the room's name into it, echoes it, and passes it on as
      request 0x25. Done here as a typed `go to <name>` with the room's
      dictionary word (`ms_item_name()`; rooms are objects 1-113), on a
      plain click: `gms_click_map()`. Checked headlessly: clicking the
      River Bank tile from the Pear Grove gives "go to bank" / "O. K.
      You're there!".
      The games run as native 68000 code (Wonderland on the Amiga and ST,
      the Collection on the Amiga and ST) have no dictionary file, so
      until 2026-11-29 a click there sent nothing. The dictionary is among
      their program's data: `native_find_dictionary()` in `emu.c` takes
      the longest run of bytes that could all be dictionary (at least 1024
      bytes, 6 sections); in Wonderland Amiga (0x510 in the code) and the
      three Amiga Collection games there is one, starting "THE A SOME".
      Checked headlessly on Wonderland Amiga and ST: "go to bank" from the
      field.
    - "View graphic" (0x153ea) sends the game request 0x27 with the room
      number as a word and a third byte. Done 2026-11-28: a click on the
      player's own room, where "Go to" means nothing, asks for its picture
      if the exits message said it has one. Checked headlessly: in the
      Pear Grove (the game puts the picture away on entering) the click
      brings up `grove`; a click on another room still sends `go to`.
      Since 2026-11-29 the click leaves no trace in the text: as the
      request answers the game's read of a line, it printed an empty
      command, a blank line and a new prompt. Now nothing is echoed, the
      game's answer is dropped if it is only a blank line and a prompt,
      and what was typed at the prompt is given back to the next read
      (`gms_quiet_request`, `gms_held_input` in `glk.c`).
    - How a request reaches the game (ST `WIN`): 0x142d2(code, data,
      length, ...) queues it (0 = typed line, 0x25 = parsed command, 0x27
      = view graphic) and 0x13e7e delivers it: the code goes to the
      window context + 0x4c and to 0x3839c, the data (at most 0x100 bytes)
      to the buffer at *0x38398, then 0x454 resumes the 68000 emulator
      (0x1ce), whose exits 1 to 12 are host calls dispatched through the
      table at 0x4a4. So every request is the answer to the game's one
      "read a line" call, A0E1: the data is in the line buffer at (A1),
      and D1, which is 0 for a typed line, has the code. `ms_request()`
      in `emu.c` does that: the interface calls it while the game waits in
      `ms_getchar()` and returns a newline. That D1 carries the code was
      settled by trying it (the game answers 0x27 by showing the picture),
      not by reading the game's code at its A0E1 (0x6f04 in the DOS
      `code`). Request 0x25 is not used here: "Go to" is typed text.
    - `mapltr` is not used, traced 2026-11-28. Neither program asks for
      it: the ST `WIN` builds only `%slev`, `%stok`, `%sorg`, `%sdat`,
      `%s%d`, `%scdt`, `%scdo`, `%sexi`, `%scdr`, `%slca`, `%ssir`, and the
      only "ltr" on the four ST disks or in the DOS files is the resource's
      own directory entry. Its six names for nine levels are a leftover.
      The word "Level" that the program does show is fixed text: the map
      window (titled "Map") has one menu, "Level", with "View next" and
      "Normalise" (strings at 0x1e298; built in 0x1e2b6, handler 0x205fa).
      "View next" brings up the pane of the next level that has one and
      scrolls the map to it; "Normalise" (0x21d46) puts that pane away and
      scrolls back to where the player is. Both are greyed while there is
      no other pane. No level is ever named.
  - The Collection's maps were checked headlessly the same way, with all
    rooms forced visited (a temporary hook, not in the tree): whole sheets
    of Guild, Corruption and Fish!, the thin and fancy panes, the stacked
    floors of Corruption, the picture labels.
  - Map controls as in Scarier's map: a row of buttons at the bottom
    left, zoom first (moved from the top right 2026-11-29) pans by a quarter of the window and zooms between 4 and 48 pixels a
    room (24 is the original layout; 48, added 2026-11-29, doubles each of
    its pixels, tiles, pictures, names and tile outlines alike). Zoomed
    out, rooms are empty boxes, with no tiles, exit pictures or names. The view moves
    only over what is shown: the seen rooms with a tile of margin and the
    reached area names, plus a pane's border where they come near it (not
    the whole bordered pane, which let the view go out over the blank part
    where the rooms not yet seen are, as far as the border and its shadow
    on the right and below); while that fits it is centered and the pan
    buttons are left out. A pan stops the
    map following the player until the room changes. A click within one
    room step outside the player's room types the direction that way
    (above = `north`, up and right = `northeast`, ...) when the room has
    that exit. Checked headlessly on DOS *Wonderland* with a glkdrive
    variant that paints FILLRECTs and sends clicks: zoom out, pan, follow
    after `east`, a north click with no exit doing nothing, an east click
    typing `east`.
  - Room pictures and undo, 2026-11-29. A room's picture comes with its
    description, so in brief mode a room visited before kept the last
    room's picture up. Now `emu.c` notes a room entered (an exits packet
    for a room other than the last, with the picture flag) for which no
    picture came by the next line read, and asks the game for it with
    request 0x27 before the line, as the map's "View graphic" does
    (`game_request()`, after the item list requests). The game answers
    with the picture only: the transcript gets no extra text or prompt.
    Undo went back to an earlier turn without the game sending its exits
    packet again, so the map kept the room before the undo as the
    player's. Each undo level now keeps the exits packet that was current
    then; `ms_undo()` reports it again and asks for that room's picture.
    In Spatterlight (GARGLK) the whole picture is painted in one go, and
    `on_screen` was left as it was; it is the last frame for a repaint,
    so resizing the window gave a black picture. It is now copied from
    `off_screen` after the paint. Checked headlessly on DOS *Wonderland*:
    `east`, `west` brings back `bank`, `east` again `grove`, `undo` `bank`
    with River Bank's box blinking, and a resize keeps the picture. The
    walkthroughs of the Magnetic Windows games have the same text, exits
    and item lists as before, with 13 (Guild) to 162 (Wonderland) more
    `[pic ...]` lines; their transcript hashes were updated.
  - Packet 1 (a room's exits for the map) was ignored until 2026-11-29.
    The game sends it when a room's exits change with the player staying:
    in Wonderland the field gets w>6 when the rabbit goes into its hole
    (`01 05 04 02 02 06 06 0a 02 0b 02 ff`), and the original draws the
    way west then. `emu.c` adds it to the exit reports `ms_room_exits()`
    answers from (until 2026-11-30 a callback, `ms_mapexits()`, did that in
    the front end); it doesn't touch the compass, as in the
    original, where only packet 3 reaches the Compass window. magtest
    ignores it, so the transcript hashes are unchanged. Checked
    headlessly: the field's tile has its exit west once the rabbit has
    gone.
  - Open: the Collection's maps were not compared with the original
    running, and the Amiga/ST Collection only through the loader's table
    list; no "View next" for the panes of other levels; the map controls
    not yet tried in the real app or on the stacked levels of Corruption;
    "View
    graphic" only for the player's own room; no menu, so no flash and no
    greyed items; a room whose
    dictionary word is shared with another may send an ambiguous `go to`
    *(not checked for all 113 rooms)*; the reported-exit masks are not in
    saves or autosaves; not yet looked at in the real app or compared with
    the original running.
- [x] **Music** (done 2026-11-29). Wonderland's six tunes play in the app.
  - The `t-*` type-4 resources are already MIDI files (format 0, one track,
    96 ticks a beat): `t-mus`, `t-cat`, `t-croq`, `t-crt`, `t-pal`, `t-madt`.
    `build_snd()` in `loader_mw.c` puts them in a MaSd `.snd` buffer for
    `emu.c` `sound_extract()`, for MS-DOS, Amiga and ST alike. `t-pal` and
    `t-madt` in the MS-DOS files run on past the end of the track; the
    length comes from the track header.
  - The files carry no tempo. The ones used are SndLink's (Stefan Meier,
    set by ear): 180, 95, 120, 100, 120, 120 in the order above.
  - `glk.c` `ms_playmusic()` writes the tune, with a set-tempo event put
    first in the track, to a temporary file, registers it with
    `gli_add_resource_from_path()` (a Spatterlight extension; outside it the
    function does nothing) and plays it once on a sound channel. A `.snd`
    file beside a `.mag` is picked up too.
  - `magtest` prints `[music N bytes, tempo T]`; `Wonder.rec` sets off all
    six. `--dump` writes `game.snd`.
  - Fish! in the Collection asks for `t-crt` in the courtroom, but the
    Collection has no tune: there is no `MThd` in its MS-DOS files or on
    any of its four Amiga or four ST disks (the same search finds six on
    disk 2 of Wonderland). The name is only in Fish!'s code and in the
    shell program's list of Wonderland's six tune names. So it stays
    silent, as it must have in the original.
  - Limits: *not yet heard in the app*, only built; whether the originals
    repeat a tune was not looked into (it plays once); the tempos are
    SndLink's guesses, not read from the original programs; the instrument
    samples (`Piano`, `Violin`, `Tuba`, …) are not used, the app's MIDI
    synthesizer plays the tunes; a tune does not resume after an
    autorestore. The temporary file is in glkimp's session folder, which
    goes when the interpreter exits (since 2026-12-10; before, it stayed
    in `$TMPDIR`, as the icon file did).
  - The title music of the early Amiga releases is another thing: a player
    of its own in the front program (`c1`, `j1`, `f1`, `Pawn16`; not in
    `guild1` or Myth's `m1`), "Title music by John Molloy", with a
    byte-coded score of up to 15 tracks in the program and the instruments
    as headerless signed 8-bit samples in files of their own (`c3`-`c13`).
    **Done** (`Generic/amiga_music.c`): the front program is run on
    `m68k.c` under a stand-in exec and dos, its vertical blank server is
    called fifty times a second and its four audio interrupt routines when
    a channel asks, and a model of Paula's sound channels writes a WAV
    file (22050 Hz stereo, a third of each side mixed into the other).
    Nothing of the score's format is known to the code. All four tunes go
    round for ever; the render stops when the program's memory is as it
    was at an earlier frame (Corruption 219 s, back to 0.4 s; Jinxter
    209 s, to 11.8 s; Fish! 126 s, to 9.3 s; The Pawn 211 s, to 1.8 s).
    The part that goes round is started at its quietest moment instead
    (Corruption 217.6 s, Jinxter 195.5 s, Fish! 114.3 s, The Pawn
    206.2 s, all in silence), with the sound up to there added after the
    end; the Pawn's seam had cut into its fourth note. The channels'
    interrupts need exec's master bit in INTENA: the Pawn's player writes
    back what it read from INTENAR, and without it the instruments
    looped whole instead of going on from attack to loop.
    `glk.c` plays the part before that point once and the rest repeating,
    under the title picture, and stops on the key. Making a tune takes
    about a second, after the picture is up. `magtest --gfxcheck` pins a
    checksum of each. Limits: not yet heard in the app, and not compared
    with a real Amiga or an emulator; an instruction is counted as 12
    cycles whatever it is (NOP 4, DBRA 10), which sets how long the
    player's fade loops last; no filter (the A500's 4.4 kHz RC and the
    3.1 kHz LED filter, on as the machine boots, as the programs leave
    the CIA alone), so the highest notes carry some folded-back hiss
    (the output, 160.85 colour clocks a sample, was timed at 160 until
    2026-11-30, half a percent slow and flat); a short gap where the
    repeating part takes over, since that waits for Glk's sound
    notification, now falls in silence.
- [ ] **Fonts and cursors** (types 8, 10): not needed. The Glk styles replace
      them.

### Ordering suggestion

1. ~~In-memory init + MW DOS loader~~ (done 2026-11-27) (Wonderland and the Collection get pictures
   with animation without a converter).
2. ~~DOSBox check of the original item/map/compass windows~~ (done
   2026-11-29).
3. ~~Clickable pictures, compass, item windows~~ (done 2026-11-28).
4. ~~Remaining platform loaders~~ (original DOS done 2026-11-27, C64,
   CPC, Spectrum +3, Atari 8-bit, Apple II and Archimedes 2026-11-28).
5. ~~Map~~ (done 2026-11-28). ~~Music~~ (done 2026-11-29). Amiga/ST story
   extraction.

### Reference: scratch tools from the 2026-10-20 Wonderland conversion

- `mw2gfx.py` — MW resources → MaP2 `.gfx` with animations. A copy is in
  `~/Downloads/Wonderland_converted/`.
- Key format notes it encodes:
  - MW picture: u32 magic, 16-word palette, w/h at 0x24/0x26, bitstream size at
    0x2a, bitstream at 0x2c.
  - Huffman: tree bitmasks at 0x00/0x120, branches at 0x20/0x140, escape at
    0x240.
  - RLE: escape then 0xff = literal escape; escape then n = repeat the next
    symbol n+4 times.
  - Two pixels per symbol (low nibble first); every row is XOR'd with the row
    above.
  - Animation tail: frame count, then per frame `w, h, transparent colour key
    (≥16 = opaque), size, bitstream` using the same tree. The position tables
    and playback script that follow are already in MaP2 layout.
  - MaP2 frame: 2-byte pad, `read_l2` size, w, h, 0, planar data, then an
    optional mask (`((w-1)/8+2)&~1` bytes per row; a set bit = transparent).

## The interpreter's change history (from `emu.c`)

The version history that headed `emu/emu.c` until 2026-11-30, as it was. The initials are those of the authors named
in `emu.c`'s header.

```
0.1  123096 : Making the 68000 emulation work. Converting C64 6510 code to
    -010297   C isn't all that much fun. Don't mention the word "BUG".

0.2  010397 : Debugging, debugging, debugging... Probably quite a lot left
              as well. Haven't tried it out in practice yet.

0.3  010497 : String decoding now works. Trying out on the real thing - more
              bugs, modest success. Implementing some very specialized
              instructions. 0xA0FF gives the word nightmare a whole new
              meaning.

0.4  010597 : Getting better... More specialized instructions coming up. The
              output routines are up and running as well. Occasional
              emulation bugs still show up due to my MS-style program
              developing techniques ;-) First playable version [The Pawn].

0.5  010697 : Trying out with Jinxter. Sigh... Back to reverse engineering
              (10+ new instructions, separate dictionary and two string
              banks - these guys sure had some space problems).

0.6  010997 : Guild of Thieves seems to work now as well. Jinxter still has
              a small problem with the parsing (I know of _one_ different
              reaction) - probably due to the not-so-nice dict_lookup2().
              Load/Save implemented.

0.7  011097 : The last (major) bug is now fixed (an 8-bit variable instead
              of a 16-bit one messed up the adjectives). Small cleanup.

0.8  011397 : Now also runs Fish and Corruption. Small status-bar fix.

0.9  011497 : New single-file format. Improved user friendliness.

0.91 011597 : More cleaning. Random number range fixed. Other minor bugfixes.

0.92 011897 : Major dict_lookup() overhaul. Minor cleanups. <= 64K memory
              blocks. Seems like the file format wasn't that great after all
              (most suitable for one big block).

0.93 012097 : New file format. Fast restarts (no loading). UNDO implemented.
              Subtle but fatal bug in Write_string() removed [Corruption].

0.94 012397 : Emulation bug (rotations) fixed. Prng slightly improved, or
              at least changed. :-) Admode $xx(PC,[A|D]x) implemented.

0.95 012597 : Another one bites the dust - bit operations with register
              source were broken. __MSDOS__ ifdef inserted (changes by
              David Kinder). Error reporting improved (initiative by
              Paul David Doherty).

0.96 012697 : No flag changes after MOVE xx,Ax (version>1) - Duhh...

0.97 020497 : Small output handling bug (0x7E-handling) for version>=3

0.98 040497 : Pain, agony... Another bit operation bug spotted and removed.
              A difference between version 0 and the rest (MOVEM.W) caused
              problems with Myth. Also, findproperties behaved badly with
              bit 14 set (version 3 only?). dict_lookup() didn't recognise
              composite words properly.

0.99 041697 : ADDQ/SUBQ xx,Ax doesn't set flags for (version>=3) [corruption]
              Small dict_lookup() fix (must be checked thoroughly once more).
              Difference between versions in findproperties caused problems
              with Jinxter. [light match/unicorn]. Integrated gfx-handling.

0.9A 050397 : = instead of == caused problems. Sign error in do_findprop()
              Stupid A0F1 quirk removed. SAVEMEM flag added.

0.9B 050997 : Small ms_showpic() modification.

0.9C 051297 : Fixes for running Magnetic Windows games.

0.9D 080297 : Minor improvements to save some memory. Bug fix: Last picture
              couldn't be extracted when SAVEMEM was set. Use time() to get
              initial random seed.

1.0  082897 : First public release.

2.0  081599 : [DK] Fixed Wonderland bug: ADDA and SUBA don't change
              the condition codes.
              [DK] Changed the A0EF line A opcode to do nothing, rather
              than exit the interpreter. This opcode is used by the
              PRINTER command available in some games.

2.0  082799 : [DK] Merged in Stefan Jokisch's MS-DOS changes.
            : [DK] Changed MS-DOS ifdefs to also depend on __BORLANDC__.

2.0  092699 : [DK] ADDA and SUBA always operate on the entire address
            : register, rather than using the opcode size.

2.0  101699 : [DK] Changed handling of string buffer to cope with
            : MS-DOS limitations.

2.0  102399 : [DK] Fixed spurious capitalization and leading white
              space problems.

2.0  102499 : [DK] Hopefully fixed problem in dict_lookup() with
              dictionary words ending with a space character.

2.0  102699 : [SM] Added code to line_a DF for displaying pictures
              in version 4 games. Also modified line_a E1 (readline)
              for additional security check to avoid false DF actions

2.0  102799 : [SM] Changed line_a DF for game locations where the
              picture request is not the first DF after keyboard input.

2.0  102999 : [SM] Another slight modification of DF for Collection games
              compatibility

2.0  103099 : [DK] Fixed "#undo" for version 4 games.

2.0  110299 : [SM] One more fix to DF code for image indexing

2.0  110799 : [DK] Disabled calls to ms_statuschar() for version 4 games.
              Disabled printing of spurious '@' characters to the status
              bar (Spectrum Pawn 2.3)

2.0  110999 : [DK] Added an extra allowed return code to ms_getchar()
              of 1, which means that the calling opcode should be
              terminated immediately. This is needed to prevent possible
              corruption of the game's memory in interpreters which
              allow a new game to be loaded without restarting
              (e.g. the Windows version).

2.0  112099 : [DK] Allowed all games to have a code segment greater than
              65536 bytes. This is needed for Acorn Jinxter 1.3 to run.

2.0  112199 : [NK] Fixed dictionary code for Guild of Thieves 1.3.

2.0  112199 : [PDD] Made whether or not a game has a separate dictionary
              independant of the version number.

2.0  121399 : [DK] Changed fix for spurious capitalization to apply to
              all game versions.

2.0  011500 : [DK] Added support for a new graphics format for the
              Magnetic Windows games.

2.0  012900 : [DK] Fixed a bug in ms_extract2 and tidied up ms_showpic
              and ms_extract.

2.0  020500 : [DK] For v4, ms_showpic() is only called if pic_index > 0.

2.0  021100 : [DK] Updated #define for MSDOS to include lfopen().

2.0  022700 : [DK] A0E3 appears to be used to turn windows on and off.
              If it is called with d1 == 0 then graphics are turned off.
              [DK] Fixed a problem with v4 graphics not showing after
              loading a new .mag file into the interpreter.

2.0  040900 : [DK] Completely changed the graphics format for v4 games.

2.0  041500 : [DK] ms_get_anim_frame() now returns a masking flag.

2.0  041700 : [SM] ms_get_anim_frame() now returns the frame mask. One bug
              removed that messed up the frame sequence.

2.0  042200 : [DK] More animation work.

2.0  050400 : [SM] Even more animation work.

2.0  050500 : [SM] Oh no, more animation work.

2.0  050700 : [DK] A little tidying up.

2.0  060300 : [DK] More tidying and adding type casts to prevent
              compiler warnings.

2.0  061800 : [DK] Merged in Stefan's latest animation changes.

2.0  070900 : [DK] Figured out what the final argument to the animation
              command 0x01 means, with the result that nearly all the
              animations in Wonderland play correctly.

2.0  072300 : [DK] Added an extra check to A0E3 to stop graphics being
              accidentally turned off in the Collection Vol. 1 games.
              Added animation command 0x00 (stop) for Corruption.

2.0  080600 : [SM] Minor change to A0DF code for preventing mysterious
              crash in MW-Fish!

2.0  081700 : [SM] Adjusted lower code offsets for A0DF, now the missing 
              Wonderland image comes up correctly.

2.0  081700 : [SM] Changed 03 animation command to act as "repeat comannd"
              with Collection games and "Stop" for Wonderland.

2.0  081700 : [SM] Changes to the 0x05 animation command for "outpal"
              picture.

2.0  082800 : [DK] Added ms_anim_is_repeating(), plus a few more minor
              corrections.

2.0  092300 : [DK] Added a workaround for problems with Wonderland's
              "catter" animation.

2.1  032002 : [SM] Added support for Magnetic Windows' online hints.

2.1  040202 : [SM] Added small A0DF workaround for non-supported functions.

2.1  042002 : [DK] Reset hint variables in ms_freemem().

2.2  020303 : [DK] Cleaned up hint code.

2.2  022303 : [DK] Added fallback hint support if ms_showhints() returns 0.
              [DK] Added argument to ms_getchar() to indicate if #undo
              should be translated.

2.2  022503 : [DK] Memory for hints is only allocated when needed.

2.2  031203 : [DK] Reduced the memory used for hints to about 45k, which
              seems to be small enough for MS-DOS.

2.3  080722 : [SM] Added support for Wonderland music scores. The scores 
              are identified by the accompanying picture name.

2.3  080723 : [SM] Added #sound control command to toggle sound support 
              on interpreter level

2.3  080725 : [SM] Added isSoundEnabled to check sound status on game level

2.3  080804 : [SM] line_A DF code completely rewritten. SoundEnabled,
              basetable and gfx_table removed 

2.3  080811 : [DK] Changed prototype for ms_sndextract and removed
              memory leaks.

2.3  080811 : [SM] line_A DF rewrite broke hints support. Fixed.

2.3  080812 : [DK] Changed prototype for ms_playmusic and removed the
              need for ms_sndextract as an externally visible function.

2.3.1 181223 : [DK] Fixed a buffer over-run problem.

2.4.0 261129 : Spatterlight: Magnetic Windows maps, item icons and
               room pictures; the native dictionary of 68000 games.
```
