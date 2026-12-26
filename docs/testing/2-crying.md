# 2. Crying (sound) module: bench test

This tests the crying board: the microphone circuit, the program that turns the sound into a loudness
in percent, the LCD, and the message on AR1 (Bus 12). It gives the results for Section 4.2 and for
Section 5 (5.1 steps 1, 3 and 6; 5.3 Loudness). Before you start, read
[0-before-you-start.md](0-before-you-start.md): it explains how to put a program on a board, how to
save logs and where the results go. Write every number in
[results/2-crying.md](results/2-crying.md).

## Pass criteria at a glance

| Test | What | Pass if | Source |
|---|---|---|---|
| C1 | Board alone, nothing plugged in | LCD shows FAULT and "-- %"; log says `state=FAULT`; `sent` does not grow | module README "What happens with bad input" |
| C2 | Circuit, DC checks | VB 6 V; A0 1.4 to 1.65 V; 12 V and 3.3 V correct; every Power − on GND | hardware README "As built", "What to see on the scope" |
| C3 | Gain, amplitude sweep at 100 % | Pin 6: 6 to 7 V peak to peak, no flat tops (at least 1 V for demo 1); A0 about 1.3 V peak to peak, never touching 0 V or 3.3 V; no SATURATED | hardware README "Setting the gain"; docs/test-readings.md 4.2; docs/specs/demo-rubric.md demo 1 |
| C4 | Microphone level (optional) | mV RMS and peak to peak written down; main frequencies inside 300 Hz to 3.5 kHz | docs/test-readings.md 4.2 |
| C5 | Loudness accuracy, 10 to 100 % | Board % within 5 % of the baby screen at every step; no SATURATED | docs/section-5-draft.md 5.1 step 6; docs/test-readings.md 4.2 |
| C6 | Noise, baby quiet | Board at 10 % or less all the time; rms loud / rms quiet at least 20 | docs/section-5-draft.md 5.5; hardware README "As built" |
| C7 | Trend and LCD | RISING, FALLING, STABLE follow the sweep; LCD shows % with one decimal, bar and state | module README "Trend"; rubric Sound GUI |
| C8 | Output on AR1 / Bus 12 | Text `%.5f\n`, 9600 baud (bit 104 µs), message about 10 ms long, one every 50 ms, high level at least 2.0 V | docs/section-5-draft.md 5.1 step 3 and 5.3; docs/test-readings.md 4.2 |

Two documents give slightly different numbers for the microphone: test-readings.md says 0.3 to 3 mV
RMS, the hardware README calculates 2.9 to 29 mV peak to peak. C4 only records what you measure, so
this does not change the pass result.

## Equipment

- PYNQ-Z2 with the Arduino shield, the laptop, and the crying circuit on its breadboard (proposal A,
  as built on 16 December).
- Bench supply with Power 1 (12 V) and Power 3 (3.3 V) terminals, or the course's equivalent.
- Multimeter, oscilloscope with two probes, a USB cable.
- The course's baby setup with the microphone (DM-250) and its screen. Selecting amplitude sweep,
  the loudness percentage and "quiet" on the baby setup: ask a TA if you cannot find the controls.
- Jumper wires; a small screwdriver for RV1; a phone for LCD photos.
- Optional: a second PYNQ for the link check (C8, last part).

## Setup and wiring

