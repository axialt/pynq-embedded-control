# Integration

Putting the four boards together on the backbone and the baby setup. The wiring is in
[`submodules/communication/README.md`](../submodules/communication/README.md); every circuit,
the heartbeat simulator and the wiring table are on one page, `sim/web/heartbeat.html`.

## On the laptop first

`make -C integration/tests` (part of `make test`, about 15 s) runs the four boards' logic
together in simulated time: the baby's matrix, the LED and sensor model, the heartbeat
detector, the text links, the decision logic, the region bytes and the motor duty. Clean and
with 1 % of the bytes corrupted on every link: every run reaches rest.

Figure 4 reaches rest at about 5.5 min, the slowest of 300 random matrices at 415 s; every run
must be under 10 min to pass. The decision board judges a move once the readings settle, with
`TS_REAL` (30 s) as the cap, so the real setup's heart-rate delay changes the time but not the
logic. With a three times slower heart rate the 51 runs pass, but on 300 runs 2 end in ERROR
(open problem, `submodules/decision-making/README.md`). The same simulation runs in the
browser: `make websim`, then open `sim/web/heartbeat.html`.

## First session on the boards, in this order

Each step needs only what the steps before it proved. The step-by-step procedures, with pass
criteria and result sheets, are in [`docs/testing/`](../docs/testing/README.md) (page 5 follows
this order).

1. **Each board alone.** `tools/to-board.sh <module>`, then `./main` on the board. The LCD comes
   up, the one-line log prints every second. Decision: SW0 up gives demo mode (simulated baby).
   Motor: SW0 up gives the test sweep.
2. **The outputs** (GAPS item 1). Crying sends on AR1, decision on AR1 and AR3 (the shield does
   not pass A-pin outputs). Scope on each Bus terminal: 9600 baud bytes, high about 2.4 V.
3. **Backbone lines.** Power off: Bus 11 to 14 open to GND, and continuous from slot to slot.
4. **Motor stage, no cradle.** The Darlington stage (`submodules/motor-driver/hardware/darlington/README.md`),
   13.5 V on Power 1 (Motor + high about 12 V), Power 1 − on the backbone GND, Motor − on GND, a
   12 Ω load or 12 V lamp from Motor F + and Motor A + to GND, motor board in test sweep: on the
   scope, on Motor + against GND, 0 to about 12 V pulses at 1 kHz, 5 to 80 % duty, never 90 %;
   a multimeter on Motor + reads about 12 V × duty (`tests/pwmtest ./main 80` holds a duty).
   Then check the setup's Motor − against GND, setup on: about 0 V (M2).
5. **Heartbeat sensor on the setup**, sweep mode. Set the trimmer for about 2.5 V at the top of
   a beat; the LCD BPM follows the setup's within a few BPM, the trend arrow follows the sweep.
6. **Crying circuit on the setup**, amplitude sweep. The LCD loudness follows the baby screen.
7. **Links, one at a time.** Heartbeat → decision (its LCD shows the BPM), crying → decision,
   decision → motor (the motor LCD shows F and A, LINK OK, the byte counters climb, bad stays 0).
8. **Everything, demo mode off.** Start on the setup's panic preset; time to rest, moves, panics.
   BTN1 on the heartbeat board when the run starts, BTN0 afterwards shows the R-R plot.
9. **Start at boot**: the executable line in `/home/student/startup.sh` on each board (all four
   programs find their font by absolute path). Power-cycle the backbone, check all four LCDs.

## Final demo (14 Jan), by rubric line

| Rubric line | What to show |
| --- | --- |
| Motor hardware, software | the cradle rocking; or the test sweep on the scope |
| Motor GUI | the motor LCD: F, A, their meaning, applied duty |
| Heartbeat hardware, software, GUI | LCD BPM next to the setup's, trend; scope on A1 |
| ECG bonuses | scope on A1 (0 to 3.3 V); README "Why 1 kHz"; LCD strip of 1.5 s; R-R plot (BTN0) |
| Crying hardware, software, GUI | LCD loudness and trend next to the baby screen; scope on A0 |
| Decision calming, GUI | the full run from panic, under 10 min; its LCD shows the state, crying level and BPM range |
