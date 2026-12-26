# Test procedure 4: Decision making

This tests the decision board: the demo mode, the two inputs (heart rate, crying), the two outputs
(F and A region bytes) and a first run on a sender board. It feeds Section 4.3 of the design
document and, for the full run, Section 5. Read [0-before-you-start.md](0-before-you-start.md)
first (equipment, putting a program on a board, saving logs, the sender board). The module is
`submodules/decision-making`.

Results go in [results/4-decision-making.md](results/4-decision-making.md). Never write a number
there that you did not measure.

**Put the current firmware on the board first.** The fix of 7 December (a thread that empties the
UARTs every millisecond) is not on the boards yet. From the repo root on the laptop:

```sh
tools/to-board.sh decision-making
```

## Pass criteria at a glance

| Test | What | Pass if | Source |
|---|---|---|---|
| D1 | Demo mode alone, Figure 4 matrix | `DONE` line in under 10:00, no ERROR; LCD shows the status, the crying level and the BPM range | rubric (docs/specs/demo-rubric.md, decision GUI and calming); docs/test-readings.md 4.3, last row |
| D1 | Every move one step | `check_log.py` reports no non-adjacent move that a panic does not explain | docs/section-5-draft.md 5.4 C |
| D2 | Heart rate in (A0) | 60, 150, 240 shown; 250 shown as 240; 0 and 260 ignored; `1 off` gives HEART RATE FAULT after 3 s and it goes away when the value returns | docs/test-readings.md 4.3 |
| D3 | Crying in (A2) | 10, 50, 100 shown; 105 shown as 100; 0 and 130 ignored; `2 off` gives WARNING crying fault | docs/test-readings.md 4.3 |
| D4 | Outputs AR1 (Bus 13), AR3 (Bus 14) | 9600 baud frames, one byte every 100 ms, value 5 at the start, high level at least 2.0 V | docs/section-5-draft.md 5.1 step 3 and 5.3; docs/test-readings.md 4.3 |
| D5 | Smoke test with falling BPM | Moves happen and the bytes change. Not a pass or fail on calming | this page |
| D6 | Heartbeat delay (GAPS item 5) | Measured in the system test | [5-system.md](5-system.md) |

Where documents differ: the 10-minute limit is the rubric's; the rubric says "at rest in under
10 minutes", the log's `DONE` line is the time we use.

## Equipment

- The decision board (PYNQ-Z2) with LCD, its power and the laptop link (see 0-before-you-start.md).
- A second PYNQ-Z2 as the sender board (program `tests/sender` of the communication module).
- Scope with two probes, or a logic analyzer (D4). A multimeter.
- Jumper wires (male to male), several; the backbone with Bus 11 to 14 if you have it.

## Setup and wiring

The decision board pins (from `firmware/decision_making.c`):

| Pin | Function | Backbone line |
|---|---|---|
| A0 | UART0 RX: heart rate in | Bus 11 |
| A2 | UART1 RX: crying in | Bus 12 |
| AR1 | UART0 TX: F region out | Bus 13 |
| AR3 | UART1 TX: A region out | Bus 14 |

Switches and buttons: SW0 up at the start = demo mode (a simulated baby, Ts 8 s, nothing is sent
and nothing is read). SW1 up as well = a random matrix instead of the Figure 4 matrix. SW0 down =
normal mode (reads and sends). The switches are read **once, when the program starts**: set them
before you start the program. BTN3 stops the program.

For D2, D3 and D5 (normal mode) with the sender board:

1. Sender AR1 -> Bus 11, sender AR3 -> Bus 12.
2. Decision board: Bus 11 -> A0, Bus 12 -> A2. (Without a backbone, on the bench only, a wire
   from sender AR1 to decision A0 and from sender AR3 to decision A2 does the same. The demo must
   use the backbone: the course allows no wires from board to board.)
3. Sender GND -> decision GND, and both to Serial GND of the backbone.
4. Start the sender in text mode: `./main text` (see 0-before-you-start.md), nothing is sent until
   you give it a value.

For D4 the decision board is alone; the scope goes on its outputs.

Every board that shares a wire must share GND. Power both boards before you connect signal wires.

## D1. Demo mode alone

