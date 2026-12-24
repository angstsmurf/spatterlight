# AGiliTy regression suite.
#
#   make                build build/agil_glk (the shipping Glk port on CheapGlk)
#   make walkthroughs   replay every winning walkthrough and diff the transcripts
#   make check          the walkthroughs, then toolscheck (both need the corpus;
#                       see GAMES.md)
#   make toolscheck     run agtout, agt_ifid and agt2agx (../Makefile.tools) on
#                       a few games and compare MD5 sums with goldens/tools.md5
#   make toolsbless     re-record goldens/tools.md5
#   make bless          re-record every golden transcript
#   make asan           AddressSanitizer builds, then every walkthrough and
#                       the tools check
#   make gamescheck     verify games/ against games.manifest.tsv
#   make gamesfetch     download the corpus from the IF Archive
#   make gamescompile   build the source-only games with the DOS AGT compiler
#
# The interpreter is built from the same sources and with the same defines as
# the Xcode "agility" target (GLK, __unix, GARGLK, SPATTERLIGHT; the last is
# what selects the port's pictures and music), plus
# harness/os_glk_headless.c, which supplies what CheapGlk lacks, filters
# agt_input for #classicsave/#classicrestore, and switches on determinism (erkyrath_random seeded 1234) and
# script-key handling.

CC      ?= clang
AGT      = ..
CHEAP    = ../../cheapglk
COMMON   = ../../common_utils
B        = build

DEFS     = -DGLK -D__unix -DGARGLK -DSPATTERLIGHT
INCS     = -I$(AGT) -I$(CHEAP) -I$(COMMON)
CFLAGS  ?= -O2
include $(AGT)/warnings.mk

ENGINE   = agtread gamedata dict verbs objattr util agxfile auxfile titlefile filename \
           parser exec message runverb \
           metacommand savegame debugcmd agil token disassemble object interface \
           classicsave klaus klausend language dutch random globals globals_interp
GLKPORT  = os_glk os_glk_util os_glk_charset os_glk_status os_glk_style \
           os_glk_buffer os_glk_paragraph os_glk_hints os_glk_hyphen \
           os_glk_specials os_glk_display os_glk_delay os_glk_title os_glk_box \
           os_glk_commands os_glk_input os_glk_event os_glk_files os_glk_pictures \
           os_glk_music os_glk_resources
HEADERS  = $(wildcard $(AGT)/*.h)

OBJS      = $(ENGINE:%=$(B)/%.o) $(GLKPORT:%=$(B)/%.o) $(B)/os_glk_headless.o $(B)/randomness.o
ASAN_OBJS = $(OBJS:$(B)/%=$(B)/asan/%)
ASANFLAGS = -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer

all: $(B)/agil_glk

$(B)/agil_glk: $(OBJS) $(CHEAP)/libcheapglk.a
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(CHEAP)/libcheapglk.a

$(B)/asan/agil_glk: $(ASAN_OBJS) $(CHEAP)/libcheapglk.a
	$(CC) $(ASANFLAGS) -o $@ $(ASAN_OBJS) $(CHEAP)/libcheapglk.a

# One compile rule for each build; the ASan objects differ only in flags.
# randomness.c is common code and gets none of the AGiliTy defines.
vpath %.c $(AGT) harness $(COMMON)

$(B)/%.o: %.c $(HEADERS) | $(B)
	$(CC) $(OPT) $(WARN) $(DEFS) $(INCS) -c $< -o $@
$(B)/asan/%.o: %.c $(HEADERS) | $(B)/asan
	$(CC) $(OPT) $(WARN) $(DEFS) $(INCS) -c $< -o $@

OPT = $(CFLAGS)
$(B)/asan/%.o: OPT = $(ASANFLAGS)
$(B)/randomness.o $(B)/asan/randomness.o: DEFS =

$(B) $(B)/asan:
	mkdir -p $@

$(CHEAP)/libcheapglk.a:
	$(MAKE) -C $(CHEAP)

walkthroughs: $(B)/agil_glk
	AGIL_BIN="$(CURDIR)/$<" sh harness/run_walkthroughs.sh

check: walkthroughs
	sh harness/run_tools.sh

toolscheck:
	sh harness/run_tools.sh

toolsbless:
	sh harness/run_tools.sh --bless

bless: $(B)/agil_glk
	AGIL_BIN="$(CURDIR)/$<" sh harness/run_walkthroughs.sh --bless

# The tools' ASan build goes beside the plain one, in ../build/asan.
asan: $(B)/asan/agil_glk
	AGIL_BIN="$(CURDIR)/$<" sh harness/run_walkthroughs.sh
	$(MAKE) -C $(AGT) -f Makefile.tools B=build/asan OPT="$(ASANFLAGS)"
	AGIL_TOOLS="$(CURDIR)/$(AGT)/build/asan" sh harness/run_tools.sh

# Not a prerequisite of check: an absent corpus is a legitimate state.
gamescheck:
	@sh ./fetch_games.sh verify

# Hits the network, so it is never wired into anything.
gamesfetch:
	@sh ./fetch_games.sh fetch

# Needs DOSBox-X; see compile_games.sh.  Run gamesfetch afterwards.
gamescompile:
	@sh ./compile_games.sh

clean:
	rm -rf $(B)

.PHONY: all walkthroughs check toolscheck toolsbless bless asan gamescheck gamesfetch gamescompile clean
