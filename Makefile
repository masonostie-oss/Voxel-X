# OstieCraft on the Voxel PCDS engine.  make test | make windows | make -f Makefile.ds
CORE   := $(wildcard core/*.c)
APP    := app/app.c
CFLAGS := -std=c99 -Wall -Wextra -O2
WINCC  ?= x86_64-w64-mingw32-gcc

all: test windows

test: build/test_core build/test_app float-guard
	./build/test_core
	./build/test_app
	./build/test_app ds

build/test_app: $(CORE) $(APP) core/core.h app/app.h app/font.h tests/test_app.c
	@mkdir -p build
	$(CC) $(CFLAGS) -D_DEFAULT_SOURCE $(CORE) $(APP) tests/test_app.c -o $@

build/test_core: $(CORE) core/core.h tests/test_core.c
	@mkdir -p build
	$(CC) $(CFLAGS) -D_DEFAULT_SOURCE $(CORE) tests/test_core.c -o $@

# the simulation must never use floating point
float-guard:
	@! grep -nwE 'float|double' core/*.c core/*.h || (echo "float in core/" && false)

windows: build/OstieCraft.exe

build/OstieCraft.exe: $(CORE) $(APP) core/core.h app/app.h app/font.h plat/win/main.c
	@mkdir -p build
	$(WINCC) $(CFLAGS) -mwindows -static -s $(CORE) $(APP) plat/win/main.c -o $@ \
	    -lopengl32 -lgdi32 -luser32 -lshell32 -lm

clean:
	rm -rf build

.PHONY: all test windows float-guard clean
