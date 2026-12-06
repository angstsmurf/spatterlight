# provisional makefile for babel
#
# Note that to compile babel, it is necessary only to compile all the .c
# files in this distribution and link them.
#
# This makefile is provided purely as a convenience.
#
# The following targets are available:
#  babel:		make babel
#  babel.lib:		make babel handler library (for Borland)
#  ifiction.lib:	make babel ifiction library (for Borland)
#  babel.a:		make babel handler library (for gcc)
#  ifiction.a:		make babel ifiction library (for gcc)
#  dist:		make babel.zip, the babel source distribution
#
# Note that this is a GNU makefile, and may not work with other makes
#
# Add more checks for the OS/Platform to automatically switch
# compiler/linker settings. For temporary fixes just edit...

ifeq ($(shell uname),Linux)
  COMPILER=${CC} -g -Wall
  OBJ=.o
  BABEL_LIB=babel.a
  BABEL_FLIB=babel_functions.a
  IFICTION_LIB=ifiction.a
  OUTPUT_BABEL=-o babel
else ifeq ($(shell uname),Darwin)
  COMPILER=cc -g -Wall
  OBJ=.o
  BABEL_LIB=babel.a
  BABEL_FLIB=babel_functions.a
  IFICTION_LIB=ifiction.a
  OUTPUT_BABEL=-o babel
else
  COMPILER=bcc32
  OBJ=.obj
  BABEL_LIB=babel.lib
  IFICTION_LIB=ifiction.lib
  BABEL_FLIB=babel_functions.lib
  OUTPUT_BABEL=
endif

ifndef VERBOSE
  MAKEFLAGS+=--no-print-directory
endif

treaty_objs = zcode${OBJ} magscrolls${OBJ} blorb${OBJ} glulx${OBJ} hugo${OBJ} agt${OBJ} level9${OBJ} html${OBJ} executable${OBJ} advsys${OBJ} tads${OBJ} tads2${OBJ} tads3${OBJ} adrift${OBJ} alan${OBJ} jacl${OBJ} quest4${OBJ} quest5${OBJ} quill${OBJ} archetype${OBJ} comprehend${OBJ} sagaplus${OBJ} scott${OBJ} taylor${OBJ} twine${OBJ}
# quill.c finds Quill games as UnQuill does, with its c64find.c, cpcfind.c
# and zxfind.c: C64 programs are unpacked with the shared unp64 and
# c64diskimage libraries, and .z80 snapshots read with decompressz80's
# z80snap.c.
vpath %.c ../terps/unquill ../terps/unp64 ../terps/unp64/scanners ../terps/c64diskimage ../terps/decompressz80
c64_objs = c64find${OBJ} cpcfind${OBJ} zxfind${OBJ} z80snap${OBJ} c64diskimage${OBJ} unp64${OBJ} 6502_emu${OBJ} exo_util${OBJ} \
	$(patsubst %.c,%${OBJ},$(notdir $(wildcard ../terps/unp64/scanners/*.c)))
${c64_objs}: COMPILER += -I../terps/unp64
# magscrolls.c reads Magnetic Scrolls disk images with the interpreter's
# loaders, which link the 68000 emulator and the shared CPC/+3 disk reader.
vpath %.c ../terps/magnetic/loaders ../terps/magnetic/emu ../terps/common_utils
mag_objs = m68k${OBJ} dsk_image${OBJ} $(patsubst %.c,%${OBJ},$(notdir $(wildcard ../terps/magnetic/loaders/*.c)))
${mag_objs} magscrolls${OBJ}: COMPILER += -I../terps/magnetic/emu -I../terps/magnetic/loaders
bh_objs = babel_handler${OBJ} register${OBJ} misc${OBJ} md5${OBJ} ${treaty_objs} ${c64_objs} ${mag_objs}
ifiction_objs = ifiction${OBJ} register_ifiction${OBJ}
babel_functions =  babel_story_functions${OBJ} babel_ifiction_functions${OBJ} babel_multi_functions${OBJ}
babel_objs = babel${OBJ} $(BABEL_FLIB) $(IFICTION_LIB) $(BABEL_LIB)

babel: ${babel_objs}
	${COMPILER} ${OUTPUT_BABEL} ${babel_objs} -lz

%${OBJ} : %.c
	${COMPILER} -c $<

# No automatic header dependencies: list the headers every file uses.
${bh_objs} ${ifiction_objs} ${babel_functions} babel${OBJ}: treaty.h treaty_builder.h
${bh_objs}: babel_util.h
register${OBJ} register_ifiction${OBJ}: modules.h

babel.lib: ${foreach dep,${bh_objs},${dep}.bl}

ifiction.lib: ${foreach dep,${ifiction_objs},${dep}.il}

babel_functions.lib: ${foreach dep,${babel_functions},${dep}.fl}

%.obj.bl: %.obj
	tlib babel.lib +-$^
	echo made > $@

%.obj.il: %.obj
	tlib ifiction.lib +-$^
	echo made > $@
%.obj.fl: %.obj
	tlib babel_functions.lib +-$^
	echo made > $@

babel.a: $(bh_objs)
	ar -r babel.a $^

ifiction.a: $(ifiction_objs)
	ar -r ifiction.a $^

babel_functions.a: $(babel_functions)
	ar -r babel_functions.a $^

.PHONY: test
test:
	$(MAKE) -C test

dist:
	# MANIFEST filenames cannot contain spaces.
	-rm -f babel.zip
	cut -c1-31 MANIFEST | sed -e "s/ //g" | zip babel.zip -@

clean:
	-rm -f *${OBJ} babel *.lib *.a
	$(MAKE) -C test clean

testclean:
	$(MAKE) -C test clean
