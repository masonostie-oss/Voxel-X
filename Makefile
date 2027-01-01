# Voxel-X.  make test | make windows | make -f Makefile.ds
OW     := $(wildcard ow-core/*.c)
OWH    := $(wildcard ow-core/*.h)
CORE   := $(wildcard core/*.c) $(OW)
APP    := $(wildcard app/*.c)
CFLAGS := -std=c99 -Wall -Wextra -O2 -Iow-core
WINCC  ?= x86_64-w64-mingw32-gcc

all: test windows

test: build/test_ow build/test_core build/test_app build/test_pack build/title_pic float-guard slot-guard numbers-live
	./build/test_ow
	./build/test_core
	./build/test_app
	./build/test_app ds
	./build/test_pack
	./build/title_pic check

build/test_app: $(CORE) $(APP) core/core.h core/numbers.h core/limits.h core/sim_int.h $(OWH) app/app.h app/font.h app/audio.h app/pack.h app/pack_page.h app/hints_page.h app/news_page.h app/hints_data.h core/island_data.h app/swing.h app/body.h core/skin.h app/move.h app/held.h tests/test_app.c
	@mkdir -p build
	$(CC) $(CFLAGS) -D_DEFAULT_SOURCE $(CORE) $(APP) tests/test_app.c -o $@

# 1.9.7: texture packs: the looks, reading and writing packs, and that no damaged file gets through
build/test_pack: $(CORE) $(APP) core/core.h core/numbers.h core/limits.h $(OWH) app/app.h app/pack.h app/pack_page.h app/hints_page.h app/news_page.h app/hints_data.h core/island_data.h tests/test_pack.c tests/pack/kinds.zip
	@mkdir -p build
	$(CC) $(CFLAGS) -D_DEFAULT_SOURCE $(CORE) $(APP) tests/test_pack.c -o $@

build/test_core: $(CORE) core/core.h core/numbers.h core/limits.h core/sim_int.h $(OWH) tests/test_core.c
	@mkdir -p build
	$(CC) $(CFLAGS) -D_DEFAULT_SOURCE $(CORE) tests/test_core.c -o $@

# 1.2.3: the DSi's picture behind the menus, plat/ds/title_pic.h: make title-pic makes it again, make test checks that it
# is still what the game draws
build/title_pic: tools/title_pic.c plat/ds/title_pic.h plat/ds/files/retro.vxs $(CORE) $(APP) core/core.h core/numbers.h core/limits.h $(OWH) app/app.h app/pano.h app/pack.h app/pack_page.h
	@mkdir -p build
	$(CC) $(CFLAGS) -D_DEFAULT_SOURCE $(CORE) $(APP) tools/title_pic.c -o $@
title-pic: build/title_pic
	./build/title_pic
.PHONY: title-pic

# ow-core on its own: its own tests, nothing from Voxel-X
build/test_ow: $(OW) $(OWH) ow-core/tests/test_ow.c
	@mkdir -p build
	$(CC) $(CFLAGS) -D_DEFAULT_SOURCE $(OW) ow-core/tests/test_ow.c -o $@

# 1.9: libnds places a picture by its bank's own address, so a texture bank must sit at its own slot (A 0, B 1, C 2, D 3)
slot-guard:
	@! grep -nE 'VRAM_A_TEXTURE_SLOT[123]|VRAM_B_TEXTURE_SLOT[023]|VRAM_C_TEXTURE_SLOT[013]|VRAM_D_TEXTURE_SLOT[012]' plat/ds/*.c plat/ds/*.h || (echo "a texture bank at another bank's slot draws as nothing" && false)

# the simulation must never use floating point
float-guard:
	@! grep -nwE 'float|double' core/*.c core/*.h ow-core/*.c ow-core/*.h || (echo "float in core/ or ow-core/" && false)

# Studio-X's copy has the numbers of core/numbers.h as variables: none may be used where only a constant will do
numbers-live:
	$(CC) $(CFLAGS) -D_DEFAULT_SOURCE -DNUMBERS_LIVE -fsyntax-only $(CORE) $(APP)

windows: build/Voxel-X.exe

build/Voxel-X.exe: $(CORE) $(APP) core/core.h core/numbers.h core/limits.h core/sim_int.h $(OWH) app/app.h app/font.h app/audio.h app/pack.h app/pack_page.h app/hints_page.h app/hints_data.h app/news_page.h core/island_data.h app/swing.h app/body.h core/skin.h app/move.h app/held.h plat/win/main.c plat/win/move_gl.h plat/win/skin_gl.h ow-core/plat/ow_win.c ow-core/plat/ow_win.h
	@mkdir -p build
	$(WINCC) $(CFLAGS) -mwindows -static -s $(CORE) $(APP) ow-core/plat/ow_win.c plat/win/main.c -o $@ \
	    -lopengl32 -lgdi32 -luser32 -lshell32 -lwinmm -lm

# 0.9.1: every song as a WAV in build/sounds, to listen to
sounds: tools/songs_wav.c app/song.c app/audio.h
	@mkdir -p build/sounds
	$(CC) $(CFLAGS) tools/songs_wav.c app/song.c -o build/songs_wav
	./build/songs_wav

# 0.9.6: every creature model drawn on one sheet (build/models.ppm), to look at the boxes without starting the game
modelsheet: tools/modelsheet.c $(CORE) core/core.h core/numbers.h core/limits.h core/sim_int.h
	@mkdir -p build
	$(CC) $(CFLAGS) -D_DEFAULT_SOURCE $(CORE) tools/modelsheet.c -o build/modelsheet -lm
	./build/modelsheet

clean:
	rm -rf build

.PHONY: all test windows float-guard slot-guard numbers-live sounds modelsheet clean
