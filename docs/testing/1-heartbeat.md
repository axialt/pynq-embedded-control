# 1. Heartbeat tests (H1 to H8)

This tests the heartbeat module: the light sensor circuit on the baby's wrist LED, the program on the
PYNQ board (BPM, trend, LCD, text on AR1) and the ECG bonus items. It feeds Section 4.1 of the design
document (signals and results) and step 6 of Section 5 (sensors on the setup). Do the tests in order:
H1 board alone, H2 and H3 circuit, then H4 to H8 on the baby setup. Read `0-before-you-start.md` first
(equipment, putting a program on a board, saving logs). Write every result in `results/1-heartbeat.md`.
Do not fill in anything you did not measure.

## Pass criteria at a glance

| Test | What | Pass if | Source |
|---|---|---|---|
| H1 | Board alone | Program runs, LCD shows HEARTBEAT screen, one log line a second; sensor covered: NO SIGNAL and `sent` stays the same | section-5-draft.md step 1; module README ("Run it", "What it sends") |
| H2 | Circuit, power on | Power 3 and Power 2 minus on GND; 3.3 V and 5 V present; diode about 0.7 V in diode mode | hardware/README.md "As built" |
| H3 | Signal at A1 | DC signal, top under 3 V (never above 3.3 V), frequency = set BPM / 60, ripple at 4.4 kHz about 2 % of the pulse or less | test-readings.md 4.1; hardware/README.md "Setting it up" |
| H4 | BPM accuracy | Mean BPM within 2 BPM of the set BPM, no NO SIGNAL or SEARCHING after the first 10 s (`check_log.py` prints PASS) | section-5-draft.md step 6 |
| H5 | Step response | Record the seconds until steady; no pass limit in the course text (to be measured) | test-readings.md 4.1 and 5.2 |
| H6 | LCD and trend | Whole-number BPM, state, trend; arrow follows the sweep; screen updates every 250 ms | test-readings.md 4.1; rubric: heartbeat GUI (0.5) |
| H7 | Output on AR1 / Bus 11 | Text like `120.00226` plus newline, 9600 baud (bit 104 us), one message every 100 ms, nothing sent while covered, high level at least 2.0 V | test-readings.md 4.1; section-5-draft.md 5.3 and step 3 |
| H8 | ECG bonus | A1 inside 0 to 3.3 V; LCD strip shows 1.5 s; R-R plot has labelled axes and rr.csv has the whole run | demo-rubric.md, heartbeat bonus lines (4 x 0.5) |

Two documents give different BPM limits. The module README says the detector was tested to "within 5
BPM"; we use **within 2 BPM** here because Section 5 step 6 and `check_log.py` use 2.

## Equipment

- PYNQ-Z2 with the Arduino shield, the heartbeat board; laptop on the board's network (see `0-before-you-start.md`).
- The sensor circuit on its breadboard (BPW34 photodiode, R1, C1, LM324N, C2), photodiode on the wrist LED of the baby setup.
- Bench supply or the course's Power terminals: **Power 3** (3.3 V) and **Power 2** (5 V).
- Oscilloscope with a probe, multimeter (with diode mode). A logic analyzer is optional (H7).
- A piece of opaque tape or a cap to cover the photodiode. A phone for photos and a short video of the LCD.
- The baby setup, with its heartbeat sweep and the fixed BPM and waveform controls. Select them on the baby
  setup (ask a TA if you cannot find them).

## Setup and wiring

| Item | Connection |
|---|---|
| Photodiode D1 | cathode (marked side) to HB1, anode to HB2 (two screw terminals) |
| 3.3 V | Power 3 + to the photodiode supply; **Power 3 - to the GND rail** |
| 5 V | Power 2 + to the LM324 pin 4 (VCC); **Power 2 - to the GND rail** |
| Sensor output | to pin **A1** of the shield |
| GND | one wire from the circuit's GND rail to a GND pin of the shield |
| Output | AR1 (UART0 TX) goes to Bus 11 of the backbone with a jumper only for H7; GND to Serial GND |

Each Power terminal is its own supply: without the Power 3 - wire the 3.3 V floats and the photodiode
gets no bias (hardware/README.md, "As built"). The circuit as built is R1 = 27 kohm (fixed), C1 = 10 nF,
C2 = 100 nF.

Program: from the repo root on the laptop run `tools/to-board.sh heartbeat` (the tested `firmware/` version).
Run it and save the log with
`docs/testing/scripts/run-on-board.sh heartbeat <test-name>`; stop with Ctrl+C. The log goes to
`docs/testing/results/logs/YYYY-MM-DD-heartbeat-<test-name>.txt`. A log line looks like

    OK        bpm  120.2 STABLE  | signal 0.210..0.460 V threshold 0.310 | sent 123 dropped 0 late 0

