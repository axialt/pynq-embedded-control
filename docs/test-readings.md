# Readings to take for Sections 4 and 5 of the design document

Sections 4 and 5 ask, for every signal: **A** the test set-up, **B** the results, **C** why the
result meets the specification. The specifications are the ones in Sections 1 to 3 of
`design-document/RYB33_Design_Document_v3.0.docx`. This list says what to measure for each signal
so that B has every number the specification names.

**Saving logs.** The boards start their program at boot, so its printed output is not visible.
Stop it and run it by hand while saving what it prints:

```sh
sudo killall main
cd ~/libpynq-5EWC0-2023-v0.2.6/applications/<module>
./main | tee test1.txt
```

Take a photo of the screen or the scope for every reading: those become the figures.

## 4.1 Heartbeat

| Signal | How | Record (specification) |
|---|---|---|
| Light pulses (input) | Baby at 60, 120 and 240 BPM, each waveform: square, glitches, rate deviations, ECG. Optional: phone lux app at the sensor | Lux with the LED on and with it off (the spec says "to be measured"); blink rate 1 to 4 Hz |
| DC voltage (sensor output, pin A1) | Scope, DC coupled | Voltage with the LED on and off, inside 0 to 3.3 V; frequency matches the set BPM |
| Heart rate (internal) | Set 60, 90, 120, 180 and 240 BPM with each waveform; read the log | Set BPM next to measured BPM, and the error; seconds until steady after a step change (it uses the last 4 s) |
| LCD | Photo at each BPM, and a short video | Whole-number BPM, state, up / same / down arrow; updates every 250 ms |
| Heart rate out (AR1, Bus 11) | Scope or logic analyzer, UART decode at 9600 baud | Text such as `72.00000\n`; one bit 104 µs; one message about 10 ms; one message every 100 ms; nothing sent while the sensor is covered |

## 4.2 Crying

| Signal | How | Record (specification) |
|---|---|---|
| Microphone output | Scope across tip and sleeve, AC coupled; baby sweep at 10, 50 and 100 %, and quiet; scope FFT. Optional: SPL app at the microphone | mV RMS and peak to peak at each level (spec 0.3 to 3 mV RMS); main frequencies inside 300 Hz to 3.5 kHz |
| Amplifier output (pin 6) | Scope AC coupled, sweep at 10 and 100 % | Peak to peak: 6 to 7 V at 100 % with no flat tops (demo 1 needs at least 1 V); DC level 6 V |
| A0 | Scope DC coupled | DC 1.4 to 1.65 V; about 1.3 V peak to peak at 100 %; lowest point above 0.1 V, highest below 3.0 V |
| Crying volume (internal) | Sweep 10 to 100 % in steps of 10 %; read the log (`rms`, `baseline`, %) | Set % next to the board's %; covers 10 to 100; no SATURATED warning |
| Crying volume out (AR1, Bus 12) | Scope or logic analyzer, UART decode | Text `%.5f\n`; about 10 ms per message; one message every 50 ms; one bit 104 µs |
| LCD | Photo before the first reading and at each step | Calibration status first, then the % with one decimal and a bar |

## 4.3 Decision Making

| Signal | How | Record (specification) |
|---|---|---|
| Heart rate in (A0) | Test board sends 60, 150, 240, then 250 and 260, then 0 | Value on the LCD; 250 shows as 240 (rounded to the edge); 0 and 260 are ignored; at least 10 values a second arrive |
| Crying volume in (A2) | Test board sends 10, 50, 100, then 105, then 0 and 130 | Same: 105 shows as 100; 0 and 130 are ignored |
| Stress (internal) | Log during a run | Stress % once a second, inside 10 to 100, matching the K level shown |
| Frequency region out (AR1, Bus 13) and Amplitude region out (AR3, Bus 14) | Logic analyzer, decode during a run | Byte value 1 to 5, 5 at the start, one byte every 100 ms; from the log, every change is one step |
| The whole decision | Demo mode (switch 0 up), a few runs | The `DONE` line of each run: time, moves, panics |

## 4.4 Motor drivers

| Signal | How | Record (specification) |
|---|---|---|
| Frequency and Amplitude region in (A0, A2) | Test board sends 1 to 5, then 0, 6 and `x`; a new value once, then twice; then unplug the wire | LCD region for each byte; wrong bytes ignored; a new region is taken only after it arrives twice; "LINK LOST, HOLDING" shown and the last region kept |
| PWM frequency and PWM amplitude out | Scope at AR10 / AR11 (0 to 3.3 V) and at the cradle (0 to 12 V), regions 1 to 5 | Duty 5, 20, 40, 60 and 80 %, never above 85 %; 1 kHz (period 1 ms); high level in V; rise and fall time |
| Current | Multimeter in series, or the voltage across a shunt, at region 5 | Amps, at least 0.8 A per signal |
| Cradle | Watch it at each region | Rocking speed and stroke follow the region; the red emergency light stays off |

## 5 System (the same procedure as the final demo)

**Set-up:** all four boards on the backbone, baby setup in normal mode, start at K9 (F5 A5), no
touching after the start, stopwatch running, every board's output logged.

**Record for each run (3 to 5 runs):**

- Time to K1, which must be under 10 minutes: from the `DONE` line and the stopwatch.
- Every change: time, F, A, K, BPM and crying %, from the decision log, as a table or a plot.
- Number of panics and moves.
- The region on the motor LCD matches what the decision board sends, and the cradle follows it.
- One scope picture of each Bus (11 to 14) during the run, matching Table 3.5-1.
- The red light never comes on; the motor LCD never shows an error or "LINK LOST".
