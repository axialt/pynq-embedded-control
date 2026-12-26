# 5. The whole system (S1 to S11)

The four boards together on the backbone and the baby setup, in the order of Section 5.1 of the
design document ([`docs/section-5-draft.md`](../section-5-draft.md)): each step uses only what the
steps before it proved, so a failure points at one part. The last steps are the final demo
procedure (Section 5.4). Read [0-before-you-start.md](0-before-you-start.md) first. Write every
result in [results/5-system.md](results/5-system.md).

Several steps are done in the module pages already; this page says which, so they are not done twice.

## Pass criteria at a glance

| Step | What | Pass if | Source |
| --- | --- | --- | --- |
| S1 | Each board alone | H1, C1, M1, D1 pass | section-5-draft 5.1 step 1 |
| S2 | Backbone lines, power off | Bus 11 to 14 each open to GND, and continuous from slot to slot | 5.1 step 2; `submodules/communication/README.md` |
| S3 | Outputs on the A-pins | Bus 12, 13, 14 (and Bus 11 from AR1) carry 9600 baud frames, high at least 2.0 V | 5.1 step 3 |
| S4 | Motor stage on a test load | M4 and M5 pass | 5.1 step 4 |
| S5 | Cradle Motor − | M2 passes (Motor − about 0 V with the setup on; the stage joins it to GND) | 5.1 step 5 |
| S6 | Sensors on the setup | H4 (within 2 BPM) and C5 (within 5 %) pass | 5.1 step 6 |
| S7 | Links one at a time | Receiving LCD shows the sent value; motor byte counters climb, `bad` stays 0 | 5.1 step 7; 5.3 |
| S8 | Heart-rate delay after a move | Measured (no limit in the course text); compared with the decision board's wait | GAPS item 5; 5.2; 5.5 |
| S9 | Full calming run, 5 runs | K1 in under 10 minutes in every run, nobody touching; every move adjacent except a panic jump back; motor LCD equals what was sent; red light never on; no motor LCD error | 5.4 C; rubric decision calming |
| S10 | Link lost, during a test run | Motor LCD shows LINK LOST, HOLDING; cradle keeps the last region | 5.3 |
| S11 | Start at boot | All four LCDs come up and the run starts with nobody logged in | 5.1 step 9 |

## The wiring of the backbone