Check a log: `python3 docs/testing/scripts/check_log.py heartbeat <log> --set-bpm N [--skip S]`.

## H1. Board alone

**Why.** Shows that the program, the LCD and the log work before any circuit can be blamed.

**Setup.** Board powered, nothing on A1 or AR1. (If the circuit is already connected, cover the photodiode.)

**Steps.**
1. On the laptop: `tools/to-board.sh heartbeat`.
2. Run `docs/testing/scripts/run-on-board.sh heartbeat H1-alone`. Let it run for 30 s.
3. Look at the LCD. Photograph it. It must show `HEARTBEAT` and a state, a BPM (or `--`), `BPM` and a trend word,
   and the strip with the voltage range.
4. Read the log: one line a second, the first lines say `STARTING` (about the first second).
5. Connect the circuit to A1 if it is not yet. Cover the photodiode with tape so no light reaches it. Wait 15 s.
6. The state must read `NO SIGNAL` (the swing is under 0.05 V), BPM `--`, and the `sent` number must stop rising.
7. Press Ctrl+C. The program prints `stopping: sent=... dropped=... late=...` and `stopped cleanly`.

**Record.** Whether the LCD came up, the first state, the state with the sensor covered, `sent` at the start
and end of the covered period, and the last line (`stopped cleanly` or not). Photo `H1-lcd.jpg`.

**Pass if.** Program runs and stops cleanly, LCD shows the screen, log prints every second, covered: NO SIGNAL and `sent` unchanged.

**Write it in** `results/1-heartbeat.md` table H1; log `...-heartbeat-H1-alone.txt`.

## H2. Circuit checks with power on

**Why.** The first bench test (16 Dec) failed because Power 3 - was not on GND and the photodiode might be the wrong way round.

**Setup.** Circuit on the breadboard, supplies set, board not needed yet.

**Steps.**
1. Power off. With the multimeter in diode mode, red probe on HB2 (anode side), black on HB1 (cathode side): it must show about 0.7 V. The other way round it shows overload (OL). If not, turn the photodiode round.
2. Check by eye or with the continuity beep: Power 3 - and Power 2 - both go to the GND rail, and the GND rail goes to the shield's GND.
3. Power on. Multimeter in DC volts, black probe on GND.
4. Red probe on the Power 3 + line at the photodiode: write the voltage (about 3.3 V).
5. Red probe on LM324 pin 4: write the voltage (about 5 V).
6. Red probe on A1: write the voltage in room light. It must be well under 3.3 V (about 0.2 V in room light with the 27 kohm).
7. Cover the photodiode with tape and read A1 again.
8. Power off.

**Record.** The two minus wires on GND (yes/no), diode reading both ways, 3.3 V, 5 V, A1 open and covered.

**Pass if.** Both minus wires on GND, 3.3 V and 5 V within a few percent, diode about 0.7 V one way and OL the other, A1 not stuck at 3.3 V.

**Write it in** table H2.

## H3. Signal at A1 on the scope

**Why.** Shows that the sensor output is a clean 0 to 3.3 V signal that follows the LED (Section 4.1, "DC voltage").

**Setup.** Photodiode on the wrist LED. Baby setup: heartbeat at fixed 120 BPM, square waveform. Scope probe tip on A1, ground clip on GND. Scope: DC coupling, 500 mV/div, 200 ms/div, trigger on the rising edge at mid-level. Probe on x10 and the scope set to x10 as well.

**Steps.**
1. Power on. Let the signal run for 10 s. Photograph the screen: `H3-a1-120.jpg`.
2. Read the low level (LED off) and the high level (LED on) with the cursors. The top of the pulse must stay under 3 V.
3. Measure the period of 5 pulses and divide by 5. Frequency in Hz should be about BPM / 60 (120 BPM is 2 Hz). The setup's beat is about 1 % slower than its label.
4. Change the baby setup to 60 BPM (1 Hz) and then 240 BPM (4 Hz). Repeat step 3 each time, adjusting time/div (500 ms/div and 50 ms/div).
5. Ripple: on the 120 BPM square wave set 10 mV/div (AC coupling) and 100 us/div on a flat part of the wave. The 4.4 kHz ripple (period 227 us) should be small against the pulse height (about 2 % or less).
6. Optional, with the team's agreement: **R1 increase**. The pulses are only about 0.25 V, the detector needs 0.05 V, so the margin is small. Power off. Change R1 to about 100 kohm and C1 to about 15 nF (keeps the time constant near 1.5 ms). Power on, repeat steps 1, 2 and 5. The top must stay under 3 V in room light. Do it only if the team agrees; if the result is worse, put the 27 kohm and the old C1 back. Tell the team so the hardware README and drawing are updated.

