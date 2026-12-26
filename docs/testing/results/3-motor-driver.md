# Motor driver: results

Tester:
Date:
Board:
Program: firmware or simple, commit:

Log files and photos: `results/logs/` and `results/photos/`. Procedure: [../3-motor-driver.md](../3-motor-driver.md).

## M1. Board alone, test sweep (log: `...-motor-driver-M1-sweep.txt`)

Table M1-F, channel F on AR10

| Region | Expected duty | Duty at AR10 | Frequency | High level | Low level | PASS / FAIL |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | 5 % | | | | | |
| 2 | 20 % | | | | | |
| 3 | 40 % | | | | | |
| 4 | 60 % | | | | | |
| 5 | 80 % | | | | | |

Table M1-A, channel A on AR11

| Region | Expected duty | Duty at AR11 | Frequency | High level | Low level | PASS / FAIL |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | 5 % | | | | | |
| 2 | 20 % | | | | | |
| 3 | 40 % | | | | | |
| 4 | 60 % | | | | | |
| 5 | 80 % | | | | | |

| Check | Result | PASS / FAIL |
| --- | --- | --- |
| A half a round (12 s) behind F | | |
| LCD shows command and duty for F and A, matches the scope | | |
| LCD photos named | | |
| check_log.py motor --sweep (paste the verdict) | | |

## M2. Cradle Motor − and GND

| Measurement | Probes one way | Probes swapped | Setup on, DC volts | PASS / FAIL (about 0 V; any ohm reading fine) |
| --- | --- | --- | --- | --- |
| Motor F − to GND | | | | |
| Motor A − to GND | | | | |

## M3. Stage checks before power

| Check | Expected | Measured | OK |
| --- | --- | --- | --- |
| Power 1 − and PYNQ GND on the same rail (beep) | beeps | | |
| Motor F − and Motor A − to the blue rail (beep) | beeps | | |
| Supply rail to GND resistance | not a short (above 100 Ω) | | |
| F: Q3 base to GND (R5) | about 2.2 kΩ | | |
| F: Motor + to GND (R6) | about 1.2 kΩ | | |
| F: AR10 input to GND (R1 + R2) | about 52 kΩ | | |
| A: Q3 base to GND (R5) | about 2.2 kΩ | | |
| A: Motor + to GND (R6) | about 1.2 kΩ | | |
| A: AR11 input to GND (R1 + R2) | about 52 kΩ | | |
| Pin order checked against datasheets (BC550C, BC560C, TIP132) | yes | | |
| F: TIP132 base to emitter / reverse | about 1 V or more / high or OL | | |
| F: Q1 base to emitter / reverse | about 0.6 V / high or OL | | |
| F: Q2 emitter to base / reverse | about 0.6 V / high or OL | | |
| A: TIP132 base to emitter / reverse | about 1 V or more / high or OL | | |
| A: Q1 base to emitter / reverse | about 0.6 V / high or OL | | |
| A: Q2 emitter to base / reverse | about 0.6 V / high or OL | | |
| Supply current, 13.5 V, limit 0.2 A, no load | under 0.02 A | | |
| Supply rail (pins not driven) | 13.5 V | | |
| Q2 base (R4 side), F and A | about the supply | | |
| Q3 base, F and A | about 0 V | | |
| Motor F + and Motor A + (pins not driven) | about 0 V | | |
| Gate test F: Q3 base with 3.3 V on AR10 input | about the supply | | |
| Gate test F: Motor F + with 3.3 V on AR10 input | about the supply − 1.4 V (about 12 V) | | |
| Gate test A: Q3 base with 3.3 V on AR11 input | about the supply | | |
| Gate test A: Motor A + with 3.3 V on AR11 input | about the supply − 1.4 V (about 12 V) | | |
| Both back to 0 V after removing the wire | yes | | |

## M4. Stage on a 12 Ω load, test sweep (log: `...-motor-driver-M4-sweep.txt`)

Load used (resistor or lamp, value):

Table M4-F, channel F, probe on Motor F +

