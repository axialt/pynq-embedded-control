# Results: 2 Crying (sound) module

Tester:
Date:
Board:
Program: firmware or simple, commit:
RV1 position (direction and turns from the end):

Procedure: [../2-crying.md](../2-crying.md). Logs in `logs/`, photos in `photos/`. Write measured values only.

## C1. Board alone (nothing plugged in)

| Item | Expected | Measured | PASS / FAIL |
|---|---|---|---|
| State in the log after about 1 s | FAULT | | |
| LCD percent line | -- % | | |
| `sent` stops growing | yes | | |
| Log file | | | |
| Photo | | | |

## C2. Circuit, DC checks

| Point | Expected | Measured (V) | PASS / FAIL |
|---|---|---|---|
| 12 V rail (Power 1 +) | 11.5 to 12.5 | | |
| 3.3 V rail (Power 3 +) | 3.2 to 3.4 | | |
| VB (R1/R2 junction) | 5.8 to 6.2 | | |
| Pin 6, DC | 5 to 7 | | |
| A0, DC | 1.4 to 1.65 | | |
| Power 1 − to GND rail (beep) | beep | | |
| Power 3 − to GND rail (beep) | beep | | |
| GND rail to PYNQ GND (beep) | beep | | |

## C3. Gain, amplitude sweep

| Item | Expected | Measured | PASS / FAIL |
|---|---|---|---|
| Pin 6 peak to peak at 100 % (V) | 6 to 7 (at least 1) | | |
| Flat tops at 100 % | no | | |
| Pin 6 peak to peak at 10 % (V) | record | | |
| RV1 position | record | | |
| A0 lowest (V) | above 0.1 | | |
| A0 highest (V) | below 3.0 | | |
| A0 peak to peak (V) | about 1.3 | | |
| `raw` range in the log (V) | about 1 to 2.3 | | |
| SATURATED in the log | no | | |
| Log file / photos | | | |

## C4. Microphone level (optional)

| Baby level | mV RMS | mV peak to peak | Main frequencies | Photo |
|---|---|---|---|---|
| Quiet | | | | |
| 10 % | | | | |
| 50 % | | | | |
| 100 % | | | | |

Skipped: yes / no. Frequencies inside 300 Hz to 3.5 kHz: yes / no.

## C5. Loudness accuracy, sweep 10 to 100 % (pass: error within 5 %, no SATURATED)

| Set % (baby screen) | Seconds used (--skip / --to) | Board mean % | Min % | Max % | Error (board mean - set) | PASS / FAIL | Log file |
|---|---|---|---|---|---|---|---|
| 100 | | | | | | | |
| 90 | | | | | | | |
| 80 | | | | | | | |
| 70 | | | | | | | |
| 60 | | | | | | | |
| 50 | | | | | | | |
| 40 | | | | | | | |
| 30 | | | | | | | |
| 20 | | | | | | | |
| 10 | | | | | | | |

SATURATED seen anywhere: yes / no. Photos: C5-lcd-100pct, C5-lcd-50pct, C5-lcd-10pct.

## C6. Noise, baby quiet

| Item | Expected | Measured | PASS / FAIL |
|---|---|---|---|
| Highest board % with the baby quiet | 10 or less | | |
| rms quiet (V) | record | | |
| rms at 100 % (V) | record | | |
| Ratio rms 100 % / rms quiet | at least 20 (under 10 too noisy) | | |
| CF / CB built after a fail | record | | |
| Log file / photos | | | |

## C7. Trend and LCD

| Step | Trend word expected | Trend word seen | Photo | PASS / FAIL |
|---|---|---|---|---|
| Steady at 100 % | STABLE | | | |
| Falling 100 to 10 % | FALLING | | | |
| Hold at 10 % | STABLE | | | |
| Rising 10 to 100 % | RISING | | | |

LCD shows % with one decimal, bar, state: yes / no. Log file:

## C8. Output on AR1 / Bus 12

| Item | Expected | Measured | PASS / FAIL |
|---|---|---|---|
| Signal present on AR1 | yes | | |
| High level (V) | at least 2.0 | | |
| One bit (µs) | 104 | | |
| One message (ms) | about 10 | | |
| Time between messages (ms) | 50 | | |
| Decoded text | `%.5f\n`, 10 to 100 | | |
| Fallback pin needed | no | | |
| Optional link check: valid / bad_lines / stale_episodes | valid climbs, 0, 0 | | |
| Photo | | | |

## Notes