**Record.** Low and high level (V), pulse height, frequency at 60, 120, 240 BPM, ripple (mV), and for the optional step R1, C1, low, high, pulse height, ripple.

**Pass if.** DC signal inside 0 to 3.3 V, top under 3 V, frequency matches the set BPM, ripple small.

**Write it in** table H3 (one row per BPM) and the extra row "R1 change".

## H4. BPM accuracy

**Why.** This is the main heartbeat result: the board's BPM against the set BPM (step 6; rubric: heartbeat software 1 point).

**Setup.** Photodiode on the wrist LED, baby setup in fixed BPM. Program on the board (`firmware`).
Make the sensor right first: the log's `signal` range should show a top under 3 V.

**Steps.** For each waveform (square, glitches, rate deviations, ECG) and each BPM (60, 90, 120, 180, 240), 20 runs in all:
1. Set the waveform and the BPM on the baby setup. Wait 5 s.
2. On the laptop run `docs/testing/scripts/run-on-board.sh heartbeat H4-<waveform>-<bpm>`, for example `H4-square-60`.
3. Let it run 40 s, then Ctrl+C.
4. Check: `python3 docs/testing/scripts/check_log.py heartbeat <log file> --set-bpm <bpm>` (the first 10 s are skipped). Copy mean, min, max, error and PASS or FAIL.
5. Look at `late` in the last log line. It must stay near 0.

Then a heartbeat sweep run (select the heartbeat sweep on the baby setup): run `run-on-board.sh heartbeat H4-sweep` for the whole sweep. At 5 moments, read the setup's BPM on the baby screen and the board's BPM in the log or on the LCD, and write both in table H4b.

**Pass if.** In every cell: `check_log.py` prints PASS (|mean - set| of 2 BPM or less, no NO SIGNAL or SEARCHING after the first 10 s). For the sweep, the two BPM differ by 2 or less once steady.

**Write it in** table H4 (the 5 x 4 matrix) and H4b.

## H5. Step response

**Why.** The decision board must know how long the BPM takes to follow a change (Section 5.2: "to be measured"). The board averages the beats of the last 4 s, so a delay is expected.

**Setup.** As H4, square waveform.

**Steps.**
1. Set 60 BPM. Start `run-on-board.sh heartbeat H5-60-to-120`.
2. Wait until the log says `STABLE` for about 20 s. Write the line number (a log line is one second) at the moment you change the setup, then change the setup to 120 BPM.
3. Let it run 40 s more. Ctrl+C.
4. Run `check_log.py heartbeat <log> --set-bpm 120 --skip 0`. It prints `settle`: the first second from which every later reading stays within 2 BPM of 120. Settle time = that second minus the second of your change. Ignore the PASS/FAIL line here: the log also holds the time before the change.
5. Repeat for 120 to 60 (`H5-120-to-60`, `--set-bpm 60`) and 90 to 180 (`H5-90-to-180`, `--set-bpm 180`).

**Record.** Change second, settle second, settle time (s) for each step.

**Pass if.** No limit in the documents: record the numbers. They go to the decision board's settling wait (`TS_REAL`, at most 30 s).

**Write it in** table H5.

## H6. LCD and trend

**Why.** Rubric heartbeat GUI (0.5): BPM matches the setup and the trend is shown.

**Setup.** Square waveform, heartbeat sweep selected on the baby setup, program running with the LCD.

**Steps.**
1. At fixed 60, 120 and 240 BPM photograph the LCD (`H6-lcd-60.jpg`, ...). Compare the whole-number BPM with the setup's.
2. Start the sweep. Film the LCD for the whole sweep (phone, 1 minute at least). The trend word and arrow must say rising while the BPM climbs, falling while it drops and stable when it is steady (rising or falling above 0.6 BPM/s, stable again below 0.3).
3. In the film, look at the strip and the BPM: they should change smoothly, about 4 times a second (every 250 ms). Count the BPM updates in 10 s of the film: about 40.
4. Write the trend words you saw in the log (`check_log.py` lists them).

**Pass if.** BPM within 2 of the setup, trend word right at each stage, updates every 250 ms (about 40 in 10 s).

