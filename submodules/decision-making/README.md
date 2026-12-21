# Decision-making module

Estimates the baby's stress from the BPM and the crying loudness, walks the 5 x 5 matrix of
rocking regions (frequency F, amplitude A) towards F1 A1, and sends the chosen region to the
motor board. Requirements: Main Document section 2.3; rubric: `docs/specs/demo-rubric.md`
(2.5 points, or 1.5 with the rescue point).

## Files

| File | What it is |
| --- | --- |
| `firmware/decide.c`, `decide.h` | pure C, no libpynq: stress estimate, matrix search, simulated baby, UART text parser |
| `firmware/decision_making.c` | main, UART and LCD with libpynq; calls `dm_step` once per second; a reader thread empties both UARTs every 1 ms (the hardware keeps only 16 bytes, the crying board sends about 20 per 100 ms) |
| `firmware/Makefile` | libpynq's application Makefile; `tools/to-board.sh decision-making` builds it on the board |
| `tests/test_decide.c`, `tests/Makefile` | `make -C tests` (laptop, a few seconds) |

## One-file version (`simple/main.c`)

The same program in one file, written more simply: no own headers, `#define`s, structs or
`static`, fewer checks for cases that cannot happen. `firmware/` stays the tested version on the
boards until this one has run on a board. Put it on the board with
`SRC=simple tools/to-board.sh decision-making` (it builds `./main` in the same folder). Same behaviour, tests: `test_simple` gives the same results as the original (Figure 4 matrix and all 7 batches, same seed).

## Running it

- `SW0` up at start: **demo mode**. A simulated baby inside the program that reacts 3 times faster,
  Ts = 8 s instead of 30 s. `./main demo` or `./main normal` overrides SW0 (handy over ssh).
  `SW1` up as well: a random matrix instead of the Figure 4 matrix. Nothing is sent.
- `SW0` down: real mode. Reads the BPM on UART0 RX (`IO_A0`) and the loudness on UART1 RX
  (`IO_A2`), as text (`"%.5f\n"`); sends F on UART0 TX (`IO_AR1`) and A on UART1 TX (`IO_AR3`) as
  one raw byte each (1 to 5), every 100 ms, from the first loop on. At start the region is
  **F5 A5** (the start cell, K9): the motor board gets 5 and 5 until the first move, after
  the first settle (about 10 s) and the first trial.
- Font: looked up in `$RYB_FONT_DIR`, `../../fonts/`, then
  `/home/student/libpynq-5EWC0-2023-v0.2.6/fonts/`. If none exists the program runs without LCD
  (so it also works when started at boot).

## How the algorithm works

Facts used (Main Document): the path K9 to K1 has 8 steps, so each step lowers F or A by 1
and only F-1 and A-1 can lead down; the cell beside it on the other side has the same K (p. 6),
so a wrong trial changes nothing, a right one lowers the stress. Heart rate: BPM = 2 S + 40,
after a delay (p. 2). Crying saturates above S = 50 (p. 2). Moving to a cell far below the
stress panics the baby (p. 5, Figure 3).

1. **Settle.** Wait until the stress estimate (from the heart rate, median per second) is steady:
   the last 4 s equal the 4 s before, nothing in the last 6 s jumps by more than 6 %, three
   seconds in a row. This is the baseline. A glitch of the sensor or a still falling reading
   is not steady, so no trial starts on it.
2. **Try** the next cell down (F-1, else A-1; a cell that failed is not tried again).
3. **Judge as soon as it is clear, not after a fixed Ts.** The 4 s average is at least 7.3 %
   (0.65 of a level) lower than the baseline for 2 s in a row: right cell, keep it. After the
   waiting time and nothing happened: wrong cell, go back and try the other one.
   The waiting time is 1.5 x the slowest reaction seen so far on a right cell + 4 s, at most Ts;
   before the first reaction it is Ts. Ts is only the upper limit.
4. **Keep it only if it holds.** After a right cell the readings settle again; if the settled
   stress is not at least 0.6 of a level below the old one, the fall was noise and the cell is
   undone. At F1 A1, settled: DONE.