**Why.** Shows that the algorithm walks the matrix to F1 A1 by itself. This is the rubric's
"calming" item and the GUI item (navigation status, crying level, BPM range).

**Setup.** Decision board alone, no wires. SW0 up, SW1 down.

**Steps.**

1. Laptop, repo root: `docs/testing/scripts/run-on-board.sh decision-making D1-figure4`
   (SW0 must be up *before* this, the program reads it at start).
2. The first log line says `DEMO mode, Figure 4 matrix, Ts = 8 s`. Check it.
3. Photograph the LCD about 30 s after the start, and again near the end. It shows these lines:
   `STATUS` (SETTLING, JUDGING, ...), `LAST` (BETTER, SAME, ...), `CELL F.. A.. K..`, `STRESS`,
   `HEART .. BPM`, `K.. range .. - .. BPM`, `CRYING .. %`, `MOVES .. PANICS ..`, `TIME mm:ss`.
   Check that every one is there and changes while it runs. Save as
   `results/photos/D1-lcd-running.jpg` and `D1-lcd-done.jpg`.
4. Note the stopwatch time when the log prints the `DONE:` line. The LCD STATUS turns green (DONE)
   and TIME stops.
5. Stop with BTN3 or Ctrl+C.
6. Check the log:
   `python3 docs/testing/scripts/check_log.py decision docs/testing/results/logs/<the D1 log>`
   Copy its numbers into table D1. Add `--plot D1.png` if matplotlib is installed.
7. Repeat steps 1 to 6 three times with SW1 up (random matrix), test names `D1-random1`,
   `D1-random2`, `D1-random3`. The first log line must now say `random matrix`. Switch the board
   off and on, or restart the program, between runs: each run starts at F5 A5, K9.

**Expected (from the laptop; same code, Ts 8 s, baby rate 0.7, 17 Dec).** Figure 4: about 2:30
(146 s), 16 moves, 0 panics. Random matrices (300 tried): 1:38 to 2:30, 8 to 16 moves, 0 panics.
On the board the numbers differ a little (the demo baby has noise). For comparison, the real-mode
simulation with Ts 30 s: Figure 4 takes 248 s with 16 moves (README, "Tests"). 8 moves is the
shortest possible path (K9 to K1).

**What to record.** DONE time, moves, panics, ERROR lines, the LCD lines that were readable,
non-adjacent moves.

**Pass if.** `DONE` in under 10:00 in every run, no ERROR line, the LCD shows status, crying level
and BPM range, and no non-adjacent move unless a panic explains it.

**Write it in** results/4-decision-making.md table D1. Logs: `results/logs/YYYY-MM-DD-decision-making-D1-*.txt`.

## D2. Heart rate input (A0, Bus 11)

**Why.** Shows that the board reads the text numbers, shows them, holds a value a little past the
range edge and ignores nonsense.

**What the code does** (`decide.c`, `input_byte`). The range is 60 to 240 BPM. A value up to 10 %
of the range past an edge (18 BPM) is held at the edge: **42 to 258 are accepted**, below 42 or
above 258 is dropped. So 250 shows as 240, 260 is dropped, 0 is dropped, 45 would show as 60.
A dropped value does not change the LCD: it keeps the last good one. The board takes the median of
each second's values. If no valid value arrives for 3 seconds in a row, STATUS shows ERROR and the
bottom line shows `ERROR HEART RATE FAULT`; the cell is kept. When valid values come back, the
fault clears by itself.

**Setup.** Normal mode: SW0 down, SW1 down. Wiring as above. Sender in text mode.

**Steps.**

1. Run `docs/testing/scripts/run-on-board.sh decision-making D2-heart-rate` on the decision board.
2. On the sender, type `2 30` (crying input alive, so no crying warning). Then `1 60`.
3. Wait 5 s. Read the LCD: `HEART   60 BPM`. Photo `D2-60.jpg`.
4. Type `1 150`, wait 5 s, read: 150. Then `1 240`, wait 5 s: 240.
5. Type `1 250`, wait 5 s. Expected: the LCD shows **240**.
6. Type `1 once 260` (one single 260, then the sender goes back to 250). Expected: no change, no
   error.
7. Type `1 once 0`. Expected: no change, no error. Dropped values are not shown: the display stays
   at 240.