**Write it in** table H6; photos `H6-*.jpg`, video `H6-sweep.mp4` in `results/photos/`.

## H7. Output on AR1 / Bus 11

**Why.** The decision board reads the BPM as text on Bus 11 (Table 3.5-1).

**Setup.** Program running with the circuit giving a steady BPM (120, square). Probe on AR1 (or Bus 11 with the jumper AR1 to Bus 11), ground clip on GND. Scope: DC, 1 V/div. Trigger on the falling edge at 1.5 V, single. A logic analyzer on the same pin, UART 9600 baud 8N1, also works.

**Steps.**
1. Idle level: the line sits high. Read it (about 3.3 V; at least 2.0 V).
2. Time base 2 ms/div. Take a single capture of one message. Photograph it: `H7-message.jpg`. A message is 10 characters of 10 bits, about 10.4 ms. With the logic analyzer decode it: `120.00226` plus a newline (the digits vary).
3. Zoom on one bit: 104 us (500 us/div or smaller).
4. Time base 20 ms/div, normal trigger: messages start every 100 ms. Measure from one start to the next.
5. Cover the photodiode. After about 3 s no more messages must appear on AR1 (and `sent` in the log stays the same). Uncover: they return.

**Record.** High level, bit time, message length, message spacing, decoded text, nothing when covered (yes/no).

**Pass if.** Text `%.5f\n` format, 104 us bit, 100 ms spacing, nothing while covered, high at least 2.0 V.

**Write it in** table H7.

## H8. ECG bonus items

**Why.** Four rubric bonus lines of 0.5 each: scaled to 0 to 3.3 V on a scope, sampling rate justified, 1.5 s on the LCD, R-R plot over the run.

**Setup.** Baby setup on the ECG waveform, 120 BPM, then also 60 and 240. Probe on A1.

**Steps.**
1. Scope on A1, DC, 500 mV/div, 100 ms/div. Photograph the ECG shape (`H8-ecg-a1.jpg`). Read the lowest and highest point: both must be inside 0 to 3.3 V, with no flat top. At 240 BPM the R wave is about 5 ms wide: check that it still shows (50 ms/div).
2. LCD in the live view: photograph it with the ECG strip (`H8-lcd-strip.jpg`). The strip shows the last 1.5 s with a tick at each beat. Compare it with the scope.
3. Sampling rate: the program samples at 1 kHz (5 readings on a 5 ms R wave) and the circuit's low-pass (R1 and C1) removes the 4.4 kHz LED PWM. The justification is the module README, "Why 1 kHz (ECG bonus)". Check in the log that `late` stays at or near 0 (samples on time).
4. R-R plot: select ECG with the heartbeat sweep (or a rate-deviation waveform) on the baby setup. Press **BTN1** on the board (clears the plot and `rr.csv`). Run `run-on-board.sh heartbeat H8-rr` for at least 2 minutes. Press **BTN0**: the LCD switches to `R-R INTERVAL` with ms and time axes. Photograph it (`H8-rr-plot.jpg`). BTN0 again returns to the live view.
5. Stop with Ctrl+C. The script saves `rr.csv` next to the log as `...-H8-rr-rr.csv`. Open it: the first line is `time_s,rr_ms`, then one line per beat.

**Pass if.** A1 inside 0 to 3.3 V; strip shows 1.5 s; plot has both axes labelled and scaled to the data; `rr.csv` covers the whole run (last time near the run length).

**Write it in** table H8.

## If it fails

1. **A1 sits at 3.3 V or always high.** Photodiode the wrong way round, or R1 too big for the room light (a 1 Mohm trimmer did this), or too much light on the sensor. Redo H2.
2. **Nothing on A1 or the signal is flat (NO SIGNAL).** Power 3 - or Power 2 - not on GND, photodiode not on the LED, or the swing is under 0.05 V (the detector needs it). Move the photodiode onto the LED; consider the R1 increase (H3 step 6).
3. **SEARCHING or wrong BPM.** The top is above 3 V (clipping), or the pulses are very small, or room light changes. Cover the sensor from room light, check the `signal` range in the log.
4. **`late` keeps climbing.** The board is busy: another program is still running (`sudo killall main`, run again) or the board is overloaded.
5. **LCD blank.** The font file is missing (the program prints `font file not found: running without display`) or the LCD cable is loose.
6. **Nothing on AR1 / Bus 11.** No BPM yet (nothing is sent while there is none), the jumper is on the wrong Bus, or GND is not connected to Serial GND.
7. **BPM about 1 % off from the label.** Expected: the program corrects for the setup's 1 % slower beat. Larger errors are real: note them.
