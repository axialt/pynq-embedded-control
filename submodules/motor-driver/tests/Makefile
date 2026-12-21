# Motor driver logic on a laptop.   make
LIBPYNQ ?= ../../../vendor/libpynq-5EWC0-2023-v0.2.6
CFLAGS = -std=gnu11 -O2 -Wall -Wextra -Werror -I../firmware
SIMPLE_CFLAGS = -std=gnu11 -O2 -Wall -Wextra -Werror -I$(LIBPYNQ)/library -I$(LIBPYNQ)/platform

test: test_drive test_simple
	./test_drive
	./test_simple

test_drive: test_drive.c ../firmware/drive.c ../firmware/drive.h
	gcc $(CFLAGS) test_drive.c ../firmware/drive.c -o $@

# the same checks against the one-file version of the board program
test_simple: test_simple.c stubs.c ../simple/main.c
	gcc $(SIMPLE_CFLAGS) test_simple.c stubs.c -o $@

clean:
	rm -f test_drive test_simple

.PHONY: test clean
