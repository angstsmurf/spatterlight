# AGiliTy regression suite.
#
#   make                build build/agil_glk (the shipping os_glk.c on CheapGlk)
#   make walkthroughs   replay every winning walkthrough and diff the transcripts
#   make check          the same (the suite needs the corpus; see GAMES.md)
#   make bless          re-record every golden transcript
#   make asan           AddressSanitizer build, then replay every walkthrough
#   make gamescheck     verify games/ against games.manifest.tsv
#   make gamesfetch     download the corpus from the IF Archive
#   make gamescompile   build the source-only games with the DOS AGT compiler
#
# The interpreter is built from the same sources and with the same defines as
# the Xcode "agility" target (GLK, __unix, GARGLK), plus
# harness/os_glk_headless.c, which wraps ../os_glk.c for CheapGlk and switches
# on determinism (erkyrath_random seeded 1234) and script-key handling.

CC      ?= clang
AGT      = ..
CHEAP    = ../../cheapglk
COMMON   = ../../common_utils
B        = build

DEFS     = -DGLK -D__unix -DGARGLK
INCS     = -I$(AGT) -I$(CHEAP) -I$(COMMON)
CFLAGS  ?= -O2
WARN     = -w

ENGINE   = agtread gamedata util agxfile auxfile filename parser exec runverb \
           metacommand savegame debugcmd agil token disassemble object interface \
           classicsave klaus klausend
HEADERS  = $(wildcard $(AGT)/*.h) $(AGT)/os_glk.c

OBJS      = $(ENGINE:%=$(B)/%.o) $(B)/os_glk_headless.o $(B)/randomness.o
ASAN_OBJS = $(OBJS:$(B)/%=$(B)/asan/%)
ASANFLAGS = -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer

all: $(B)/agil_glk

$(B)/agil_glk: $(OBJS) $(CHEAP)/libcheapglk.a
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(CHEAP)/libcheapglk.a

$(B)/asan/agil_glk: $(ASAN_OBJS) $(CHEAP)/libcheapglk.a
	$(CC) $(ASANFLAGS) -o $@ $(ASAN_OBJS) $(CHEAP)/libcheapglk.a

$(B)/%.o: $(AGT)/%.c $(HEADERS) | $(B)
	$(CC) $(CFLAGS) $(WARN) $(DEFS) $(INCS) -c $< -o $@
$(B)/os_glk_headless.o: harness/os_glk_headless.c $(HEADERS) | $(B)
	$(CC) $(CFLAGS) $(WARN) $(DEFS) $(INCS) -c $< -o $@
$(B)/randomness.o: $(COMMON)/randomness.c | $(B)
	$(CC) $(CFLAGS) $(WARN) $(INCS) -c $< -o $@

$(B)/asan/%.o: $(AGT)/%.c $(HEADERS) | $(B)/asan
	$(CC) $(ASANFLAGS) $(WARN) $(DEFS) $(INCS) -c $< -o $@
$(B)/asan/os_glk_headless.o: harness/os_glk_headless.c $(HEADERS) | $(B)/asan
	$(CC) $(ASANFLAGS) $(WARN) $(DEFS) $(INCS) -c $< -o $@
$(B)/asan/randomness.o: $(COMMON)/randomness.c | $(B)/asan
	$(CC) $(ASANFLAGS) $(WARN) $(INCS) -c $< -o $@

$(B) $(B)/asan:
	mkdir -p $@

$(CHEAP)/libcheapglk.a:
	$(MAKE) -C $(CHEAP)

walkthroughs check: $(B)/agil_glk
	sh harness/run_walkthroughs.sh

bless: $(B)/agil_glk
	sh harness/run_walkthroughs.sh --bless

asan: $(B)/asan/agil_glk
	AGIL_BIN=$(CURDIR)/$(B)/asan/agil_glk sh harness/run_walkthroughs.sh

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

.PHONY: all walkthroughs check bless asan gamescheck gamesfetch gamescompile clean