8. Type `1 off`. Count seconds. Expected: after 3 s STATUS ERROR and `ERROR HEART RATE FAULT`
   (red, bottom line). Photo `D2-fault.jpg`. The log line ends with `ERROR: HEART RATE FAULT`.
9. Type `1 on`. Expected: within about 2 s the fault disappears and STATUS goes back to what it
   was. Write down how long it took.
10. Optional, the same as one file: on the sender, `./main text < d2-heart-rate.txt` (the command files are put on the board with the sender).
11. Stop the decision board with BTN3.

Do not hold 0 or 260 for a long time: a stream of dropped values counts as "no value" and also
gives the HEART RATE FAULT after 3 s. That is correct behaviour.

**What to record.** The value on the LCD for each sent value, the time to the fault, the time to
recovery.

**Pass if.** 60, 150, 240 shown; 250 shown as 240; 0 and 260 ignored; fault after about 3 s; fault
cleared after `1 on`.

**Write it in** table D2. Log: `...-decision-making-D2-heart-rate.txt`.

## D3. Crying input (A2, Bus 12)

**Why.** Same as D2 for the crying wire.

**What the code does.** The range is 10 to 100. 10 % of the range is 9: **1 to 109 are accepted**,
below 1 or above 109 is dropped. So 105 shows as 100; 0 and 130 are dropped. Values of 95 and over
show `saturated` after the number. If no valid crying value arrives for 3 s the bottom line shows
`WARNING crying fault` (STATUS does not change: the heart rate does the work; the crying is only
a fallback). The warning clears when valid values return.

**Setup.** As D2, same wires.

**Steps.**

1. Run `docs/testing/scripts/run-on-board.sh decision-making D3-crying`.
2. On the sender type `1 120` (heart rate alive). Then `2 10`. Wait 5 s. LCD: `CRYING  10 %`.
3. Type `2 50`, wait 5 s: 50. Type `2 100`, wait 5 s: 100 (it also says `saturated`).
4. Type `2 105`, wait 5 s. Expected: **100**.
5. Type `2 once 130`, then `2 once 0`. Expected: no change, no warning.
6. Type `2 off`. After 3 s: `WARNING crying fault` in red. Photo `D3-warning.jpg`.
7. Type `2 on`. The warning goes away within about 2 s.
8. Optional script: `./main text < d3-crying.txt` on the sender.
9. Stop with BTN3.

**Pass if.** 10, 50, 100 shown; 105 shown as 100; 0 and 130 ignored; the warning appears with
`2 off` and clears with `2 on`.

**Write it in** table D3. Log: `...-decision-making-D3-crying.txt`.

## D4. Outputs AR1 (Bus 13) and AR3 (Bus 14)

**Why.** Shows that the regions leave the board. The outputs were on A1 and A3 first; on 17 December
the shield did not pass them (3.16 V on the PYNQ side, 0 V at the terminal), so they moved to AR1 and AR3.
This is GAPS item 1 and step 3 of the integration order.

**Setup.** Decision board alone, SW0 down (normal mode), no input wires. Scope probe 1 on Bus 13
(or directly on AR1), probe 2 on Bus 14 (or AR3); probe grounds on GND. Scope: DC coupling,
1 V per division, 200 µs per division, trigger on probe 1, falling edge, level 1.5 V, single or
normal mode. Starting the program with no inputs is fine: after 3 s the LCD shows HEART RATE
FAULT, and the board keeps sending.

**What you should see.** One byte every 100 ms (the loop sleeps 100 ms; it may be a little more).
The value is 5 at the start (F5 A5). The byte 0x05 at 9600 baud, 8 data bits, no parity, 1 stop
bit, least significant bit first. One bit is 104 µs. The line rests high. A frame looks like this:

| Time (µs) | 0 to 104 | 104 to 208 | 208 to 312 | 312 to 416 | 416 to 937 | 937 to 1040 |
|---|---|---|---|---|---|---|
| Level | low (start bit) | high (bit 0 = 1) | low (bit 1 = 0) | high (bit 2 = 1) | low, 5 bits (bits 3 to 7 = 0) | high (stop bit), stays high |

So: a falling edge, a short high pulse, a short low, a short high, then a long low of about
0.5 ms, then high again. The whole frame is about 1.04 ms, then 99 ms of silence.

**Steps.**

