# Results: the whole system (procedure: [5-system.md](../5-system.md))

Tester:
Date:
Boards (which PYNQ is which module):
Programs: firmware or simple, commit:
Baby setup (number, and how the panic preset / normal mode were selected):

Leave a cell empty if you did not do it. Photos go to `photos/`, logs to `logs/`.

## S1. Each board alone (from the module sheets)

| Board | Test | PASS / FAIL | Note |
|---|---|---|---|
| Heartbeat | H1 | | |
| Crying | C1 | | |
| Motor | M1 | | |
| Decision | D1 | | |

## S2. Backbone lines (power off)

| Line | To GND (expect open) | To the next line (expect open) | Slot to slot (expect beep) | OK (Y/N) |
|---|---|---|---|---|
| Bus 11 | | | | |
| Bus 12 | | | | |
| Bus 13 | | | | |
| Bus 14 | | | | |
| Serial GND | | | | |

## S3. Outputs (from the module sheets)

| Line | From | Test | Frames seen (Y/N) | High level (V, at least 2.0) | PASS / FAIL |
|---|---|---|---|---|---|
| Bus 11 | heartbeat AR1 | H7 | | | |
| Bus 12 | crying AR1 | C8 | | | |
| Bus 13 | decision AR1 | D4 | | | |
| Bus 14 | decision AR3 | D4 | | | |

## S4 and S5. Motor stage and Motor − (from the motor sheet)

| Test | What | PASS / FAIL | Note |
|---|---|---|---|
| M2 | Motor F − and A − against GND (about 0 V, setup on) | | |
| M4 | Stage on 12 Ω, test sweep (Motor + about 12 V × duty) | | |
| M5 | Current at region 5 (at least 0.8 A) | | |

## S6. Sensors on the setup (from the module sheets)

| Test | Worst error seen | Limit | PASS / FAIL |
|---|---|---|---|
| H4 heartbeat | | 2 BPM | |
| C5 crying | | 5 % | |

## S7. Links one at a time

| Link | Sent (sending LCD) | Shown (receiving LCD) | Counters / errors | PASS / FAIL | Photo |
|---|---|---|---|---|---|
| Heartbeat → decision (120 BPM) | | | | | S7-hb-dec.jpg |
| Heartbeat → decision (90 BPM) | | | | | |
| Crying → decision (100 %) | | | | | S7-cry-dec.jpg |
| Crying → decision (50 %) | | | | | |
| Decision → motor (F, A) | | | rx F: A: bad: | | S7-dec-mot.jpg |

Logs:

## S8. Heart-rate delay after a move (from `check_log.py decision <log> --hr-delay`)

| Run | Moves that changed the BPM | Settle time median (s) | Longest (s) | Note |
|---|---|---|---|---|
| 1 | | | | |
| 2 | | | | |
| 3 | | | | |
| 4 | | | | |
| 5 | | | | |

BPM seen at each level (from the decision LCD or log, once settled):

| K | 9 | 8 | 7 | 6 | 5 | 4 | 3 | 2 | 1 |
|---|---|---|---|---|---|---|---|---|---|
| BPM | | | | | | | | | |
| Stress % shown | | | | | | | | | |

## S9. Full calming run

| Run | Log file | Stopwatch to K1 | Time in the `DONE` line | Moves | Panics | Non-adjacent moves not explained | Red light (Y/N) | Motor LCD errors | PASS / FAIL |
|---|---|---|---|---|---|---|---|---|---|
| 1 | | | | | | | | | |
| 2 | | | | | | | | | |
| 3 | | | | | | | | | |
| 4 | | | | | | | | | |
| 5 | | | | | | | | | |

Limit: K1 in under 10:00 in every run, nobody touching.

Every change of cell of one run (paste the table `check_log.py decision` prints), run number:

Plot: `photos/S9-run<n>-plot.png`. R-R plot: `photos/S9-run<n>-rr.jpg`, file `logs/...-rr.csv`.

Scope pictures during a run:

| Signal | Photo | What it shows (format, rate, level) |
|---|---|---|
| Bus 11 | | |
| Bus 12 | | |
| Bus 13 | | |
| Bus 14 | | |
| PWM F at the cradle | | |
| PWM A at the cradle | | |

Things that happened during the runs (time, what):

## S10. Link lost

| Step | Expected | Seen | OK (Y/N) |
|---|---|---|---|
| Bus 13 jumper pulled | LINK LOST, HOLDING within about 1 s; cradle keeps the last region | | |
| Jumper back | LINK OK; motor follows the decision board | | |

## S11. Start at boot

| Board | Line in `/home/student/startup.sh` | LCD came up (Y/N) |
|---|---|---|
| Heartbeat | | |
| Crying | | |
| Decision | | |
| Motor | | |

Power-cycle of the backbone, nobody logged in: all four up (Y/N): ____  run started (Y/N): ____
