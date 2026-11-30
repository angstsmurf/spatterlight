# Builds magtest (mt), the headless Magnetic Scrolls runner that
# run_tests.sh drives, and m68ktest.
#
#   make            build mt
#   make m68ktest   build the 68000 core's test against the SingleStepTests
#                   vectors (see m68ktest.c)
#   make check      build mt, then run_tests.sh (fixtures from
#                   $MAGNETIC_FIXTURES or ~/Downloads)
#   make warnings   compile every source with -Wall -Wextra -Wshadow, no
#                   linking (the -Wpointer-sign noise in emu.c is left out)
#   make check-sources  check that SRC here and the magnetic target of the
#                   Xcode project list the files in Generic/ and Glk/
#   make clean
#
# A new source file of the interpreter goes in SRC here (and in the
# Xcode project, as a new header does); run_tests.sh picks it up from this
# file, and make check-sources says what was missed.

CC     ?= cc
CFLAGS ?= -O2 -w
CPPFLAGS += -I../Generic -MMD -MP

GEN := ../Generic
SRC := $(GEN)/emu.c $(GEN)/emu_load.c $(GEN)/emu_media.c $(GEN)/emu_hints.c \
	$(GEN)/emu_items.c $(GEN)/emu_undo.c $(GEN)/emu_native.c \
	$(GEN)/m68k.c $(GEN)/amiga_disk.c $(GEN)/amiga_music.c \
	$(GEN)/st_disk.c $(GEN)/mac_disk.c $(GEN)/loaders.c $(GEN)/tables.c \
	$(GEN)/loader_util.c $(GEN)/loader_mapi.c \
	$(GEN)/loader_mw.c $(GEN)/loader_mw_native.c \
	$(GEN)/loader_68k.c $(GEN)/loader_68k_games.c $(GEN)/unpack_68k.c \
	$(GEN)/amiga_title.c $(GEN)/loader_msdos.c \
	$(GEN)/loader_c64.c $(GEN)/loader_cpc.c $(GEN)/loader_atari8.c \
	$(GEN)/loader_apple2.c $(GEN)/loader_archimedes.c

OBJDIR := obj
OBJ := $(patsubst $(GEN)/%.c,$(OBJDIR)/%.o,$(SRC)) $(OBJDIR)/magtest.o

mt: $(OBJ)
	$(CC) $(CFLAGS) -o $@ $(OBJ)

$(OBJDIR)/%.o: $(GEN)/%.c | $(OBJDIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/magtest.o: magtest.c | $(OBJDIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

m68ktest: m68ktest.c $(OBJDIR)/m68k.o
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ m68ktest.c $(OBJDIR)/m68k.o

$(OBJDIR):
	mkdir -p $@

check: mt
	./run_tests.sh

WFLAGS := -Wall -Wextra -Wshadow -Wno-pointer-sign -Wno-sign-compare
warnings:
	@for f in $(SRC) magtest.c; do $(CC) -I$(GEN) $(WFLAGS) -fsyntax-only $$f; done

check-sources:
	@python3 ./check_sources.py

clean:
	rm -rf $(OBJDIR) mt m68ktest m68ktest.d

.PHONY: check check-sources warnings clean

-include $(OBJ:.o=.d)
