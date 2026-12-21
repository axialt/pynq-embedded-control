# The heartbeat web simulator: engine.c + the real beat.c, compiled to WebAssembly
# and put in one HTML file with the recordings, web/heartbeat.html.
#   make            needs emcc (Emscripten) and python3
# The page: System, Boards, Heartbeat bench, Circuits (hardware/proposals/*), Wiring; see README.md.
# The built page is committed, so nobody needs emcc just to open it.

FW = ../submodules/heartbeat/firmware
SUB = ../submodules
DM = $(SUB)/decision-making/firmware
MO = $(SUB)/motor-driver/firmware
CR = $(SUB)/crying/firmware
SRC = engine.c system.c wasm.c $(FW)/beat.c $(DM)/decide.c $(MO)/drive.c $(CR)/loudness.c
INC = -I$(FW) -I$(DM) -I$(MO) -I$(CR)

web/heartbeat.html: web/heartbeat.src.html web/build.py web/lcd.js system.h build/heartsim.js $(wildcard data/*) \
		$(wildcard ../submodules/*/hardware/*.svg ../submodules/*/hardware/caption.txt) \
		$(wildcard ../submodules/*/hardware/proposals/*/breadboard.svg ../submodules/*/hardware/proposals/*/caption.txt)
	python3 web/build.py

build/heartsim.js: $(SRC) engine.h system.h $(FW)/beat.h $(DM)/decide.h $(MO)/drive.h $(CR)/loudness.h
	mkdir -p build
	emcc -O2 $(INC) $(SRC) -o $@ \
		-sSINGLE_FILE=1 -sMODULARIZE=1 -sEXPORT_NAME=HeartSim -sENVIRONMENT=web \
		-sEXPORTED_FUNCTIONS=_malloc \
		-sEXPORTED_RUNTIME_METHODS=HEAPU8,HEAP32,HEAPF32,HEAPF64,UTF8ToString

clean:
	rm -rf build

.PHONY: clean