1. Start `docs/testing/scripts/run-on-board.sh decision-making D4-outputs` (SW0 down). Wait 5 s.
2. Probe 1 on Bus 13 (AR1): you must see the frame above. Photo `D4-bus13.jpg`. If you have a
   logic analyzer, decode UART 9600 8N1 and note the byte.
3. Measure the high level (volts) and the bit time (µs). Move probe 1 to Bus 14 (AR3) and repeat.
   Photo `D4-bus14.jpg`.
4. Measure the time between two frames (trigger on the falling edge, 20 ms per division, or cursors).
5. Optional: put both probes on, check that AR1 and AR3 frames start within a few ms of each other.
6. Stop the program.

**What to record.** Byte value, bit time, frame spacing, high level (V) for both lines.

**Pass if.** Frames on both lines, 9600 baud (bit 104 µs), byte 5, a frame every 100 ms, high level
at least 2.0 V (the receivers' threshold).

**If a line is silent (flat low or flat high):** stop and tell the team now. Check that you are on
the right pin and the board is in normal mode (SW0 down). The fallback is to move that output to a
free AR pin: one line at the top of `decision_making.c` (`PIN_F_TX` or `PIN_A_TX`) and one jumper
(the team decides; do not change the program yourself).

**Write it in** table D4. Log: `...-decision-making-D4-outputs.txt`.

## D5. Smoke test with a real input (falling BPM)

**Why.** A first look at the decision board in normal mode with a sender in place of the heartbeat
board. This is **only a smoke test**: the sender does not react to the board's moves, so the board
is not expected to "calm" anything. We only check that it starts, reads, moves, and sends changing
bytes.

**Setup.** As D2. Scope on Bus 13 and Bus 14 if you have it; otherwise read the cell from the LCD
and the log. Start the sender with `./main text < d5-falling-bpm.txt` (in the sender's folder on the board, `submodules/communication/tests/sender/` in the repo)
(about 3 minutes: 240 BPM for 20 s, then down in steps of 25 BPM every 25 s to 70 BPM).

**Steps.**

1. Start the decision board: `docs/testing/scripts/run-on-board.sh decision-making D5-falling`.
2. Start the sender script within a few seconds. LCD: HEART 240, CELL F5 A5 K9.
3. Watch. The board first waits until the readings are steady (SETTLING), then tries a cell.
   Photo of the LCD at about 30 s, 90 s and the end: `D5-lcd-*.jpg`.
4. After the script ends (about 3 min), stop the board with BTN3. Run
   `python3 docs/testing/scripts/check_log.py decision <log>` and copy the cell changes.
5. If you have a scope or analyzer: at a move, the byte on Bus 13 or Bus 14 changes from 5 to 4.

**Pass if (smoke test only).** The program ran without crash; at least one move (MOVES 1 or more)
and a changed byte (CELL no longer F5 A5, or a byte other than 5 seen on a bus). The board may reach
ERROR or panic: note it, do not call it a failure.

**Write it in** table D5. Log: `...-decision-making-D5-falling.txt`.

## D6. Heartbeat delay (GAPS item 5)

How long the real setup's BPM takes to follow a change of motion is measured in the system test,
see [5-system.md](5-system.md). Nothing to do here.

## If it fails

1. **Nothing happens at start, or the LCD stays black.** The font file is missing (the program prints
   `font file not found: running without display`). Check `~/libpynq-5EWC0-2023-v0.2.6/fonts/`.
2. **Demo started when you wanted normal mode** (or the other way round). The switches are read once at
   the start: set SW0 first, then start the program.
3. **AR1 or AR3 silent.** Check the jumper is on AR1/AR3 (not A1/A3) and that the board runs the AR version (`./main normal` prints NORMAL mode).
4. **Values are missing or jump (D2, D3).** No common GND between the boards; sender not in `text` mode;
   wire on the wrong bus; the old firmware without the reader thread (flash again).
5. **HEART RATE FAULT right from the start.** No heart-rate input arrives: check Bus 11 -> A0 and the
   sender (`1 60` sent?). This is expected when nothing is connected.
6. **A run ends in ERROR in demo mode.** Save the log, note the matrix mode, tell the team: the open
   problem in the README concerns only slow heart rates, demo mode should not give ERROR.
