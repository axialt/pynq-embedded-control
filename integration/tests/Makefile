# Whole chain on a laptop: heartbeat detector + sensor model -> decision -> motor logic, simulated time.
#   make        build and run
FW = ../../submodules
CFLAGS = -std=c11 -D_DEFAULT_SOURCE -O2 -Wall -Wextra -Werror -I$(FW)/heartbeat/firmware -I../../sim \
         -I$(FW)/decision-making/firmware -I$(FW)/motor-driver/firmware -I$(FW)/crying/firmware
SRC = test_system.c ../../sim/system.c ../../sim/engine.c $(FW)/heartbeat/firmware/beat.c \
      $(FW)/decision-making/firmware/decide.c $(FW)/motor-driver/firmware/drive.c \
      $(FW)/crying/firmware/loudness.c

test: test_system
	./test_system

test_system: $(SRC) $(FW)/heartbeat/firmware/beat.h $(FW)/decision-making/firmware/decide.h $(FW)/motor-driver/firmware/drive.h ../../sim/system.h
	gcc $(CFLAGS) $(SRC) -lm -o $@

clean:
	rm -f test_system

.PHONY: test clean
