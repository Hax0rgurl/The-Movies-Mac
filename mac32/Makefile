# Host: x86_64 (runs under Rosetta), pinned above 4 GB so the guest owns the low 4 GB.
CC = clang
CFLAGS = -arch x86_64 -O1 -g -Wall -Wextra -Wno-unused-parameter -Wno-deprecated-declarations \
         -DGL_SILENCE_DEPRECATION -Wno-missing-field-initializers
LDFLAGS = -arch x86_64 -liconv -lz -framework AVFoundation -framework CoreMedia -framework Foundation -framework AppKit -framework Carbon \
          -framework IOKit -framework OpenGL -framework ApplicationServices -framework ImageIO -framework CFNetwork -framework SystemConfiguration -framework CoreText -framework AudioToolbox -framework CoreAudio -framework OpenAL -framework CoreVideo -framework UniformTypeIdentifiers -framework Carbon -framework Security -framework QuartzCore -framework CoreMIDI -framework AudioUnit -Wl,-pagezero_size,0x1000 -Wl,-no_pie -Wl,-image_base,0x200000000 \
          -Wl,-segaddr,__RESERVE,0x1000 -Wl,-segprot,__RESERVE,rwx,---
SRC = src/main.c src/lowmem.c src/cpu.c src/thunks.c src/libc.c src/format.c \
      src/pthread.c src/cxx.c src/libc2.c src/objc.m src/apple.m src/apple2.m src/legacy.m src/cg_thunks.c src/cf_thunks.c src/carbon_thunks.c src/patches.c src/srcfont.m src/quickdraw.m src/launcher.m src/gl_thunks.c src/gl_special.c src/libc3.c src/ats.m src/steam.c src/steam_ifaces.c src/zlib.c src/audio.c src/sndmgr.c src/openal.c src/macho.c src/tramp.s src/invoke.s src/reserve.s
OBJ = $(patsubst src/%,build/%.o,$(SRC))

all: mac32

# (the linker warns that -no_pie is deprecated; hide that, keep its exit status)
mac32: Mac32.app/Contents/MacOS/mac32

Mac32.app/Contents/MacOS/mac32: $(OBJ)
	@echo "$(CC) ... -o $@"
	@$(CC) $(LDFLAGS) $(OBJ) -o $@ 2> build/link.log; rc=$$?; grep -v 'no_pie.*deprecated' build/link.log >&2; exit $$rc

build/quickdraw.m.o: src/movie_events.inc src/movie_pixels.inc src/window32.inc src/windows_batch.inc src/controls_batch.inc src/dialog_batch.inc src/platform_batch.inc src/layout_batch.inc src/icon_batch.inc
build/apple.m.o: src/movie_timing.inc src/movies.inc src/studio_targets.inc

build/%.o: src/% src/mac32.h src/thunks.h | build
	$(CC) $(CFLAGS) -c $< -o $@

build:
	mkdir -p build Mac32.app/Contents/MacOS

.PHONY: all mac32
