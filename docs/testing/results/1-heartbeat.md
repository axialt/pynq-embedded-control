# Results: heartbeat tests (procedure: `../1-heartbeat.md`)

Tester: 
Date: 
Board: 
Program: firmware or simple, commit: 

Leave a cell empty if you did not measure it. Photos go to `photos/`, logs to `logs/`.

## H1. Board alone

| Item | Expected | Result |
|---|---|---|
| LCD shows HEARTBEAT screen | yes | |
| First state in the log | STARTING | |
| State with sensor covered | NO SIGNAL | |
| `sent` at start / end of the covered period | same number | |
| Last output on Ctrl+C | `stopped cleanly` | |
| Photo | `H1-lcd.jpg` | |
| Log file | `...-heartbeat-H1-alone.txt` | |
| PASS / FAIL | | |

## H2. Circuit checks with power on

| Item | Expected | Result |
|---|---|---|
| Power 3 - on GND | yes | |
| Power 2 - on GND | yes | |
| Diode mode, red on HB2, black on HB1 (V) | about 0.7 | |
| Diode mode, reversed | OL | |
| Power 3 + at the photodiode (V) | about 3.3 | |
| LM324 pin 4 (V) | about 5 | |
| A1 in room light (V) | well under 3.3 | |
| A1 covered (V) | | |
| PASS / FAIL | | |

## H3. Signal at A1 (scope)

| Set BPM | Expected frequency (Hz) | Measured frequency (Hz) | Low (V) | High (V) | Pulse height (V) | Top under 3 V? | Ripple at 4.4 kHz (mV) | Photo |
|---|---|---|---|---|---|---|---|---|
| 60 | 1 | | | | | | | |
| 120 | 2 | | | | | | | |
| 240 | 4 | | | | | | | |

Optional R1 change:

| R1 (kohm) | C1 (nF) | Low (V) | High (V) | Pulse height (V) | Top under 3 V? | Ripple (mV) | Kept or reverted | Photo |
|---|---|---|---|---|---|---|---|---|
| 27 | 10 | | | | | | | |
| about 100 | about 15 | | | | | | | |

## H4. BPM accuracy (fixed BPM)

Pass: |error| of 2 BPM or less, from `check_log.py heartbeat <log> --set-bpm N`.

| Set BPM | Waveform | Mean | Min | Max | Error | PASS / FAIL | Log file |
|---|---|---|---|---|---|---|---|
| 60 | square | | | | | | |
| 90 | square | | | | | | |
| 120 | square | | | | | | |
| 180 | square | | | | | | |
| 240 | square | | | | | | |
| 60 | glitches | | | | | | |
| 90 | glitches | | | | | | |
| 120 | glitches | | | | | | |
| 180 | glitches | | | | | | |
| 240 | glitches | | | | | | |
| 60 | rate deviations | | | | | | |
| 90 | rate deviations | | | | | | |
| 120 | rate deviations | | | | | | |
| 180 | rate deviations | | | | | | |
| 240 | rate deviations | | | | | | |
| 60 | ECG | | | | | | |
| 90 | ECG | | | | | | |
| 120 | ECG | | | | | | |
| 180 | ECG | | | | | | |
| 240 | ECG | | | | | | |

`late` in the last line of the logs (should be near 0): 

H4b. Heartbeat sweep (log `H4-sweep`):

| Moment (s) | Setup's BPM (baby screen) | Board BPM | Difference | Within 2? |
|---|---|---|---|---|
| | | | | |
| | | | | |
| | | | | |
| | | | | |
| | | | | |

## H5. Step response

| Step (BPM) | Waveform | Second of the change | Settle second (`check_log`) | Settle time (s) | Log file |
|---|---|---|---|---|---|
| 60 to 120 | square | | | | |
| 120 to 60 | square | | | | |
| 90 to 180 | square | | | | |

## H6. LCD and trend

| Set BPM | LCD BPM | Setup's BPM | State | Trend word | Photo |
|---|---|---|---|---|---|
| 60 | | | | | |
| 120 | | | | | |
| 240 | | | | | |

| Sweep stage | Trend word on the LCD | Right? |
|---|---|---|
| BPM rising | | |
| BPM steady | | |
| BPM falling | | |

| Item | Expected | Result |
|---|---|---|
| LCD updates in 10 s of the video | about 40 (every 250 ms) | |
| Trend words seen in the log | | |
| Video file | `H6-sweep.mp4` | |
| PASS / FAIL | | |

## H7. Output on AR1 / Bus 11

| Item | Expected | Result |
|---|---|---|
| Idle high level (V) | at least 2.0 | |
| One bit (us) | 104 | |
| One message (ms) | about 10.4 | |
| Message spacing (ms) | 100 | |
| Decoded text | `%.5f` plus newline, e.g. `120.00226` | |
| Nothing sent while covered | yes | |
| Messages come back when uncovered | yes | |
| Photos | `H7-message.jpg` | |
| PASS / FAIL | | |

## H8. ECG bonus items

| Item | Expected | Result |
|---|---|---|
| A1 lowest point (V) | 0 or above | |
| A1 highest point (V) | 3.3 or below, no flat top | |
| R wave visible at 240 BPM | yes | |
| LCD strip shows 1.5 s with beat ticks | yes | |
| `late` in the log | near 0 | |
| R-R plot on the LCD has labelled axes | yes | |
| Run length (s) / last time in `rr.csv` | similar | |
| Number of beats in `rr.csv` | | |
| Photos | `H8-ecg-a1.jpg`, `H8-lcd-strip.jpg`, `H8-rr-plot.jpg` | |
| Files | `...-H8-rr.txt`, `...-H8-rr-rr.csv` | |
| PASS / FAIL | | |
