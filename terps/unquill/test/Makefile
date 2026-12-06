# Builds unquill_cli, the headless UnQuill that run_tests.sh drives: the
# interpreter on the stdio Glk in ../cli_glk.c, with the Spatterlight code
# paths compiled in (SPATTERLIGHT), so that the goldens cover the pictures
# and glyphs as hashes.
#
#   make            build build/unquill_cli (the target is unquill_cli)
#   make check      make warnings, build unquill_cli, then run_tests.sh and
#                   run_pictures.sh
#                   (games from $UNQUILL_GAMES, colon-separated, or
#                   games/, which is not in git)
#   make walk       build unquill_cli, then run_walkthroughs.sh: every game
#                   must reach its end, with the transcript pinned in
#                   walkthroughs.sums
#   make walk-update
#                   run_walkthroughs.sh --update: pin the transcripts as
#                   they come out now (read build/out/walk.diff first)
#   make findcheck  build unquill_cli, then findcheck.sh: what the loaders
#                   make of every game file under games/ and
#                   games-nonquill/ (machine, memory hash, header, runner
#                   traits, table dump hash, per part) against
#                   findcheck.txt
#   make findcheck-update
#                   findcheck.sh --update: rewrite findcheck.txt
#   make test       check, then walk, then findcheck
#   make collect FROM=folder
#                   copy the pinned games found under folder into games/
#                   (those of manifest.tsv and of pictures.tsv)
#   make update     run_tests.sh --update: rewrite the transcript goldens
#                   (goldens/NAME.txt); read their git diff before committing
#   make pictures   build unquill_cli, then run_pictures.sh: every location
#                   picture of the games in pictures.tsv against goldens
#                   drawn by the games' own code on MAME (in pictures/,
#                   not in git: made on MAME when missing)
#   make pictures-update
#                   run_pictures.sh --update: redraw the picture goldens
#                   on MAME (see mame/mame_pictures.sh)
#   make warnings   compile every source of the interpreter with -Wall
#                   -Wextra -Werror, with and without SPATTERLIGHT, no linking
#   make clean      remove build/: the objects, the program and the last
#                   runs' transcripts and pictures (build/out)
#
# check, walk and test compile and play JOBS at a time (by default one per
# processor).
#
# A new source file of the interpreter goes in SRC here, and in the Xcode
# project.

CC     ?= cc
JOBS   ?= $(shell getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)
CFLAGS ?= -O2 -g

TERPS := ../..
INC := -I.. -I$(TERPS)/../glkimp -I$(TERPS)/decompressz80 -I$(TERPS)/unp64 \
	-I$(TERPS)/common_utils -I$(TERPS)/common_zxscreen
CPPFLAGS += $(INC) -DSPATTERLIGHT -MMD -MP

SRC := ../unquill.c ../load.c ../load_tape.c ../load_disk.c ../load_c64.c \
	../loadscreen.c ../zxfind.c ../c64find.c ../cpcfind.c ../screen.c ../font.c ../glyphs.c ../output.c ../probe.c ../words.c ../layout.c \
	../input.c ../playgame.c ../condact.c ../text.c ../globals.c ../illustrator.c \
	../vises.c ../gamefix.c ../parts.c ../wedge.c ../dump.c ../runner.c
