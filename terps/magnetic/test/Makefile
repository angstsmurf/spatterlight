# Builds magtest (mt), the headless Magnetic Scrolls runner that
# run_tests.sh drives, and m68ktest.
#
#   make            build mt
#   make m68ktest   build the 68000 core's test against the SingleStepTests
#                   vectors (see m68ktest.c)
#   make check      make warnings, check-headers and check-sources, build
#                   mt, then run_tests.sh (fixtures from $MAGNETIC_FIXTURES
#                   or ~/Downloads)
#   make warnings   compile every source, the Glk ones too, with -Wall
#                   -Wextra -Wshadow -Werror, no linking (but not
#                   -Wsign-compare); the Glk ones with glkimp's headers,
#                   three times: with the defines of the Xcode target, as
#                   for Gargoyle, and as for a Gargoyle with
#                   garglk_add_resource_from_memory() (declared by
#                   garglk_memory.h here)
#   make check-headers  compile every header on its own, included twice,
#                   with the flags of make warnings
#   make check-sources  check that SRC here and the magnetic target of the
#                   Xcode project list the files in emu/, loaders/ and Glk/
#   make clean
#
# A new source file of the interpreter goes in SRC here (and in the
# Xcode project, as a new header does); run_tests.sh picks it up from this
# file, and make check-sources says what was missed.

CC     ?= cc
CFLAGS ?= -O2 -w
CPPFLAGS += -I../emu -I../loaders -MMD -MP

EMU := ../emu
LDR := ../loaders
COMMON := ../../common_utils
SRC := $(EMU)/emu.c $(EMU)/emu_load.c $(EMU)/emu_media.c $(EMU)/emu_hints.c \
	$(EMU)/emu_items.c $(EMU)/emu_undo.c $(EMU)/emu_native.c $(EMU)/emu_native_amiga.c $(EMU)/m68k.c \
	$(EMU)/emu_text.c $(EMU)/emu_parser.c $(EMU)/emu_stream.c \
	$(LDR)/amiga_disk.c $(LDR)/amiga_music.c \
	$(LDR)/st_disk.c $(LDR)/mac_disk.c $(LDR)/loaders.c $(LDR)/records.c \
	$(LDR)/loader_util.c $(LDR)/loader_mapi.c \
	$(LDR)/loader_mw.c $(LDR)/loader_mw_native.c \
	$(LDR)/loader_mw_rset.c $(LDR)/loader_mw_media.c \
	$(LDR)/loader_68k.c $(LDR)/disk_68k.c $(LDR)/loader_68k_games.c $(LDR)/unpack_68k.c \
	$(LDR)/amiga_title.c $(LDR)/loader_msdos.c \
	$(LDR)/loader_c64.c $(LDR)/loader_cpc.c $(LDR)/loader_atari8.c \
	$(LDR)/loader_apple2.c $(LDR)/apple2_disk.c $(LDR)/loader_archimedes.c \
	$(COMMON)/dsk_image.c

OBJDIR := obj
MT := mt
OBJ := $(patsubst %.c,$(OBJDIR)/%.o,$(notdir $(SRC))) $(OBJDIR)/magtest.o

$(MT): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $(OBJ)

$(OBJDIR)/%.o: $(EMU)/%.c | $(OBJDIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: $(LDR)/%.c | $(OBJDIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/dsk_image.o: $(COMMON)/dsk_image.c | $(OBJDIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/magtest.o: magtest.c | $(OBJDIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

m68ktest: m68ktest.c $(OBJDIR)/m68k.o
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ m68ktest.c $(OBJDIR)/m68k.o

$(OBJDIR):
	mkdir -p $@

check: warnings check-headers check-sources mt damage
	./run_tests.sh

# magtest with the sanitizers, for the damaged files of damage_test.py.
# The alignment and shift checks are off: the 68000 code relies on both.
ASANFLAGS := -g -O1 -w -fsanitize=address,undefined -fno-sanitize=alignment,shift
ifneq ($(MT),mt-asan)
mt-asan: FORCE
	@$(MAKE) -s -j4 mt-asan OBJDIR=obj-asan MT=mt-asan CFLAGS="$(ASANFLAGS)"
endif
FORCE:

damage: mt-asan
	./damage_test.sh mt-asan

WFLAGS := -Wall -Wextra -Wshadow -Wno-sign-compare -Werror
GARGLKFLAGS := -I../Glk -I../../../glkimp -DGARGLK
GLKFLAGS := $(GARGLKFLAGS) -DSPATTERLIGHT
GARGLKMEMFLAGS := $(GARGLKFLAGS) -DGLK_MODULE_GARGLK_MEMORY_RESOURCES \
	-include glk.h -include garglk_memory.h
warnings:
	@for f in $(SRC) magtest.c; do \
		$(CC) -I$(EMU) -I$(LDR) $(WFLAGS) -fsyntax-only $$f || exit 1; done
	@for flags in "$(GLKFLAGS)" "$(GARGLKFLAGS)" "$(GARGLKMEMFLAGS)"; do \
		for f in ../Glk/*.c; do \
			$(CC) -I$(EMU) -I$(LDR) $$flags $(WFLAGS) -fsyntax-only $$f || \
			{ echo "warnings: $$f with $$flags"; exit 1; }; done; done

check-headers:
	@for h in $(EMU)/*.h $(LDR)/*.h ../Glk/*.h; do \
		printf '#include "%s"\n#include "%s"\n' $$h $$h | \
		$(CC) -I$(EMU) -I$(LDR) $(GLKFLAGS) $(WFLAGS) -fsyntax-only \
			-x c - || { echo "check-headers: $$h"; exit 1; }; done

check-sources:
	@python3 ./check_sources.py

# The app check of a commit (default HEAD) against its parent; see appcheck.sh.
appcheck:
	./appcheck.sh $(COMMITS)

clean:
	rm -rf $(OBJDIR) obj-asan mt mt-asan mt-asan.dSYM m68ktest m68ktest.d

.PHONY: FORCE check damage check-headers check-sources appcheck warnings clean

-include $(OBJ:.o=.d)
