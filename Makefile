# BuggyTweaks: build with the i686 MinGW-w64 toolchain (Arch/CachyOS: pacman -S mingw-w64-gcc)
CC      = i686-w64-mingw32-gcc
CFLAGS  = -O2 -Wall -Wextra
LDFLAGS = -shared -s -static-libgcc
LIBS    = -lwinmm

all: BuggyTweaks.asi

.PHONY: all clean

BuggyTweaks.asi: src/buggytweaks.c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ src/buggytweaks.c $(LIBS)

clean:
	rm -f BuggyTweaks.asi
