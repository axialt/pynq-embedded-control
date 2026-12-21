# Crying (sound) module

> In this repository the program is in `firmware/`, the tests in `tests/` (run
> `sh tests/run_tests.sh` from this folder, or `make test` from the root), and
> `tools/to-board.sh crying` builds it on the board. The TX is on `IO_AR1`: the
> shield did not pass A-pin outputs (GAPS.md item 1). The microphone circuit
> is in `hardware/README.md`.

Measures how loud the baby cries and sends the loudness in percent to the
decision module, 20 times per second.

## What it does, in order

1. Every 50 ms it reads the analog pin (the amplified microphone, **the audio itself**, around 1.65 V) as fast as the
   ADC allows for 40 ms: the XADC converts at least 135 000 times per second (`docs/pynq/the-pynq-explained.md`),
   so that is 5400 or more samples, 16 periods of a 400 Hz cry. Nothing is stored, `ld_win_add()` keeps sums.
2. The loudness of the window is the **RMS around the window's own mean**: the DC bias drops out, so no voltage has to be
   calibrated and the circuit needs no rectifier or filter.
3. Keeps the **median of the last 5 windows** as the "current loudness". This hides very short noise spikes.
4. Keeps a **baseline**: the highest loudness that was held for at least 500 ms. The baby starts at maximum
   loudness, so the baseline is set at the start. A spike is too short to ever change it.
5. `percent = current loudness / baseline * 100`, always between 10 and 100.
6. Sends it as text, for example `87.50000` followed by a newline, on UART1.
7. Computes the **trend** (see below) and shows loudness and trend on the display five times per second.

## Trend (rising, stable, falling)

Every 0.5 s the percent becomes one point; the slope of the last 12 points (6 s, least
squares, in percent per second) gives the trend, as the heartbeat does for the BPM. Above
+1.5 %/s it is RISING, below -1.5 %/s FALLING, between -0.7 and +0.7 %/s STABLE; in between
the old answer stays, so it does not flicker. Nothing is shown until 6 s of data exist, and a
FAULT clears it. It is in `loudness.c` (`ld_trend_t`, settings in `ld_default_config()`), tested
in `tests/test_loudness.c`, and shown next to the percent on the display and in the 1 s log line.

No voltage has to be calibrated. The only fixed voltages are the ADC limits
(0.0 V to 3.3 V) and the middle of that range, which the sums are taken around.

## Files

| File | What it is |
|---|---|
| `main.c` | The program for the PYNQ: timing, ADC sampling window, UART, display. The only file that uses libpynq for the signal. |
| `loudness.c/.h` | The signal logic: window sums (`ld_win_*`), RMS, calibration, percent, trend, state, saturation. No hardware calls, so it is tested on a PC. Settings are in `ld_default_config()`. |
| `volume_link.c/.h` | The message format. **The Decision Making team can copy this pair** and use `vl_rx_byte()` to read the messages safely. |
| `ui.c/.h` | The display screen. All coordinates are clamped: libpynq ends the program if anything is drawn outside 240 x 240. |
| `examples/receiver_test/main.c` | A small receiver that checks the link from a second board. |
| `tests/` | Unit tests, a simulated board, and `run_tests.sh`. |

## One-file version (`simple/main.c`)

The same program in one file, written more simply: no own headers, `#define`s, structs or
`static`, fewer checks for cases that cannot happen. `firmware/` stays the tested version on the
boards until this one has run on a board. Put it on the board with
`SRC=simple tools/to-board.sh crying` (it builds `./main` in the same folder). Same behaviour, tests: run_tests.sh step 1b (the loudness checks, minus the 8 that only test the removed settings check) and run E (the simulated baby run).

## Wiring

- `IO_A0` (ADC0) <- output of the sound circuit (`hardware/README.md`: the amplified microphone as a wave around 1.4 to 1.65 V, never outside 0.1 to 3.0 V)
- `IO_AR1` -> UART1 TX -> RX pin of the decision module (UART1)
- GND of both boards connected

