# ow-core on its own:  make -C ow-core   (builds libow.a and runs the ow-core tests)
OW     := ow_arena.c ow_crc.c ow_fx.c ow_log.c ow_replay.c
CFLAGS := -std=c99 -Wall -Wextra -O2 -I.

all: test build/libow.a

build/libow.a: $(OW:%.c=build/%.o)
	$(AR) rcs $@ $^

build/%.o: %.c $(wildcard *.h)
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/test_ow: $(OW) $(wildcard *.h) tests/test_ow.c
	@mkdir -p build
	$(CC) $(CFLAGS) -D_DEFAULT_SOURCE $(OW) tests/test_ow.c -o $@

test: build/test_ow float-guard
	./build/test_ow

# ow-core never uses floating point, so every machine computes the same numbers
float-guard:
	@! grep -nwE 'float|double' *.c *.h || (echo "float in ow-core" && false)

clean:
	rm -rf build

.PHONY: all test float-guard clean
