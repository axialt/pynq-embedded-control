# Results: Decision making (procedure: [4-decision-making.md](../4-decision-making.md))

Tester:
Date:
Board:
Program: firmware or simple, commit:

## D1. Demo mode

| Run | Matrix (Figure 4 / random) | Log file | DONE time (mm:ss) | Stopwatch | Moves | Panics | Non-adjacent moves | ERROR lines | LCD lines all present (Y/N) | Pass (Y/N) |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | Figure 4 | | | | | | | | | |
| 2 | random | | | | | | | | | |
| 3 | random | | | | | | | | | |
| 4 | random | | | | | | | | | |

Expected (laptop): Figure 4 about 2:30, 16 moves, 0 panics; random 1:38 to 2:30, 8 to 16 moves. Limit: under 10:00.

Cell changes of one run: paste here the table that `check_log.py decision <log>` prints.


## D2. Heart rate input (A0, Bus 11)

| Sent | Expected on LCD | LCD shows | Error shown | OK (Y/N) |
|---|---|---|---|---|
| 60 | 60 | | | |
| 150 | 150 | | | |
| 240 | 240 | | | |
| 250 | 240 | | | |
| 260 (once) | no change | | | |
| 0 (once) | no change | | | |
| `1 off` | HEART RATE FAULT after about 3 s | | | |
| `1 on` | fault gone | | | |

Time from `1 off` to the fault (s): ____    Time from `1 on` to recovery (s): ____

## D3. Crying input (A2, Bus 12)

| Sent | Expected on LCD | LCD shows | Warning shown | OK (Y/N) |
|---|---|---|---|---|
| 10 | 10 | | | |
| 50 | 50 | | | |
| 100 | 100 (saturated) | | | |
| 105 | 100 | | | |
| 130 (once) | no change | | | |
| 0 (once) | no change | | | |
| `2 off` | WARNING crying fault after about 3 s | | | |
| `2 on` | warning gone | | | |

## D4. Outputs

| Line | Pin | Byte seen | Bit time (µs) | Frame spacing (ms) | High level (V) | Start value 5 (Y/N) | Pass (Y/N) | Photo |
|---|---|---|---|---|---|---|---|---|
| Bus 13 | AR1 (F) | | | | | | | |
| Bus 14 | AR3 (A) | | | | | | | |

Expected: 0x05, 104 µs, 100 ms, at least 2.0 V. Silent line? ______ (tell the team)

## D5. Smoke test, falling BPM

| Item | Value |
|---|---|
| Sender script | d5-falling-bpm.txt (submodules/communication/tests/sender/) |
| Ran without crash (Y/N) | |
| Moves at the end | |
| Panics | |
| Last cell (F, A) | |
| Bytes seen changing on Bus 13 / Bus 14 (Y/N, from) | |
| ERROR or WARNING lines | |
| Log file | |

Cell changes:

| Time | F | A | K | BPM | Crying % | Status |
|---|---|---|---|---|---|---|
| | | | | | | |

## D6. Heartbeat delay

See [5-system.md](../5-system.md) and its result sheet.

## Notes