UART1 and the A pins are used because Section 2 of the design document says so. (The
reason once given, "the display covers the AR pins", is wrong: the display uses only the
Raspberry Pi header, `docs/pynq/io-map.md`; see GAPS.md item 1 for checking the pin on our shield.)
The pins are defined at the top of `main.c`
(`CRY_ADC`, `CRY_UART`, `CRY_TX_PIN`, `CRY_TX_FUNC`): change them if your wiring
differs.

## Message format (from Section 2: `.5f`, 10 to 100 %, at least 10 Hz)

```
87.50000\n          9 bytes
100.00000\n         10 bytes (the longest)
```

There is no checksum, so the receiver must check: digits only, exactly 5
decimals, value from 10 to 100. `vl_rx_byte()` does all of that, and also
throws away noise, cut-off messages and a first message that was joined in the
middle. If no valid message arrives for more than 100 ms, the value is old.

## Put it on the PYNQ

```bash
cd ~/libpynq-5EWC0-2023-v0.2.6/applications
cp -r template sound
cd sound
# replace main.c with this main.c, and copy loudness.*, volume_link.*, ui.* here
make
./main                # normal
./main --no-display   # without the LCD
```

Use the template's Makefile: it already compiles every `.c` file in the folder.
Stop with Ctrl+C. The display font is looked for in `../../fonts/`. If it is
not found, the module prints a note and keeps sending without a display
(`RYB_FONT=/path/ILGH16XB.FNT ./main` to point to it).

## What you see

One line per second:

```
state=OK  pct= 54.55 | rms=0.3001V baseline=0.5501V | raw 1.13..2.01V | sent=220 dropped=0 slow=0
```

- `rms`, `baseline`: the loudness (RMS of the audio, DC removed) and the 100 % level, in volts
- `raw`: smallest and largest ADC reading of the last second (the wave, so about 1.65 V plus and minus its peak)
- `SATURATED: lower the gain` appears when at least 1 % of the samples sit within 50 mV of 0 V or 3.3 V (this should not happen with the circuit's protection; it points to a wrong bias or wiring)
- `dropped`: messages the UART had no room for. `slow`: updates that took more than 50 ms

The display shows the percent and its trend on one line, a bar, the state, and counters.
Display colors: green OK, yellow HOLD (resending the last value), red FAULT
(nothing is sent), grey STARTING, purple ADC saturated.

## What happens with bad input

- A reading outside 0.0 to 3.3 V, or not a number, is ignored.
- A window needs at least 4 good readings (a real one has thousands).
- A steady voltage (DC only, nothing plugged in or a dead circuit) has an RMS of 0, which counts as no signal.
- A loudness (RMS) below 5 % of the baseline means no signal. The last value is
  resent for 0.5 s, then the module goes to FAULT and sends nothing. It starts
  again after 3 good updates and keeps the old baseline.
- 5 to 10 % is raised to 10 %, because the spec says 10 % is the minimum.

## Test it on a PC

```bash
sh tests/run_tests.sh      # about 30 seconds, needs gcc and python3
```

It runs the unit tests, builds the programs against a PC stand-in for libpynq,
plays a scripted baby on a simulated ADC (a 440 Hz tone with a harmonic around 1.65 V, a new conversion every 7.4 us; start loud, calm down, a 100 ms spike, an unplugged
microphone), and checks the bytes and the display. The stand-in declares only
the libpynq names that were checked in the documentation.

## Known limits

- **Start the program with the baby.** If it starts when the baby is already
  calm, it takes that calm level as 100 % until something louder comes.
- **Start-up time:** about 0.35 s when the baby is already loud, about 0.6 s
  when the baby starts after the program.
- **Spikes:** no spike can change the baseline, but one can make the sent value
  jump for up to about 150 ms.
- **A loud level held for 500 ms or more is believed.** The baseline then rises.
- **The loop is busy 80 % of the time** (40 ms of 50 ms reading the ADC register); fine for this module alone on its PYNQ.
- **Not tested on real hardware yet, the circuit is not built.** First checks on the board: the `raw`
  range looks sensible, `baseline` settles within a second, the receiver
  example prints valid values, and the display shows the percentage.
