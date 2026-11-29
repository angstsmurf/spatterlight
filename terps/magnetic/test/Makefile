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
#   make clean
#
# A new source file of the interpreter goes in SRC here (and in the
# Xcode project); run_tests.sh picks it up from this file.

CC     ?= cc
CFLAGS ?= -O2 -w
CPPFLAGS += -I../Generic -MMD -MP

GEN := ../Generic
SRC := $(GEN)/emu.c $(GEN)/emu_items.c $(GEN)/emu_undo.c $(GEN)/emu_native.c \
	$(GEN)/m68k.c $(GEN)/amiga_disk.c $(GEN)/amiga_music.c \
	$(GEN)/st_disk.c $(GEN)/mac_disk.c $(GEN)/loaders.c \
	$(GEN)/loader_mw.c $(GEN)/loader_amiga.c $(GEN)/loader_msdos.c \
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

clean:
	rm -rf $(OBJDIR) mt m68ktest m68ktest.d

.PHONY: check warnings clean

-include $(OBJ:.o=.d)
