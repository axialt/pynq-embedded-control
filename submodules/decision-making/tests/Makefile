# Decision logic against the simulated baby, and the UART input parser, on a laptop.
#   make        build and run both: firmware/ and simple/main.c must give the same results
CFLAGS = -std=c11 -D_DEFAULT_SOURCE -O2 -Wall -Wextra -Werror -I../firmware

test: test_decide test_simple
	./test_decide
	./test_simple

test_decide: test_decide.c ../firmware/decide.c ../firmware/decide.h
	gcc $(CFLAGS) test_decide.c ../firmware/decide.c -lm -o $@

# the same tests, run against the one-file version (libpynq replaced by stub/libpynq.h)
test_simple: test_decide.c ../simple/main.c stub/libpynq.h
	gcc -std=gnu11 -O2 -Wall -Wextra -Werror -Istub -DSIMPLE test_decide.c -lm -lpthread -o $@

clean:
	rm -f test_decide test_simple

.PHONY: test clean
