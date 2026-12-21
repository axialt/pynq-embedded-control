# Motor stage: Darlington high-side follower (built, works with the setup)

![schematic, channel F](schematic.png)

**Source.** Martin's lab-bin circuit drafts, design M3 "Darlington high-side follower, for a grounded
Motor −" (`RYB-Martin/workspace/drafts/bin-circuits`, `designs.py`, commit 04263ea). The schematic is
copied from there unchanged; the breadboard drawing is redrawn from his layout with team 33's pins. Team 33 built it and **tested it with the setup on
17 December: it works**, so it replaces the low-side stage, `high-side/` (not built) and `lm324-direct/`
(does not work).

**Why this one works.** The setup reads the PWM on Motor + against GND and needs real current (the
course: 12 V, at least 0.8 A). Here a TIP132 Darlington, as an emitter follower, switches the supply onto
Motor +, with Motor − on GND. In simulation it gives 12.05 V pulses at 0.8 A, 80.1 % out for 80 % in,
1.1 W in the TIP132.

**How it works, per channel.**
1. PWM pin high: Q1 (BC550C) turns on, pulls Q2's (BC560C) base down, Q2 turns on and lifts Q3's base
   to the supply.
2. Q3 (TIP132) follows: Motor + sits about 1.4 V under the supply. With 13.5 V on Power 1 that is the
   12 V the setup wants; with 12 V it is about 10.6 V.
3. PWM pin low, or not driven at boot: Q1 and Q2 are off, R5 pulls Q3's base down, R6 pulls Motor + to
   0 V. The motor is off.

It does not invert: 80 % from the PYNQ is 80 % at the setup, no firmware change.

**Parts, per channel (twice: F and A).**

| Ref | Part | Connections |
| --- | --- | --- |
| R1 | 4.7 kΩ | PWM pin → Q1 base |
| R2 | 47 kΩ | Q1 base → GND |
| Q1 | BC550C (NPN) | C → R3, E → GND |
| R3 | 4.7 kΩ | Q1 collector → Q2 base |
| R4 | 10 kΩ | Q2 base → supply |
| Q2 | BC560C (PNP) | E → supply, C → Q3 base |
| R5 | 2.2 kΩ | Q3 base → GND |
| Q3 | TIP132 (NPN Darlington) | C → supply, E → Motor + |
| R6 | 1.2 kΩ | Motor + → GND |

Motor − goes to GND. Power 1 is the motor supply (13.5 V in the draft, set so Motor + reads 12 V on the
scope); its − is joined to the backbone GND.

**PWM pins and backbone.** Martin's draft took the PWM from AR3 and AR5. The drawing below is redrawn
for team 33's motor program: PWM on **AR10 (F) and AR11 (A)**, plus the backbone wires **Bus 13 → A0**,
**Bus 14 → A2** and **GND → Serial GND** (outlined in pink). Drawn with
`python3 tools/breadboard/motor_darlington.py`; the netlist check and the drawing rules pass.

**Check.** `tests/pwmtest` holds a duty (`./main 80`): Motor F + to GND on a multimeter reads about
(supply − 1.4 V) × duty (about 9.6 V at 80 % with 13.5 V), the scope shows 0 to about 12 V pulses at 1 kHz, and the
setup's frequency and amplitude gauges follow the duty.

![breadboard](breadboard.png)