From `submodules/communication/README.md` (drawn in each module's `hardware/breadboard.svg`; the
decision board's five wires in `submodules/decision-making/hardware/`):

| Board | Jumpers |
| --- | --- |
| heartbeat | AR1 → Bus 11; GND → Serial GND |
| crying | AR1 → Bus 12; GND → Serial GND |
| decision | Bus 11 → A0; Bus 12 → A2; AR1 → Bus 13; AR3 → Bus 14; GND → Serial GND |
| motor | Bus 13 → A0; Bus 14 → A2; GND → Serial GND (and its own 12 V stage) |

The demo allows no wire from board to board: everything goes through the backbone.

---

## S1. Each board alone

Done in the module pages: **H1**, **C1**, **M1** and **D1**. Copy their PASS/FAIL into table S1.

## S2. Backbone lines

**Why.** On another team's backbone one Bus line was tied to ground; a grounded line kills a link
(Section 5.5).

**Setup.** Backbone powered **off**, boards unplugged from it or jumpers removed.

**Steps.**
1. Multimeter on ohms or continuity. One probe on the backbone's GND (Serial GND).
2. Other probe on Bus 11 in the first slot: must be open (OL, no beep). Repeat for Bus 12, 13, 14.
3. Continuity from slot to slot: probe on Bus 11 of slot 1 and Bus 11 of every other slot: beep.
   Repeat for Bus 12 to 14, and for Serial GND.
4. Bus 11 against Bus 12, 12 against 13, 13 against 14: open (no short between lines).

**Pass if.** Every Bus line open to GND and to its neighbours, and continuous across all slots.
**If one is grounded or broken:** do not use it. Bus 15 or 16 is the fallback (Section 5.5): tell
the team; the jumper tables and `submodules/communication/README.md` must change with it.

## S3. Outputs on the A-pins (GAPS item 1)

The course says A0 to A5 are input only with the shield on; on a good shield they work as outputs.
This is checked per board in the module pages:

| Line | Sender pin | Test |
| --- | --- | --- |
| Bus 11 | heartbeat AR1 | H7 |
| Bus 12 | crying AR1 | C8 |
| Bus 13, Bus 14 | decision AR1, AR3 | D4 |

Copy their results into table S3. If a line is silent, stop here and tell the team: the fix is one
line at the top of that board's program and one jumper, but the team picks the pin.

## S4 and S5. Motor stage and the cradle's Motor −

Done in the motor page: **M2** (the setup's Motor − against GND, before anything is connected to the cradle), **M4** and
**M5** (the Darlington stage on a 12 Ω load: Motor + about 12 V × duty on the multimeter, 1 kHz pulses on the scope, at least 0.8 A). Copy the results into table S4.

## S6. Sensors on the setup

Done in the module pages: **H4** (heartbeat, within 2 BPM of the setup) and **C5** (crying, within
5 % of the baby screen), with the stress error they mean: S = 10 + (BPM − 60) / 2, so 2 BPM is
1 % stress; S = 10 + 0.4 × loudness, so 5 % loudness is 2 % stress. Copy into table S6.

## S7. Links one at a time

**Why.** Before the full run, each link is shown to work with the real sending board.

**Setup.** All four boards on the backbone with the jumpers above, programs from `firmware/` (put
on in the first session). The baby setup on, sensors on it. Decision board in normal mode (SW0
down). Motor stage **without** the cradle (loads, or nothing on the stage), so the regions cannot
rock the baby yet.

One laptop: start the boards you only watch with `run-on-board.sh --background` (see
0-before-you-start.md), and keep the cable on the board whose log you watch.

**Steps.**
1. **Heartbeat → decision.** Start the heartbeat board (`run-on-board.sh --background heartbeat
   S7-hb`), then the decision board (`run-on-board.sh decision-making S7-hb-to-dec`). Set the
   setup to a fixed BPM (for example 120). The decision LCD line `HEART` must show the same BPM
   as the heartbeat LCD (±1, both round). Change the setup to 90: both follow. Photo of both LCDs
   side by side: `S7-hb-dec.jpg`.
2. **Crying → decision.** Start the crying board with the baby at 100 % (it calibrates on the
   loudest level: README "Known limits"). The decision LCD line `CRYING` must show the crying
   board's % (whole number). Step the baby to 50 %: both follow. Photo `S7-cry-dec.jpg`.
3. **Decision → motor.** Start the motor board (SW0 down). Its LCD must show LINK OK, the same
   F and A as the decision LCD's `CELL` (F5 A5 at the start), and the `rx F ... A ...` counters
   climbing by about 10 a second; `bad` stays 0. Photo `S7-dec-mot.jpg`. If you can, wait for the
   decision board's first move and check that the motor LCD follows within a second.
4. Stop all four (`--fetch` the background ones), so the logs are saved.

**Pass if.** Each receiving LCD shows the value its sender shows; the motor counters climb and
`bad` stays 0; no `HEART RATE FAULT` or `WARNING crying fault` on the decision LCD while both
senders run.

## S8. How fast the setup's heart rate follows a move (GAPS item 5)

**Why.** The decision board judges a move once the readings settle, with `TS_REAL` = 30 s as the
upper limit. If the real setup's BPM takes longer than that to follow a change of rocking, moves
are judged too early (Section 5.5). The course text says the delay exists but not how long it is.

**How.** No separate run is needed: the decision log of every S9 run holds the BPM once a second
and every move. On the laptop:

```sh
python3 docs/testing/scripts/check_log.py decision docs/testing/results/logs/<S9 log> --hr-delay
```

For each move it prints the BPM before and after and how many seconds the BPM took to settle
(within ±2 BPM of where it ends). At the end: the median and the longest, against the 30 s limit.

Also look at how the stress steps: the decision LCD shows `K` and the stress; the team's model
assumes 9 equal levels of 11.25 % (decision README, "The simulated baby"). Write the BPM at each
K the run passes through in table S8.

**Record.** Per run: number of moves that changed the BPM, median and longest settle time; the BPM
seen at each K.

**Pass if.** No limit in the course text: record. If the longest settle time is near or above
30 s, tell the team (fallback in Section 5.5: lengthen the settling wait, one constant).

## S9. Full calming run (the final demo procedure, 5 runs)

**Setup** (Section 5.4 A).
- All four boards on the backbone, GND to Serial GND on each. Programs from `firmware/`, or the
  ones the team chose for the demo (write which).
- Physical cradle connected to the motor stage (only after M2 and M4 passed), baby setup in
  **normal** mode, start **in panic: K9 at F5 A5** (the panic preset; ask a TA how to select it).
- Decision board in normal mode (SW0 down), started with `run-on-board.sh decision-making
  S9-run1` so its log is saved. The other three started at boot (S11) or with `--background`.
- Heartbeat board: press **BTN1** at the start of the run (clears the R-R plot and `rr.csv`).
- Scope: if you have a free channel, on Bus 13 or at the cradle connector.
- Stopwatch ready. After the start, **nobody touches anything** until the end.

**Steps.**
1. Put the baby in panic (K9, F5 A5). Check the motor LCD shows F5 A5 and the cradle rocks hard.
2. Start the decision board's program and the stopwatch at the same moment. Press BTN1 on the
   heartbeat board.
3. Watch. Note anything unexpected with the stopwatch time (red light, a motor LCD error,
   LINK LOST, a decision ERROR, the cradle stopping).
4. When the decision LCD shows `DONE` (and the setup shows K1), stop the stopwatch.
   Stop at 15 minutes if it has not reached K1: that is a result too.
5. Before stopping anything: photo of the decision LCD (`S9-run1-dec-done.jpg`), the motor LCD,
   and the heartbeat R-R plot (BTN0 on the heartbeat board, `S9-run1-rr.jpg`).
6. Stop the decision program (BTN3 or Ctrl+C) so the log is copied. Fetch the heartbeat log and
   `rr.csv` if it ran with `--background`.
7. On the laptop:

   ```sh
   python3 docs/testing/scripts/check_log.py decision <log> --hr-delay --csv docs/testing/results/logs/S9-run1.csv --plot docs/testing/results/photos/S9-run1-plot.png
   ```

   It prints every change of cell (paste the table into the sheet for one run), moves, panics,
   non-adjacent moves, ERROR lines, the time in the `DONE` line and PASS or FAIL. The plot is
   stress, BPM and crying against time with the regions under it: Section 5.4 asks for it.
8. Repeat for runs 2 to 5 (`S9-run2`, ...). Between runs, set the baby back to panic.

During one of the runs, also take the Section 5.2 and 5.3 pictures (scope, both channels if you
can): each Bus line (11 to 14) with its frames, and the PWM at the cradle connector on both
channels (1 kHz, 12 V, the duty of the region). Name them `S9-bus11.jpg` ... `S9-pwm-F.jpg`.
Measuring the current (5.2) is M5; at the cradle, only if the team agrees to break the circuit
for the meter.

**Record.** Table S9: per run the stopwatch time, the time in the `DONE` line, moves, panics, red
light (yes/no), motor LCD errors, PASS/FAIL. For one run the change table and the plot.

**Pass if** (Section 5.4 C).
- K1 reached in under 10 minutes in every run, with nobody touching the system (rubric: 2 points;
  over 10 minutes, or at least 5 correct steps: 1 point).
- Every move is to an adjacent cell; after a panic the system goes back to the path
  (`check_log.py` names any move it cannot explain by a panic).
- The region on the motor LCD always equals what the decision board shows, and the cradle follows.
- The red emergency light never comes on; the motor LCD never shows an error.
- The decision LCD shows the state, the crying level and the BPM range throughout (rubric GUI).

## S10. Link lost (Section 5.3), not during a graded run

**Setup.** As S9, but a separate run: it disturbs the calming.

**Steps.**
1. During a run, after the first few moves, pull the Bus 13 jumper of the motor board (Bus 13 → A0).
2. Within about 1 s the motor LCD shows LINK LOST, HOLDING. The cradle keeps rocking at the last
   region: it must not stop or jump. Photo `S10-link-lost.jpg`.
3. Put the jumper back: LINK OK, and the motor follows the decision board again.

**Pass if.** LINK LOST, HOLDING shown; the cradle keeps the last region; it recovers when the
jumper is back. (The same check without the cradle is M6 step 5.)

## S11. Start at boot (Section 5.1 step 9)

**Why.** At the demo nobody logs in: every board starts its program when the backbone is powered.

**Steps, once per board.**
1. On the board: `ls /home/student/startup.sh`. If it does not exist, run the upgrade script from
   0-before-you-start.md ("Prepare each board once").
2. Edit `/home/student/startup.sh` (`nano`) and uncomment the line that runs a program, with the
   full path of the program, for example
   `/home/student/libpynq-5EWC0-2023-v0.2.6/applications/motor-driver/main`
   (`docs/pynq/board-facts.md`, "Run on boot"). All four programs find their font by absolute path.
   Write the line you used in table S11.
3. Decision board: check that SW0 is **down** (normal mode) and motor board SW0 down (no test
   sweep): the switches are read when the program starts.

**Then for the whole system.**
4. Power the backbone off, wait 10 s, power it on. Nobody logs in.
5. Within a minute all four LCDs show their screen, and the motor LCD shows LINK OK and F5 A5.
6. Photo of the four LCDs (`S11-boot.jpg`).

**Pass if.** All four LCDs come up by themselves and the run starts (the decision board begins
SETTLING and sends F5 A5). To stop a board's program afterwards: `ssh` in and `sudo killall main`.

At boot the programs' printed lines go nowhere: for a run whose decision log you need (S9), stop
the decision board's boot program and start it with `run-on-board.sh` as in S9.

---

## If it fails

- **A link shows nothing:** jumper on the wrong Bus or the wrong pin; a board's GND not on Serial
  GND; the sending board's program not running (boot program stopped by `killall`); a Bus line
  grounded or broken (S2); the A-pin output silent (S3).
- **Values arrive but jump or are wrong:** two programs on one board (stop with `sudo killall main`
  and start one); old program versions (put the programs on again, 0-before-you-start.md).
- **HEART RATE FAULT during a run:** the heartbeat board lost the beat (sensor moved off the LED, room
  light): look at the heartbeat LCD state. The decision board keeps the cell and goes on when the
  readings return.
- **The run ends in ERROR:** save the log, run `check_log.py decision <log> --hr-delay`, and give
  both to the team. A slow heart rate is the known open problem (decision README).
- **Over 10 minutes:** look at S8: if the heart rate settles slowly, the decision board waits up to
  30 s per trial; the team decides whether to change the wait.
