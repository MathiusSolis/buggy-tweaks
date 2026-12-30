# BuggyTweaks: build with the i686 MinGW-w64 toolchain (Arch/CachyOS: pacman -S mingw-w64-gcc)
CC      = i686-w64-mingw32-gcc
CFLAGS  = -O2 -Wall -Wextra
LDFLAGS = -shared -s -static-libgcc
LIBS    = -lwinmm
# make PROFILE=1 builds the profiler in (see "Profiler" in src/buggytweaks.c); it is not in the normal build
DEFS    = $(if $(filter 1,$(PROFILE)),-DBT_PROFILE)
# holds DEFS as last built, so that switching between the two builds rebuilds
FLAGS   = build/flags
# the optimized code as GCC sees it, overwritten by each build (ignored by git)
DUMP    = build/buggytweaks.optimized
# third party (see Credits in src/buggytweaks.c): on its own, without warnings and outside the check
VORBIS  = build/stb_vorbis.o

all: BuggyTweaks.asi

.PHONY: all clean FORCE

$(FLAGS): FORCE
	@mkdir -p build
	@echo '$(DEFS)' | cmp -s - $@ || echo '$(DEFS)' > $@

# a failed check leaves no BuggyTweaks.asi behind
.DELETE_ON_ERROR:

# The check: GCC must not have turned any path into __builtin_unreachable or __builtin_trap (it takes a call through
# a constant game address for undefined behaviour at times, and leaves the code out). Call such a function through a
# volatile pointer, as g_menu_frame does.
BuggyTweaks.asi: src/buggytweaks.c src/stb_vorbis.c Makefile $(FLAGS)
	mkdir -p build
	$(CC) $(CFLAGS) -w -DSTB_VORBIS_NO_PUSHDATA_API -c -o $(VORBIS) src/stb_vorbis.c
	$(CC) $(CFLAGS) $(DEFS) $(LDFLAGS) -fdump-tree-optimized=$(DUMP) -o $@ src/buggytweaks.c $(VORBIS) $(LIBS)
	@awk '/^;; Function / { f = $$3 } /__builtin_(unreachable|trap)/ { print "GCC left code out in " f ": " $$0; bad = 1 } \
	      END { if (!NR) { print "empty dump"; bad = 1 } exit bad }' $(DUMP)

clean:
	rm -f BuggyTweaks.asi $(DUMP) $(VORBIS) $(FLAGS)
