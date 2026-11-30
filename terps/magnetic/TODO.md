# Magnetic: code structure TODO

Findings of a structure survey on 2026-11-30 (branch `magnetic`, at
dd8f7d2fb), and what has been done about them since. None of these change
behaviour. `make -C test check` covers the interpreter and the loaders;
`make -C test check-sources` checks that the Xcode project and
`test/Makefile` list every source. The Glk front end has no headless
test, so changes there need a run in the app.

## Done

- **Interpreter.** `emu.c` is split into `emu_load.c` (loading),
  `emu_media.c` (pictures, animations, music) and `emu_hints.c`. The
  `.mag` header has one description, `struct ms_mag_header` with
  `ms_read_mag_header` and `ms_put_mag_header` in `ms_bytes.h`, used by
  `ms_init_streams`, the loaders and `gms_gameid_identify_header`.
  `ms_rungame` calls one function per opcode group (`ops_00_0f` to
  `ops_f0_ff`), and `do_line_a` has its line reading and its four
  searches (A0E1, A0F9 to A0FC) as functions. Keeping close to upstream
  no longer matters, so: the `#ifdef LOGEMU` blocks around single log
  calls are `LOG((...))`; `SAVEMEM`, `NO_ANIMATION` and the Borland
  MS-DOS code are gone; and what `emu.c` shares is in three structs,
  `emu_cpu`, `emu_game` and `emu_room` (`emu_internal.h`); what only
  `emu.c` uses is `static`.
- **Loaders.** `loader_c64.c`, `loader_cpc.c`, `loader_apple2.c` and
  `loader_atari8.c` find their disks with `ldr_find_disks` and read them
  with `ldr_read_file` (`loader_util.c`). `loader_mw.c` is split into
  itself and `loader_mw_native.c`, with `loader_mw.h`; `loader_amiga.c`
  into `loader_68k.c`, `loader_68k_games.c`, `unpack_68k.c` and
  `amiga_title.c`; `loaders.c` into itself, `loader_util.c`,
  `loader_mapi.c` and `tables.c`. The small duplicates are in
  `ms_bytes.h`. `struct ms_loaded_game` carries `struct ms_title_screen`
  and `struct ms_title_tune`. The list of supported releases is in the
  README and the map and hotspot formats are in `tables.c`.
- **Glk.** `glk.c` is split into itself, `glk_gameid.c`, `glk_status.c`,
  `glk_music.c`, `glk_files.c` and `glk_title.c`. The code no build
  reaches is gone, with `Makefile.glk` and `magnetic.hdr`. `gms_main` is
  `gms_open_main_window`, `gms_load_game` (with `gms_find_game` and
  `gms_startup_error`), `gms_print_banner`, `gms_show_titles` and
  `gms_shutdown`. `gms_graphics_timeout` keeps its state in the struct
  `gms_paint`, with its phases in `gms_graphics_prepare_picture`,
  `gms_graphics_start_paint` and `gms_graphics_next_frame`.
  `gms_read_line` takes clicks from a table of sources. The on/off
  commands `abbreviations`, `graphics`, `compass`, `items`, `map`,
  `animations`, `prompts` and `commands` are a table of toggles run by
  `gms_toggle`; `graphics` reports its state itself
  (`gms_graphics_report`). Each entry of `GMS_COMMAND_TABLE` carries its
  help text, with the standout parts in braces (`gms_marked_string`), and
  whether `glk summary` asks it for its setting.
- **Layout.** `Generic/` is split into `emu/` (the interpreter, the
  68000 and `defs.h`) and `loaders/` (the loaders and the disk image
  readers). The upstream tools nothing builds are in `upstream/`. The
  loaders' history is `HISTORY.md`. The Gargoyle fork's CMake needs the
  new folders and source list when Magnetic is next synced to it.

## Not done

- **`loader_mw.c` finds its files its own way.** It collects a numbered
  resource set (`xxxONE.RSC`, `xxxTWO.RSC`, ...) by its prefix, where
  `ldr_find_disks` pairs disk images by extension and by names that
  differ in one letter. Sharing would mean bending one to fit the other.

Nothing is left from the survey.