1. Power off. Check that all Power terminals you use have their **minus (−) wired to the GND rail**.
   Each Power terminal floats without it (the heartbeat board's 3.3 V read 0.3 V for this reason).
2. Supplies: **Power 1 + = 12 V** to the 12 V rail. **Power 3 + = 3.3 V** (not 5 V) to the 3.3 V rail.
   Power 1 − and Power 3 − to the GND rails. Set the voltages with no circuit attached if you can.
3. Circuit GND rail to a GND pin on the PYNQ. Circuit output `A0` (the wire from C3 and RS) to the
   PYNQ pin **A0**.
4. Microphone to the screw terminals `Mic +` and `Mic −`.
5. Pin AR1 on the PYNQ is the output (the shield does not pass A-pin outputs). For C8, put a wire from AR1
   to the Bus 12 slot, and GND to Serial GND, as in `integration/README.md`. For C1 to C7 leave AR1 free.
6. RV1: note where it is now (its direction is written in the results). On the built board,
   **counterclockwise = more gain**.
7. Program: from the repo root on the laptop, `tools/to-board.sh crying` (the tested firmware
   version). If the team wants the one-file version for the demo, repeat the whole procedure once
   with `SRC=simple tools/to-board.sh crying` after firmware/ passed. Write which one you used in
   the header of the result sheet, with the commit (`git rev-parse --short HEAD`).
8. Run and save a log: `docs/testing/scripts/run-on-board.sh crying <test-name>`; stop with Ctrl+C.
   The log is saved in `docs/testing/results/logs/`.
   The program prints one line per second, for example:
   `state=OK pct= 54.55 | rms=0.3001V baseline=0.5501V | raw 1.130..2.010V | sent=220 dropped=0 slow=0 | trend=STABLE +0.10%/s`

## C1. Board alone: nothing plugged in

**Why.** The program must not send a value when there is no signal. Section 5.1 step 1.

**Setup.** Power off. The circuit unplugged from A0 (the A0 pin free, no wire on it). Nothing on AR1.

**Steps.**
1. Power the PYNQ, wait for it to start, log in.
2. Run `docs/testing/scripts/run-on-board.sh crying C1-alone`.
3. Wait 15 seconds and watch the LCD and the log.
4. Take a photo of the LCD: `results/photos/C1-lcd-fault.jpg`.
5. Stop with Ctrl+C. The program should print "stopped cleanly".

**Record.** The state on the LCD and in the log; the line "STATE ..." on the LCD; whether `sent`
stops growing after the first seconds.

**Pass if.** After about 1 s the state is `FAULT` (it may show STARTING first), the LCD shows
"-- %" and the log shows `state=FAULT`, and `sent` stays the same from second to second.
Nothing is sent. (A free pin may float and read noise; if the state is never FAULT, ground A0 with a
wire and run again, and write that down.)

**Write it in:** results/2-crying.md table C1. Log: `...-crying-C1-alone.txt`.

## C2. Circuit, DC checks

**Why.** A wrong supply or a missing minus wire gives no signal, and the problem looks like a
software problem. Section 4.2.

**Setup.** Circuit powered (12 V and 3.3 V), baby quiet, PYNQ on or off (it does not matter).
Multimeter on DC volts, black probe on the GND rail.

**Steps.**
1. Measure Power 1 + to GND (12 V rail): about 12 V.
2. Measure Power 3 + to GND (3.3 V rail): 3.3 V. If it reads about 0.3 V, the Power 3 − wire is missing.
3. Measure VB (the junction of R1 and R2, left rail): 6 V.
4. Measure U1 pin 6 (the amplifier output) in DC: about 6 V.
5. Measure A0 (at the PYNQ pin, with the PYNQ connected): 1.4 to 1.65 V.
6. Power off. With the multimeter on continuity, check Power 1 − and Power 3 − to the GND rails
   (beep) and the GND rail to a GND pin on the PYNQ (beep).

**Record.** Every value, in volts, two decimals.

**Pass if.** 12 V rail 11.5 to 12.5 V; 3.3 V rail 3.2 to 3.4 V; VB 5.8 to 6.2 V; pin 6 5 to 7 V;
A0 1.4 to 1.65 V; all three continuity checks beep. (The limits around the nominal values are ours;
the nominal values come from the hardware README.)

**Write it in:** table C2.

## C3. Setting the gain: amplitude sweep at 100 %

**Why.** The loudest cry must fill the amplifier without clipping, so the percentage is right at
every level. Demo 1 needs at least 1 V peak to peak. Section 4.2, amplifier output.

**Setup.** Scope probe 1 on pin 6 of U1 (the `OUT`), **AC coupled**, ground clip on the GND rail.
Start with 1 V/div and 2 ms/div. Probe 2 will go on A0 later.

**Steps.**
1. Turn RV1 clockwise to its minimum gain (gain 1). Pin 6 is nearly flat.
2. On the baby setup, select the **amplitude sweep** and set it to **100 %**, the loudest cry (select it on
   the baby setup; ask a TA if you cannot find it).
3. Turn RV1 counterclockwise slowly until the loudest peaks on pin 6 are **6 to 7 V peak to peak**
   and not flat on top or bottom. The limit is about 9 V peak to peak; a flat top means clipping.
   Use the scope's Measure function (Pk-Pk), or read the screen.
4. If you cannot reach 1 V peak to peak with RV1 at its end, stop and tell the team (circuits B or C
   are the next step; do not change the circuit alone).
5. Take a photo or screenshot of pin 6 at 100 %: `results/photos/C3-pin6-100pct.jpg`.
6. Move probe 1 to A0, **DC coupled**, 50 to 200 mV/div (A0 carries about a quarter of pin 6). Read
   the lowest point, the highest point and the peak to peak. Photo: `results/photos/C3-a0-100pct.jpg`.
7. Do not turn RV1 again after this step. Note its position (a drawing or "turns from the end").
8. With the program on the board (see "Setup and wiring"), run `run-on-board.sh crying C3-gain` with the baby at
   100 % and let it run 20 seconds. Then run `python3 docs/testing/scripts/check_log.py crying <log> --set-pct 100`.
   The `raw` range should be about 1 to 2.3 V.
9. Check the scope on pin 6 once more at 10 % in the sweep: record peak to peak.

**Record.** Pin 6 peak to peak at 100 % and 10 %; flat tops yes/no; RV1 position and direction;
A0 lowest, highest and peak to peak; the `raw` range from the log; whether SATURATED appears.

**Pass if.** Pin 6 is 6 to 7 V peak to peak at 100 % (at least 1 V for demo 1) with no flat tops;
pin 6 DC level 6 V; A0 about 1.3 V peak to peak, lowest point above 0.1 V and highest below 3.0 V;
the log has no SATURATED.

**Write it in:** table C3. Log: `...-crying-C3-gain.txt`.

## C4. Microphone level (optional, if the probes reach it)

**Why.** It checks the first stage. Section 4.2, microphone output.

**Setup.** Scope probe across `Mic +` and `Mic −` (probe tip on `Mic +`, ground clip on `Mic −`; do not put
the ground clip on the circuit's GND). **AC coupled**, 1 to 5 mV/div. The microphone stays connected.
If you cannot probe it without a noisy picture, skip C4 and write "skipped" in the sheet.

**Steps.**
1. Baby quiet: read mV RMS and peak to peak.
2. Amplitude sweep at 10 %, 50 % and 100 %: read mV RMS and peak to peak at each level.
3. At 100 % switch on the scope's FFT (about 0 to 5 kHz). Write down the strongest frequencies. Photo:
   `results/photos/C4-fft-100pct.jpg`.

**Record.** mV RMS and peak to peak at each level; the main frequencies.

**Pass if.** The strongest frequencies are inside 300 Hz to 3.5 kHz. The mV values are only recorded
(the expected range is 0.3 to 3 mV RMS).

**Write it in:** table C4.

## C5. Loudness accuracy: sweep 10 to 100 %

**Why.** The board's percentage must match the baby screen. Section 5.1 step 6; Section 4.2 "Crying volume".

**Setup.** C3 done (gain set; RV1 not touched). Scope not needed. LCD on, laptop connected.

**Steps.**
1. On the baby setup, select the **amplitude sweep** and set it to **100 %**. **Start the program while the
   baby cries at 100 %.** The program takes the loudest level it holds for 500 ms as 100 %: if it starts
   when the baby is calm, it calls that calm level 100 %.
2. Run `docs/testing/scripts/run-on-board.sh crying C5-100pct`. Wait about 10 s, so `baseline` has
   settled (the log shows `baseline=`). Do not stop the program from now on until step 5.
3. For each level 100, 90, 80, ... 10 %: set the baby to that level, wait **15 seconds**, and write in the
   table the baby screen's value and the time on the clock. (Do not restart the program between levels.)
4. Look at the LCD at each level; photograph it at 100, 50 and 10 %: `results/photos/C5-lcd-<level>pct.jpg`.
5. Stop with Ctrl+C. The log holds the whole sweep, one line per second. To find each level in it,
   run `python3 docs/testing/scripts/check_log.py crying <log> --list`: it prints every second with
   its %, so you see where the level steps down. For each level take its seconds, leave out the first
   5 after the change, and check that part:
   `python3 docs/testing/scripts/check_log.py crying <log> --set-pct <level> --skip <first> --to <last>`.
   The script prints mean, min, max, the error against the level, and PASS or FAIL. Write the
   seconds you used in the table too.
6. Write the numbers in the C5 sweep table of the results sheet.

**Record.** For every level: set % (the baby screen), board mean, min, max, error, PASS or FAIL, log file name.

**Pass if.** At every level the board's mean is within 5 % of the baby screen's value, and the log has no
`SATURATED`. The board never shows below 10 % (it raises 5 to 10 % to 10 %), so the 10 % step can read a
little high: write it down; the criterion still applies.

**Write it in:** the C5 sweep table.

## C6. Noise: baby quiet

**Why.** The setup's motors and electronics put spikes on the signal (about 10 a second, seen on the
16 December video). If the board reads loud when the baby is quiet, the stress calculation is wrong.
Section 5.5, "Noise on the microphone".

**Setup.** Baby setup on, crying **off** (quiet), motors running as in a normal run. Scope on pin 6, AC coupled.
Program running. RV1 untouched since C3.

**Steps.**
1. With the baby quiet, run `run-on-board.sh crying C6-quiet` for 60 seconds. Stop. Check:
   `python3 docs/testing/scripts/check_log.py crying <log> --quiet`.
   Note: the program must have seen the baby loud before (baseline); if you start it with the baby
   quiet, the percentage is meaningless. So run it first with the baby at 100 % for 10 s, then switch the baby
   to quiet and keep the program running, and use the log lines after the switch (`--skip 10`).
2. Note the `rms` (volts) in the log with the baby quiet (`rms_quiet`) and with the baby at 100 %
   (`rms_loud`, from the C5 log, 100 % part). Calculate rms_loud / rms_quiet.
3. On the scope, pin 6, AC coupled: take a photo with the baby quiet and one with the baby at 100 %:
   `results/photos/C6-pin6-quiet.jpg`, `results/photos/C6-pin6-100pct.jpg`.

**Record.** Highest board % with the baby quiet; rms quiet and rms loud in volts; the ratio.

**Pass if.** The board reads 10 % or less all the time (check_log.py crying --quiet says PASS) **and**
rms_loud / rms_quiet is at least 20 (hardware README: 20 or more is fine, under 10 is too noisy;
between 10 and 20, write it down and ask the team).

**If it fails.** Build the two parts suggested on 16 December, one at a time, and repeat C6 and C3 after
each (the gain may need re-setting): **CF 470 pF** (code "471", not "47") across RV1, and **CB 22 µF**
electrolytic next to C4 with + on 12 V (rated 16 V or more). Ask the team before you change the circuit.

**Write it in:** table C6.

## C7. Trend and LCD

**Why.** The Sound GUI needs the loudness and its trend on the LCD (rubric, Sound GUI 0.5 point).

**Setup.** As C5. The trend needs 6 s of data and a slope of at least 1.5 % per second to say RISING
or FALLING; it is STABLE under 0.7 % per second.

**Steps.**
1. Program running, baby at 100 % (started as in C5 step 1). Wait 10 s: trend STABLE.
2. Go down fast: 100 → 50 → 10 % within about 10 seconds (or select a falling sweep on the baby setup).
   Watch for FALLING on the LCD; photo: `results/photos/C7-falling.jpg`.
3. Hold 10 % for 10 s: trend back to STABLE.
4. Go up fast: 10 → 50 → 100 % within about 10 seconds. Watch for RISING; photo `results/photos/C7-rising.jpg`.
5. Take one photo of the LCD in the steady state: `results/photos/C7-stable.jpg`.
6. Stop and check the log for the trend words (`check_log.py crying <log> --set-pct 100` lists them).
7. Look at the LCD: first line "CRYING VOLUME", second the percent with one decimal and the trend, then a bar, then
   `STATE`, `base ... now ...`, and `tx ... drop ... slow ...`.

**Record.** The trend words seen, and whether each followed the sweep; what the LCD shows.

**Pass if.** RISING appears while the level rises, FALLING while it falls, STABLE when it holds; the LCD
shows the percent, the trend, a bar and the state; the colour is green in OK.

**Write it in:** table C7. Log: `...-crying-C7-trend.txt` (use `run-on-board.sh crying C7-trend`).

## C8. Output on AR1 / Bus 12

**Why.** This is also the check that an A pin can work as an output on our shield (GAPS.md item 1; the
course says A0 to A5 are inputs only). Section 5.1 step 3, Section 5.3 "Loudness".

**Setup.** The program running, baby at about 50 %. Scope probe on **AR1** (or Bus 12), ground clip on GND.
Trigger on the falling edge (the line is idle high), 5 ms/div for a message, 50 µs/div for a bit. Use
single trigger to stop a message.

**Steps.**
1. Look at AR1. If the line is flat, silent: check the jumper is on AR1 (not A1) and that the board runs the
   AR1 version (`CRY_TX_PIN` at the top of `main.c` is `IO_AR1`). Still silent: **stop and tell the team.**
2. Measure the high level of the line (at least 2.0 V; the receivers' threshold). Photo: `results/photos/C8-a1-message.jpg`.
3. Measure one bit (the narrowest pulse): 104 µs (9600 baud).
4. Measure the length of one message: about 10 ms (10 bytes at 9600 baud, for a value like `100.00000\n`).
5. Measure the time from one message to the next: 50 ms.
6. If your scope decodes UART, set 9600 baud, 8 data bits, no parity: the text should read like `54.55000` and
   a newline. If not, the bit pattern of the first byte is enough.
7. Optional link check with a second board: put `examples/receiver_test` on it (copy `applications/template`,
   then `main.c`, `volume_link.c` and `volume_link.h` into it, as written in its main.c), connect it through the backbone:
   crying AR1 → Bus 12, Bus 12 → A1 of the second board, both GND → Serial GND. Run it. It prints `last=... valid=... bad_lines=... stale_episodes=...` once a second.
   `valid` must climb by about 20 each second, `bad_lines` and `stale_episodes` stay 0.

**Record.** Whether AR1 shows a signal; high level in V; bit time in µs; message length in ms; interval in
ms; the decoded text; for the optional check: valid, bad_lines, stale_episodes.

**Pass if.** Text `%.5f\n`, 9600 baud (bit 104 µs), message about 10 ms, one every 50 ms, high level at
least 2.0 V. For the optional check: valid climbs, bad_lines 0.

**Write it in:** table C8.

## If it fails

1. **Nothing at A0 / flat A0:** check C3 (47 pF disc instead of 1.5 µF at C3 was the first fault), then the Power 3 − wire
   and 3.3 V (C2). RV1 at its end gives gain 1: counterclockwise is more gain on the built board.
2. **Pin 6 at a rail (almost 12 V or 0 V) at once:** a jumper across CG gives a DC gain of 440. Take it out.
3. **Flat tops on pin 6:** too much gain. Turn RV1 back (clockwise) until the tops are round.
4. **SATURATED in the log:** A0 wrong bias or wiring. Check R4 and R5 and C3, and that RV1 is not too high.
5. **Board % wrong after a good circuit:** the program was started with the baby calm. Restart it with the baby at 100 %.
6. **Noisy when the baby is quiet (C6):** CF 470 pF across RV1 and CB 22 µF on 12 V; also check the
   ground of the microphone cable and C4 (100 nF, close to the chip) for a steady 50 Hz.
7. **AR1 silent:** see C8 step 1. Stop and tell the team.
