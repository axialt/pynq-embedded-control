# Heartbeat detector on simulated signals and on the recordings, on a laptop.
#   make        build and run
SIM = ../../../sim
CFLAGS = -std=c11 -D_DEFAULT_SOURCE -O2 -Wall -Wextra -Werror -I../firmware -I$(SIM)

test: test_beat test_simple
	./test_beat $(SIM)/data > beat.out
	./test_simple $(SIM)/data > simple.out
	@cat beat.out
	@echo "== the same tests on the detector of simple/main.c"
	@cat simple.out
	diff beat.out simple.out

test_beat: test_beat.c ../firmware/beat.c ../firmware/beat.h $(SIM)/engine.c $(SIM)/engine.h
	gcc $(CFLAGS) test_beat.c ../firmware/beat.c $(SIM)/engine.c -lm -o $@

# the same test_beat.c and engine, but with the detector of simple/main.c behind them
test_simple: test_beat.c test_simple.c ../simple/main.c simple_shim/beat.h simple_shim/libpynq.h $(SIM)/engine.c $(SIM)/engine.h
	gcc -std=gnu11 -D_DEFAULT_SOURCE -O2 -Wall -Wextra -Werror -Isimple_shim -I$(SIM) test_beat.c test_simple.c $(SIM)/engine.c -lm -lpthread -o $@

clean:
	rm -f test_beat test_simple beat.out simple.out

.PHONY: test clean
