# Builds unquill_cli, the headless UnQuill that run_tests.sh drives: the
# interpreter on the stdio Glk in ../cli_glk.c, with the Spatterlight code
# paths compiled in (SPATTERLIGHT), so that the goldens cover the pictures
# and glyphs as hashes.
#
#   make            build unquill_cli
#   make check      make warnings, build unquill_cli, then run_tests.sh and
#                   run_pictures.sh
#                   (games from $UNQUILL_GAMES, colon-separated, or
#                   games/, which is not in git)
#   make collect FROM=folder
#                   copy the pinned games found under folder into games/
#                   (those of manifest.tsv and of pictures.tsv)
#   make update     run_tests.sh --update: rewrite the goldens
#   make pictures   build unquill_cli, then run_pictures.sh: every location
#                   picture of the games in pictures.tsv against goldens
#                   drawn by the games' own code on MAME (in pictures/,
#                   not in git: made on MAME when missing)
#   make pictures-update
#                   run_pictures.sh --update: redraw the picture goldens
#                   on MAME (see mame/mame_pictures.sh)
#   make warnings   compile every source of the interpreter with -Wall
#                   -Wextra -Werror, with and without SPATTERLIGHT, no linking
#   make clean
#
# A new source file of the interpreter goes in SRC here, and in the Xcode
# project.

CC     ?= cc
CXX    ?= c++
CFLAGS ?= -O2 -g
CXXFLAGS ?= -O2 -std=c++17 -w

TERPS := ../..
INC := -I.. -I$(TERPS)/../glkimp -I$(TERPS)/decompressz80 -I$(TERPS)/unp64 \
	-I$(TERPS)/common_utils -I$(TERPS)/common_zxscreen
CPPFLAGS += $(INC) -DSPATTERLIGHT -MMD -MP

SRC := ../unquill.c ../load.c ../screen.c ../font.c ../glyphs.c ../output.c \
	../input.c ../playgame.c ../condact.c ../text.c ../globals.c ../illustrator.c \
	../vises.c
LIBSRC := $(wildcard $(TERPS)/decompressz80/*.c) \
	$(TERPS)/common_zxscreen/zx_title.c $(TERPS)/common_utils/randomness.c \
	$(TERPS)/c64diskimage/c64diskimage.c
CXXSRC := $(wildcard $(TERPS)/unp64/*.cpp) $(wildcard $(TERPS)/unp64/scanners/*.cpp)

OBJDIR := obj
OBJ := $(patsubst %.c,$(OBJDIR)/%.o,$(notdir $(SRC) $(LIBSRC) ../cli_glk.c)) \
	$(patsubst %.cpp,$(OBJDIR)/%.o,$(notdir $(CXXSRC)))

vpath %.c .. $(TERPS)/decompressz80 $(TERPS)/common_zxscreen $(TERPS)/common_utils \
	$(TERPS)/c64diskimage
vpath %.cpp $(TERPS)/unp64 $(TERPS)/unp64/scanners

unquill_cli: $(OBJ)
	$(CXX) -o $@ $(OBJ)

$(OBJDIR)/%.o: %.c | $(OBJDIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: %.cpp | $(OBJDIR)
	$(CXX) -I$(TERPS)/unp64 $(CXXFLAGS) -c -o $@ $<

$(OBJDIR):
	mkdir -p $@

WFLAGS := -Wall -Wextra -Werror
warnings:
	@for f in $(SRC) ../cli_glk.c; do \
		$(CC) $(INC) $(WFLAGS) -fsyntax-only $$f || exit 1; \
		$(CC) $(INC) -DSPATTERLIGHT $(WFLAGS) -fsyntax-only $$f || exit 1; \
	done

check: warnings unquill_cli
	./run_tests.sh; t=$$?; ./run_pictures.sh && exit $$t

update: unquill_cli
	./run_tests.sh --update

collect:
	./run_tests.sh --collect $(FROM)
	./run_pictures.sh --collect $(FROM)

pictures: unquill_cli
	./run_pictures.sh

pictures-update: unquill_cli
	./run_pictures.sh --update

clean:
	rm -rf $(OBJDIR) unquill_cli

.PHONY: check update warnings collect clean pictures pictures-update

-include $(OBJ:.o=.d)
