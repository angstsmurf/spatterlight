# Upstream files nothing builds

Robert Masenten's AGiliTy 1.1.2 front ends and makefiles for other systems,
kept as they came so a sync with the original or with Gargoyle can see them.
Nothing in Spatterlight builds or tests them:

- `os_dos.c`, `os_dos16.c`, `os_curses.c`, `os_termcap.c`, `os_linux.c`,
  `os_none.c`: the non-Glk front ends;
- `Makefile.dos`, `Makefile.linux`, `Makefile.plain`, `Makefile.glk`: their
  makefiles, written for the sources one folder up.  They predate
  `classicsave.c`, `klaus.c` and `klausend.c` and no longer link;
- `readme.dos`, `readme.linux`, `linux_pict`, `agility.hdr` (an IFP plugin
  header).

The interpreter is built by Xcode (the `agility` target) and, for the
walkthrough suite, by `../test/Makefile`; the command-line tools by
`../Makefile.tools`.
