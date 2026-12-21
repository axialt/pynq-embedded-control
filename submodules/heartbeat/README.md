# Heartbeat module

Reads the LED in the baby's wrist with a light sensor, computes the heart rate in BPM and its
trend, shows both on the LCD with the last 1.5 s of the signal, and sends the BPM to the
decision board. Requirements: Main Document section 2.1
(`docs/course/1_RYB Main Document_Final_2627.pdf`); rubric: `docs/specs/demo-rubric.md`
(2.5 points plus 2 bonus for the ECG).

## Status, 5 December

Program written and tested on the laptop against a model of the setup's LED and against team
32's ten recordings: about 3,500 beats, none missed, none false, BPM within 5 of the setup in
at least 90 % of the checks (80 % with rate variation), trend right in 48 or more of 49
checks. R-R plot of the whole run on the LCD and in `rr.csv`. **Not yet run on a board**, and
the circuit is not yet built.

## Files

| File | What it is |
| --- | --- |
| `firmware/main.c` | the board program: sampling thread at 1 kHz, UART, LCD, R-R log, log |
| `firmware/beat.c`, `beat.h` | the beat detector, BPM and trend; plain C, no libpynq, so it also runs in the tests and the websim |
| `firmware/ui.c`, `ui.h` | the LCD screen, with libpynq's own display functions |
| `firmware/Makefile` | libpynq's application Makefile plus `-lpthread`; `tools/to-board.sh heartbeat` builds it on the board |
| `tests/test_beat.c` | the scenarios above; `make test` at the top runs them |
| `hardware/` | the sensor circuit and its breadboard drawing |
| `../../sim/` | the web simulator: this detector, live, on the modelled LED or a recording |

Recordings of the real LED (team 32, baby setup) are in `assets/heartbeat/`; `sim/data/` holds
them converted to light per ms.

## One-file version (`simple/main.c`)

The same program in one file, written more simply: no own headers, `#define`s, structs or
`static`, fewer checks for cases that cannot happen. `firmware/` stays the tested version on the
boards until this one has run on a board. Put it on the board with
`SRC=simple tools/to-board.sh heartbeat` (it builds `./main` in the same folder). Same behaviour, tests: `test_simple` runs the same scenarios and recordings and its output is compared byte for byte with the original.

## Run it

    tools/to-board.sh heartbeat        # copy and build on the board
    ./main                             # on the board; ./main --no-display without the LCD

Every second it prints the state, BPM, trend, signal range, threshold and counters. The pot is
right when the signal's top is around 2.5 V (hardware/README.md).

## How it finds the beats

The ADC is read every 1 ms by its own thread (`clock_nanosleep` on absolute deadlines). The
readings go into 10 ms bins:

- **average** over the last 2 s and **peak** over the last 10 s;
- **threshold** = average + 0.40 × (peak − average). From 0.37 to 0.42 every test passes;
- a beat is a rising crossing of the threshold, timed to a fraction of a ms between the two
  readings around it, and only once the signal has been below the average for 12 % of an
  interval (25 to 60 ms) and 200 ms after the last beat. "Below" means under average + 10 % of
  the swing, so the ECG preset's sample noise (±0.2 V) does not restart that wait. That stops the glitches and the
  double peaks of the ECG from counting twice;
- **BPM** = mean of the intervals of the last 4 s (at least 5), without the shortest and the
  longest, × 1.01: the setup's beat is 101 steps of 600/BPM ms, so it is 1 % slower than its
  label. No beat for 3 s: no BPM, nothing sent;
- **trend**: slope of the BPM over the last 8 s (16 points, every 0.5 s). Rising or falling
  above 0.6 BPM/s, back to stable below 0.3.

## Why 1 kHz (ECG bonus)

The fastest thing the detector must see is the ECG's R wave: 2 of the 101 steps of a beat, so
5 ms at 240 BPM. Sampling every 1 ms puts 5 readings on it. Nyquist asks for more than twice the
highest frequency kept: the R wave has content up to about 1 / (2 × 5 ms) = 100 Hz, so 1 kHz is
5 times the minimum, and a crossing time known to 1 ms gives the BPM to about 0.4 % at 240.

The LED is dimmed by a 4.4 kHz PWM, far above half the sample rate (500 Hz): sampled as it is
it would alias into slow false waves. The circuit's RC filter (τ about 1.5 ms, corner about
100 Hz) removes it before the ADC; what is left is 1 to 2 % of the signal.

The LCD takes tens of ms per refresh with libpynq's own functions. Sampled in the same loop,
about one beat in ten at 240 BPM would be lost (the "LCD stalls" scenario of the tests): the
sampling thread is why the display can stay simple.

## The R-R plot (ECG bonus)

Every beat's R-R interval (time since the previous beat) is kept for the whole run and
written to `rr.csv` (`time_s,rr_ms`) next to the program. **BTN0** switches the LCD between the
live view and the plot: R-R in ms against time in s since the run started, both axes labelled
and scaled to the data. **BTN1** starts a new run (clears the plot and the file): press it when
the calming run starts. The websim's LCD has the same two buttons.

## What it sends

Text, `"%.5f\n"`, e.g. `"120.00226\n"`, on UART0 TX at `IO_AR1`, every 100 ms, only while
there is a BPM. The same format as the crying board, read by the same parser on the decision
board (`submodules/communication/README.md`).

## What was dropped from the first sketch (`hb.c`)

Kept: the moving-average idea, ADC1 on `IO_A1`, UART0 TX on `IO_AR1`. Dropped: the raw byte
sent on the UART (the decision board reads text), sampling at 10 Hz with `sleep_msec(100)`,
the buffer that was never cleared, the division by an interval of 0 before the first beat, the
`printf` of every sample, and the commented-out averaging code.
