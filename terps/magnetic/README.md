# Magnetic

Spatterlight's copy of Magnetic, the Magnetic Scrolls interpreter by
Niclas Karlsson, David Kinder, Stefan Meier and Paul David Doherty, by way
of Gargoyle.

What is built (by the Xcode project, and by `test/Makefile` for the
headless tests):

- `emu/emu.c`: the interpreter of the games' own code (memory,
  registers, the instructions). `emu_text.c` (decoding and writing the
  game's text), `emu_parser.c` (the game's calls to the interpreter:
  input, the dictionary, Magnetic Windows command packets),
  `emu_load.c` (loading a game), `emu_stream.c` (the files or memory it
  is read from), `emu_media.c` (pictures, animations and
  music), `emu_hints.c` (hints), `emu_items.c` (the item windows and
  requests to the game), `emu_undo.c` (undo), `emu_native.c` (games in
  68000 machine code, run by `m68k.c`) and `emu_native_amiga.c` (the
  machine's side of the Amiga and ST releases before Magnetic Windows)
  share its state through
  `emu_internal.h`. `defs.h` is the interpreter's interface to the front
  end, and `ms_bytes.h` reads and writes the `.mag` header.
- `loaders/loaders.c` and `loader_*.c`, with `records.c`, `unpack_68k.c`,
  `amiga_title.c`, `disk_68k.c`, `amiga_disk.c`, `st_disk.c`,
  `mac_disk.c`, `apple2_disk.c` and `amiga_music.c`: the original releases, read from their disk images and
  files and turned into the files `emu.c` runs.
- `Glk/glk.c`: the Glk front end, with `glk_output.c` (the game's text),
  `glk_input.c` (commands, typed or clicked), `glk_graphics.c`
  (pictures), `glk_gamma.c` (their colours),
  `glk_title.c` (title pictures), `glk_status.c` (the status line),
  `glk_compass.c`, `glk_items.c`, `glk_map.c`, `glk_hints.c`,
  `glk_music.c`, `glk_files.c` (saving, restoring and the game's file
  names), `glk_gameid.c` (game identification) and `glk_commands.c` (the
  `glk ...` commands), which share its state through `glk_internal.h`.

The original releases the loaders read (`loaders/loaders.h` declares
them; each loader's header says more):

- Magnetic Windows, MS-DOS: Wonderland and the Magnetic Scrolls
  Collection Volume 1 (Corruption, Fish!, Guild of Thieves). These are a
  set of resource files ONE, TWO.RSC, THREE.RSC ... (Wonderland) or
  CONE.RSC, CTWO.RSC ... with a one-letter game prefix (Collection).
  (loader_mw.c, with loader_mw_rset.c for the set of files and
  loader_mw_media.c for the pictures, hints, map and sounds)
- Magnetic Windows, Amiga and Atari ST: Wonderland and the Magnetic
  Scrolls Collection Volume 1, as images of their four disks (.adf for
  the Amiga, .st or .msa for the ST), which must be in the same folder.
  The game is a program for the 68000 and becomes a version 5 .mag file,
  which emu_native.c runs with the processor in m68k.c.
  (loader_mw_native.c)
- The earlier MS-DOS releases: The Pawn, The Guild of Thieves, Jinxter,
  Corruption, Fish! and Myth. These are numbered files PAWN1, PAWN2 ...
  (GUILD, JINX, CORR, FILE) and the pictures in DISK1.PIX and DISK2.PIX.
  (loader_msdos.c)
- The Commodore 64 releases of the same six games, as .d64 disk images.
  All but Myth are on two disk sides, whose images must be in the same
  folder. (loader_c64.c)
- The Amstrad CPC releases, as .dsk disk images of the two disk sides:
  The Pawn, The Guild of Thieves and Jinxter; Corruption and Fish! are
  untested. The Spectrum +3 releases, one .dsk each and text only: The
  Pawn, The Guild of Thieves, Jinxter, Corruption, Fish! and Myth.
  (loader_cpc.c)
- The Atari 8-bit releases, as .atr disk images of the two disk sides:
  The Pawn, The Guild of Thieves and Jinxter. (loader_atari8.c)
- The Apple II releases, as .woz or .nib disk images: The Pawn and The
  Guild of Thieves, from their first disk side, and Jinxter, from two
  sides, all without pictures; and Corruption, from two sides, with its
  double high resolution pictures if the third side is there as well.
  (loader_apple2.c, with apple2_disk.c for the disk images)
- The Acorn Archimedes releases, as .adf disk images: Corruption and
  Fish!; The Pawn, The Guild of Thieves and Jinxter are untested.
  (loader_archimedes.c)
- Corruption for the Amiga (.adf), the Atari ST (.ipf or .stx) and the
  Macintosh, Fish! for the Amiga (.adf) and the Atari ST (.stx), The
  Guild of Thieves for the Amiga (.adf) and the Atari ST (.stx), The
  Pawn for the Amiga (.adf), the Atari ST (.st or .stx) and the
  Macintosh, Myth for the Amiga (.adf), and Jinxter as it was before
  Magnetic Windows for the Amiga (.adf), the Atari ST (.st, .msa or .stx) and
  the Macintosh (a disk image, .dsk, .img or .image, or the game's .ovr
  file with its .pic file beside it). These carry no story for an
  interpreter: the game is 68000 code in one program with the machine's
  side of it, and that program is what runs. (loader_68k.c,
  with disk_68k.c for finding the files on the disks)

Left as upstream has them, and built by nothing here: `upstream/`
(the command-line front end `main.c`, `myth.c`, `passwd.c`, and the
converters `gfxlink.c`, `gfxlink2.c`, `hintlink.c`, `sndlink.c` and
`xtract*.c`, which expect `emu/` on the include path), `MakeDist.bat`
and the Glk port's old notes, `glk_readme.txt`. Two of upstream's documents
there are still of use: `tech.txt` describes the `.mag`, `.gfx` and `.hnt`
formats that the loaders build, and `games.txt` lists the releases with
their undo values and patches (`Glk/glk_gameid.c` is built from it).
`glk.c` builds only with `GARGLK` defined, as in Spatterlight and Gargoyle.

Headers, as of the hygiene pass of November 2026 (`make -C test
check-headers` checks the first rule):

- Every header compiles on its own and can be included twice.
- `emu_internal.h`, `loader_internal.h` and `glk_internal.h` are shared
  only by their own group of files (and `test/magtest.c`). They declare
  what one file of the group defines and another uses, under the name of
  the file that defines it; a name only one file uses is static there.
  A file that includes `emu_internal.h` or `glk_internal.h` doesn't
  repeat the headers it includes, nor does one that includes
  `loader_mw.h` include `loader_internal.h`.
- A file declares nothing of another's with `extern` or a prototype of its
  own: `defs.h` declares `spatterlight_rseed()`, which the Glk front end
  gives the emulator, and `glk_internal.h` takes Spatterlight's `gli_*`
  names from `glkimp.h`.
- Left as they are: the three visitor typedefs of `amiga_disk.h`,
  `st_disk.h` and `loader_internal.h`, which are the same type, so that
  the disk readers stay free of the loaders; and the parts of the
  interface in `defs.h` that nothing here calls (`ms_count()`,
  `ms_status()`, `ms_is_running()`).

What to do about things that are wrong:

- Damaged data fails the load, or gives nothing: no picture, no animation,
  no hints, no exits. Sizes, offsets and links read from a file, or from
  the game's memory, are checked before they are used.
- A state the interpreter can't be in with a sound game is `ms_fatal()`.
- Neither is silent: what is dropped leaves a line in the log (the `LOG`
  macros of `emu_internal.h`) or a message to the player.

`test/` has the headless test suite: `make -C test check`, or
`test/run_tests.sh`, with the walkthroughs it plays in `test/scripts/`
and the undo scripts in `test/undo/`. Before the games, `check` compiles every source with
`-Werror`, the Glk front end as for Spatterlight and as for Gargoyle, and
checks that the Xcode project and `test/Makefile` list every source
(`make -C test check-sources` on its own); `make -C test appcheck`
compares what the Glk front end sends to the app before and after a
commit. `make -C test damage`, a part of `check`, gives damaged copies of
a few games to `magtest` built with the address and undefined behaviour
sanitizers. `HISTORY.md` is the history of the work on the loaders.
