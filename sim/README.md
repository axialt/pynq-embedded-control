# Heartbeat websim

`web/heartbeat.html` opens straight from disk in any browser: no server, nothing to install.

It runs the board's real detector (`submodules/heartbeat/firmware/beat.c`), compiled to
WebAssembly, on a model of the setup and our circuit, sampled at 1 kHz like the board:

- **the LED**: square or ECG, glitches, rate and amplitude variation, a steady rate or a
  profile (the setup's own sweep up from 60, a sweep down, a calming run), as team 32 measured
  it: one beat is 101 steps of 600/BPM ms, the ECG a 101-level table, a 4.4 kHz PWM;
- **or a recording**: team 32's ten sensor recordings of the real setup, turned back into
  light (`tools/sr2duty.py`, `data/`), with their reference beat times (`data/truth.json`);
- **the circuit**: gain (the pot), the RC time constant, room light at 100 Hz, noise, 12-bit
  ADC over 3.3 V, and optionally the 40 ms LCD stalls a single-loop program would have.

It shows the scope view (signal, LED, average, threshold, real and found beats), the LCD as
`ui.c` draws it, the text sent on the UART, and the score: missed and false beats, and how
often the BPM is within 5 of the setup.

## The page

One sticky bar, one view at a time, hash routes (back and forward work):

| Route | Shows |
| --- | --- |
| `#system` (default) | the whole RYB: four board screens, bytes on Bus 11 to 14 (cut and garble them), the 5 x 5 matrix, a timeline with the 10 min line, an event log; run, speed 1x to 256x, skip to end, restart, matrix and seed, Ts |
| `#board/<heartbeat\|crying\|decision\|motor>` | one board: big screen, live values, pins, its Buses, history |
| `#heartbeat` | the heartbeat bench described above |
| `#circuits/<module>/<proposal>` | breadboard proposals from `submodules/<module>/hardware/proposals/*/{breadboard.svg,caption.txt}` (else `hardware/breadboard.svg`), with zoom, pan and full screen |
| `#wiring` | the Bus table and jumpers |

`build.py` reads the key names (`K_*`, `T_*`, `H_*`) from the enums in `system.h`, so the page follows
the C code. `caption.txt`: lines `title:`, `parts:`, `recommended: yes|no`, a blank line, sentences, then `+ pro` and `- con` lines.

## Files

| File | What it is |
| --- | --- |
| `engine.c`, `engine.h` | the LED, circuit and ADC model and the scoring; also used by `submodules/heartbeat/tests` |
| `wasm.c` | the functions the page calls |
| `web/heartbeat.src.html` | the page |
| `web/lcd.js` | the board screens (crying, decision, motor) |
| `web/build.py` | puts the WebAssembly, the recordings, `lcd.js`, the key names and the circuit drawings into `web/heartbeat.html` |
| `web/heartbeat.html` | the built page, committed |
| `data/` | the recordings, one byte of light per ms, and the reference beats |
| `tools/sr2duty.py` | converts a `.sr` recording from `assets/heartbeat/` |

Rebuild after changing `beat.c` or the engine: `make websim` at the top (needs `emcc`).