| Region | Expected duty | Duty at AR10 | Duty at Motor F + (high time) | Multimeter on Motor F + (about 12 V × duty) | Frequency | High level | Low level | PASS / FAIL |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | 5 % | | | | | | | |
| 2 | 20 % | | | | | | | |
| 3 | 40 % | | | | | | | |
| 4 | 60 % | | | | | | | |
| 5 | 80 % | | | | | | | |

Table M4-A, channel A, probe on Motor A +

| Region | Expected duty | Duty at AR11 | Duty at Motor A + (high time) | Multimeter on Motor A + (about 12 V × duty) | Frequency | High level | Low level | PASS / FAIL |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | 5 % | | | | | | | |
| 2 | 20 % | | | | | | | |
| 3 | 40 % | | | | | | | |
| 4 | 60 % | | | | | | | |
| 5 | 80 % | | | | | | | |

Table M4-edges, Motor F + (and A +)

| Channel | Region | Rise time | Fall time | Pulse visible and duty under 10 % (region 1 only) |
| --- | --- | --- | --- | --- |
| F | 3 | | | |
| F | 1 | | | |
| A | 3 | | | |
| A | 1 | | | |

| Check | Result | PASS / FAIL |
| --- | --- | --- |
| Highest duty seen (limit 85 %) | | |
| Q3 base high level at region 5 (about the supply) | | |
| Power 1 − joined to backbone GND, Motor − 0 V | | |
| Q3 TIP132 (F) temperature by touch after 1 minute | | |
| Q3 TIP132 (A) temperature by touch after 1 minute | | |
| Motor + 0 V after Ctrl+C | | |
| check_log.py motor --sweep verdict | | |

## M5. Current at region 5

| Channel | Meter average | Peak = average / 0.80 | Peak by shunt or scope (method, value) | At least 0.8 A | PASS / FAIL |
| --- | --- | --- | --- | --- | --- |
| F | | | | | |
| A | | | | | |

## M6. Input bytes (log: `...-motor-driver-M6-bytes.txt`)

Table M6-a

| Sent (F, then A) | Expected | LCD region | LCD duty | Status | PASS / FAIL |
| --- | --- | --- | --- | --- | --- |
| 1 | F1, 5 % | | | | |
| 2 | F2, 20 % | | | | |
| 3 | F3, 40 % | | | | |
| 4 | F4, 60 % | | | | |
| 5 | F5, 80 % | | | | |
| 0 | ignored | | | | |
| 6 | ignored | | | | |
| x | ignored | | | | |

Table M6-b (channel F unless noted)

| Event | Expected | Seen | PASS / FAIL |
| --- | --- | --- | --- |
| Rejected counter during 0, 6, x | climbs, region unchanged | | |
| `1 once 4` with F at 3 | region stays 3 | | |
| `1 4` steady | region 4 after about 200 ms | | |
| `1 off`: time to LINK LOST, HOLDING | about 1 s | | |
| Region and duty during LINK LOST | kept, duty not 0 | | |
| `1 on` | LINK OK | | |
| Channel A: same checks (A2 input works) | as above | | |
| Ctrl+C: AR10 and AR11 | steady 0 V, "both duties 0" | | |

Table M6-c, region to cradle delay (Bus 13 and AR10)

| Change | Start of first new byte to start of new duty | Limit | PASS / FAIL | Photo |
| --- | --- | --- | --- | --- |
| 1 to 5 | ms | under 300 ms | | |
| 5 to 1 | ms | under 300 ms | | |

check_log.py motor verdict:

## M7. The cradle

| Region | F rocking speed | A stroke | Red emergency light | Notes |
| --- | --- | --- | --- | --- |
| 1 | | | | |
| 2 | | | | |
| 3 | | | | |
| 4 | | | | |
| 5 | | | | |

| Check | Result | PASS / FAIL |
| --- | --- | --- |
| Rocking follows the region (sweep, 24 s) | | |
| F5 A5 clearly more than F1 A1 | | |
| Red light stayed off | | |
| Rocking stops on Ctrl+C | | |
| Video file name | | |

## Overall

| Test | PASS / FAIL | Notes |
| --- | --- | --- |
| M1 | | |
| M2 | | |
| M3 | | |
| M4 | | |
| M5 | | |
| M6 | | |
| M7 | | |