LIBSRC := $(wildcard $(TERPS)/decompressz80/*.c) \
	$(TERPS)/common_zxscreen/zx_title.c $(TERPS)/common_utils/randomness.c \
	$(TERPS)/common_utils/dsk_image.c \
	$(TERPS)/c64diskimage/c64diskimage.c \
	$(wildcard $(TERPS)/unp64/*.c) $(wildcard $(TERPS)/unp64/scanners/*.c)

# Everything made here goes under build/: the objects in build/obj, the
# program, and (from the run_*.sh scripts) the transcripts and pictures of
# the last runs in build/out.
BUILD := build
OBJDIR := $(BUILD)/obj
BIN := $(BUILD)/unquill_cli
OBJ := $(patsubst %.c,$(OBJDIR)/%.o,$(notdir $(SRC) $(LIBSRC) ../cli_glk.c))

vpath %.c .. $(TERPS)/decompressz80 $(TERPS)/common_zxscreen $(TERPS)/common_utils \
	$(TERPS)/c64diskimage $(TERPS)/unp64 $(TERPS)/unp64/scanners

unquill_cli: $(BIN)

$(BIN): $(OBJ)
	$(CC) -o $@ $(OBJ)

$(OBJDIR)/%.o: %.c | $(OBJDIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR):
	mkdir -p $@

WFLAGS := -Wall -Wextra -Werror
warnings:
	@for f in $(SRC) ../cli_glk.c; do \
		$(CC) $(INC) $(WFLAGS) -fsyntax-only $$f || exit 1; \
		$(CC) $(INC) -DSPATTERLIGHT $(WFLAGS) -fsyntax-only $$f || exit 1; \
	done

check:
	@$(MAKE) --no-print-directory -j$(JOBS) warnings unquill_cli
	./run_tests.sh; t=$$?; JOBS=$(JOBS) ./run_pictures.sh && exit $$t

update: unquill_cli
	./run_tests.sh --update

collect:
	./run_tests.sh --collect $(FROM)
	./run_pictures.sh --collect $(FROM)

pictures: unquill_cli
	./run_pictures.sh

pictures-update: unquill_cli
	./run_pictures.sh --update

# The walkthroughs (walkthroughs.tsv): each game played to its end.
walk:
	@$(MAKE) --no-print-directory -j$(JOBS) unquill_cli
	JOBS=$(JOBS) ./run_walkthroughs.sh

walk-update:
	@$(MAKE) --no-print-directory -j$(JOBS) unquill_cli
	JOBS=$(JOBS) ./run_walkthroughs.sh --update

# What the loaders make of each game file (findcheck.txt).
findcheck:
	@$(MAKE) --no-print-directory -j$(JOBS) unquill_cli
	JOBS=$(JOBS) ./findcheck.sh

findcheck-update:
	@$(MAKE) --no-print-directory -j$(JOBS) unquill_cli
	JOBS=$(JOBS) ./findcheck.sh --update

# The row classifier (layout.c) on the screens the walkthroughs laid out
# (layout/screens.txt, gathered by layout-collect): the kind of each row
# against layout/spans.txt.
LAYOUTCHECK := $(BUILD)/layoutcheck
$(LAYOUTCHECK): layoutcheck.c ../layout.c ../display.h ../unquill.h | $(OBJDIR)
	$(CC) $(INC) $(CFLAGS) $(WFLAGS) -o $@ layoutcheck.c ../layout.c

layoutcheck: $(LAYOUTCHECK)
	@$(LAYOUTCHECK) < layout/screens.txt > $(BUILD)/spans.txt
	@if cmp -s $(BUILD)/spans.txt layout/spans.txt; then \
		echo "layoutcheck: $$(grep -c '^== ' layout/spans.txt) screens same"; \
	else \
		diff layout/spans.txt $(BUILD)/spans.txt | head -40; \
		echo "layoutcheck: spans differ (diff layout/spans.txt $(BUILD)/spans.txt)"; \
		exit 1; \
	fi

layoutcheck-update: $(LAYOUTCHECK)
	$(LAYOUTCHECK) < layout/screens.txt > layout/spans.txt

layout-collect: $(LAYOUTCHECK)
	@$(MAKE) --no-print-directory -j$(JOBS) unquill_cli
	rm -rf $(BUILD)/out/layout && mkdir -p $(BUILD)/out/layout
	WALK_LAYOUTLOG=$(abspath $(BUILD)/out/layout) JOBS=$(JOBS) ./run_walkthroughs.sh
	./layoutcollect.py $(BUILD)/out/layout $(LAYOUTCHECK) > layout/screens.txt

test:
	@$(MAKE) --no-print-directory check
	@$(MAKE) --no-print-directory walk
	@$(MAKE) --no-print-directory findcheck
	@$(MAKE) --no-print-directory layoutcheck

clean:
	rm -rf $(BUILD)

.PHONY: unquill_cli check update warnings collect clean pictures pictures-update walk walk-update findcheck findcheck-update layoutcheck layoutcheck-update layout-collect test

-include $(OBJ:.o=.d)
