# Magnetic

Spatterlight's copy of Magnetic, the Magnetic Scrolls interpreter by
Niclas Karlsson, David Kinder, Stefan Meier and Paul David Doherty, by way
of Gargoyle.

What is built (by the Xcode project, and by `test/Makefile` for the
headless tests):

- `Generic/emu.c`: the upstream interpreter of the games' own code.
  `emu_items.c` (the item windows and requests to the game), `emu_undo.c`
  (undo) and `emu_native.c` (games in 68000 machine code, run by `m68k.c`)
  share its state through `emu_internal.h`.
- `Generic/loaders.c` and `loader_*.c`, with `amiga_disk.c`, `st_disk.c`,
  `mac_disk.c` and `amiga_music.c`: the original releases, read from their
  disk images and files and turned into the files `emu.c` runs.
- `Glk/glk.c`: the Glk front end, with `glk_graphics.c` (pictures),
  `glk_compass.c`, `glk_items.c`, `glk_map.c`, `glk_hints.c` and
  `glk_commands.c` (the `glk ...` commands), which share its state through
  `glk_internal.h`.

Left as upstream has them, and built by nothing here: `Generic/main.c` (the
command-line front end), `myth.c`, `passwd.c`, the converters
`gfxlink.c`, `gfxlink2.c`, `hintlink.c`, `sndlink.c` and `xtract*.c`,
`MakeDist.bat`, and `Glk/Makefile.glk` with `Glk/glk_readme.txt`. The
Makefile has the current list of sources, but `glk.c` now builds only with
`GARGLK` defined, as in Spatterlight and Gargoyle.

`test/` has the headless test suite: `make -C test check`, or
`test/run_tests.sh`. `TODO.md` is the history of the work on the loaders.