5. **Panic** (stress 1.5 levels, 17 %, above the baseline: during a trial one 4 s average is
   enough, while settling the lowest of the last 6 s must be that high): go straight to the second
   path cell (K8, the only cell that takes a baby out of panic), then walk the remembered path,
   each cell left when the stress is back to what it was there, at most Ts per cell. No trials.
   Three panics are allowed (`MAX_PANICS`); the fourth gives ERROR.
6. **Both cells failed:** the reaction may have been slower than we waited; one more round with
   twice the waiting limit, then ERROR (no next move).
7. **Missing readings:** a second without a valid heart rate does not move the timers; after
   3 in a row HEART RATE FAULT (the cell is kept), and it goes on when the readings return.
   The crying is only the fallback for the stress when the heart rate is missing: it is
   saturated above S = 50, and the crying board of the system test answers in steps of about
   10 s and goes silent at rest, slower than the heart rate.

Remembered per run: path cells and their settled stress, failed cells, the slowest reaction.

## The simulated baby (checked against the course documents)

`baby_rock` / `baby_measure` in `decide.c`, one step per second:

- 9 levels K1..K9 = stress 10 + 11.25 (K - 1) %, heart rate 2 S + 40 BPM, crying
  100 (S - 10) / 40 % up to S = 50 (pp. 2-3). Start K9 at F5 A5; the matrix has one path with the
  same-K neighbour (p. 6), K9 elsewhere.
- **Changed 5 Dec:** the stress used to jump to the cell's S_opt in one step. The document says
  it converges "in one or more steps" (p. 5, Figure 3), so now it closes 1/3 of the gap per
  second, panic block (1.5 levels or more above S_opt) converges to 100 the same way, panic jump
  (1.5 levels or more below) is immediate. The heart rate follows the stress with a delay (p. 2)
  that used to be only in the demo path and is now in `baby_rock` (25 % of the gap per second;
  `sys_set_hr_rate` changes it). Both are harder than before. The real delay, step size
  and bands are still unmeasured (GAPS.md); the equal level spacing is the team's assumption.

## Tests (5 Dec 2026)

`make -C tests`: simulated baby, one step per second, Ts = 30 s, 500 random matrices per line,
every line must be 100 % at rest and all under 10 min (it fails otherwise).

| Case | Median | Worst | Panics |
| --- | --- | --- | --- |
| noise 2 BPM, 1 % (the baby's default) | 238 s | 270 s | 0 |
| noise 6 BPM, 3 % | 283 s | 373 s | 0 |
| no noise | 234 s | 247 s | 0 |
| heart rate 3 x slower | 306 s | 348 s | 0 |
| thrown into panic once from outside | 267 s | 332 s | 1 each |
| 2 s / 8 s without any reading | 239 / 247 s | 271 / 274 s | 0 |

Figure 4: rest after 248 s, 16 moves, no panic. Whole system (`make -C integration/tests`: real
heartbeat detector with its delay and glitches, crying board, UART links, motor), Ts = 30 s, 300 matrices
per line (51 in `make test`), heartbeat text every 100 ms (6 Dec): clean median 318 s, slowest
415 s; 1 % of the bytes corrupted 319 / 434 s; Figure 4 332 s. All reach rest, none over 600 s.
**Open problem:** with a 3 x slower heart rate, 298 of 300 reach rest (median 370 s, slowest 543 s),
2 end in ERROR, 5 panics in total (`RYB_RUNS=300 ./test_system`; the 51 runs of `make test` pass).
The old fixed-wait algorithm on the same baby: median 511 s, slowest 844 s, 16 of 300 over 600 s.

The parser is tested with good text, several values per second, split messages, noise,
out-of-range values, over-long numbers. A reading up to 10 % of the range past an edge is held at
the edge (a baby at rest can measure 59.8 BPM); further out it is dropped. Each second's
readings are reduced to their **median**, not their mean (garbled bytes made the mean jump).

## Status, 5 December

Algorithm, demo mode, tests done. Still to do: check both TX pins (A pins) on our shield
(GAPS.md item 1), measure the real heartbeat delay and level spacing, run with the real
heartbeat and crying boards.
